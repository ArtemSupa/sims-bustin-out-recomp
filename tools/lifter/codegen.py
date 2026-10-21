"""Traduce una lista de Instruction (ver pcode_parser.py) a una funcion C
que opera sobre CpuState*, siguiendo el p-code de Ghidra operacion por
operacion.

Principio: si aparece una operacion de p-code que no sabemos traducir,
FALLA con un error claro (UnsupportedOpcodeError) en vez de adivinar o
generar algo silenciosamente incorrecto. La cobertura de opcodes crece a
medida que se van lifteando mas funciones reales.
"""

from __future__ import annotations

from pcode_parser import Instruction, PcodeOp, Varnode

SIZE_TO_CTYPE = {1: "uint8_t", 2: "uint16_t", 4: "uint32_t"}
SIZE_TO_SIGNED_CTYPE = {1: "int8_t", 2: "int16_t", 4: "int32_t"}
SIZE_TO_READFN = {1: "mem_read8", 2: "mem_read16", 4: "mem_read32"}
SIZE_TO_WRITEFN = {1: "mem_write8", 2: "mem_write16", 4: "mem_write32"}


class UnsupportedOpcodeError(Exception):
    pass


class MalformedFunctionBoundaryError(Exception):
    """Una rama CONDICIONAL (CBRANCH) salta a una direccion fuera de los
    limites de la funcion. A diferencia de un BRANCH incondicional (que
    puede ser un tail-call legitimo a otra funcion), un salto condicional
    a otra funcion significa que, cuando la condicion es falsa, la
    ejecucion seguiria en la direccion SIGUIENTE -- que tampoco es parte
    de esta funcion. Esto es la señal de que Ghidra separo mal los limites
    de la funcion (varias "funciones" que en realidad son fragmentos de
    una sola rutina con multiples puntos de entrada por fall-through,
    tipico de helpers de runtime de shift/aritmetica de precision
    extendida -- ver docs/HARDWARE.md, "Compilador original").

    Por el CLAUDE.md ("Si una funcion parece mal delimitada... detenerse
    y corregir symbols/ antes de seguir"): no se intenta adivinar una
    traduccion, se reporta el problema para corregir symbols/ a mano."""
    pass


class FunctionLifter:
    def __init__(self, func_addr: int, instructions: list[Instruction], known_funcs: set[int],
                 entry_addr: int | None = None, presync_addrs: frozenset[int] = frozenset()):
        """`presync_addrs`: direcciones de INSTRUCCION (no necesariamente
        el inicio de la funcion) donde insertar una llamada a
        `dispatch_run_presync_hook()` (src/runtime/dispatch_hook.c) justo
        antes de traducir esa instruccion puntual -- para las pocas
        rutinas reales, confirmadas con evidencia cruzada (ver
        docs/DECISIONS.md 2026-10-21), que son "esperar una interrupcion
        ya ocurrida" llamadas DIRECTO por otra funcion lifteada (no via
        dispatch_call -- el lifter emite una llamada C directa para
        cualquier BL a una direccion ya conocida, asi que el hook de
        dispatch_call() nunca las ve).

        Tiene que ir en la direccion donde arranca el CHEQUEO del bit
        (tipicamente la etiqueta de loop, ej. 0x0801f980 dentro de
        FUN_0801f970), NO al principio de la funcion: estas rutinas
        primero LIMPIAN su propio flag pendiente (de una espera
        anterior) y recien despues hacen polling esperando que se
        vuelva a prender -- si el presync corriera antes de esa limpieza,
        el real IRQ service que dispara dejaria el bit prendido para
        despues ser limpiado por la propia funcion, nunca visto por el
        loop. Puesto en el loop, cada vuelta hace avanzar hardware real
        antes de chequear, asi que el bit que termina leyendo esa rutina
        es el que de verdad escribio el IRQ real, nunca un valor
        inventado.

        `entry_addr`: solo hace falta cuando la ejecucion REAL no
        arranca en la primera instruccion del rango exportado -- caso
        real encontrado en Fase 5 (ver docs/DECISIONS.md 2026-10-20):
        un punto de entrada real (ej. 0x030034b0, un destino autentico
        de dispatch_call, confirmado NO ser el inicio natural de ningun
        bloque) cuyo propio flujo salta hacia ATRAS a una direccion
        ANTERIOR a si mismo, que a su vez tiene que estar incluida en
        el rango exportado para que ese salto hacia atras no dispare
        MalformedFunctionBoundaryError (el salto es real, no un error
        de limites). El rango pedido a Ghidra arranca antes
        (`--range-start`, lift.py), pero la funcion C generada sigue
        entrando por `entry_addr` (un `goto` inicial salta directo
        ahi, sin ejecutar el preambulo que solo hace falta cuando se
        llega por el salto hacia atras real, no por una llamada
        externa nueva)."""
        self.func_addr = func_addr
        self.entry_addr = entry_addr if entry_addr is not None else func_addr
        self.presync_addrs = presync_addrs
        self.instructions = instructions
        self.known_funcs = known_funcs
        self.insn_addrs = {insn.address for insn in instructions}
        self.insn_length = {insn.address: insn.length for insn in instructions}
        self.declared_uniques: set[str] = set()
        self.branch_targets: set[int] = set()
        self.called_funcs: set[int] = set()
        self.lines: list[str] = []
        self.saves_lr = self._computes_saves_lr()

    def _computes_saves_lr(self) -> bool:
        """True si en algun punto de la funcion se guarda lr en memoria
        (tipicamente "push {..., lr}" en el prologo). Es la señal que usa
        el heuristico de BRANCHIND: sin esto, un BRANCHIND final no puede
        ser un "restaurar el retorno y saltar", porque lr nunca se guardo
        en ningun lado para poder restaurarlo despues."""
        for insn in self.instructions:
            for op in insn.ops:
                if op.opcode == "STORE" and op.inputs[2].space == "REG" and op.inputs[2].key == "lr":
                    return True
        return False

    def _is_stack_pop_then_branch(self, insn_addr: int) -> bool:
        """True si la instruccion INMEDIATAMENTE ANTERIOR a `insn_addr`
        (en orden de programa) hace un LOAD que referencia el registro
        `sp` en algun punto de su computo de direccion -- el idiom real
        Thumb-1 "pop {rN}; bx rN" (dos instrucciones separadas: primero
        el LOAD que saca rN de la pila, FUERA de esta instruccion;
        recien despues, en la instruccion siguiente, el BRANCHIND que
        salta a ese valor).

        Distingue un retorno real de un DESPACHO real a una tabla (ej.
        el sub-handler de interrupciones real en `_user_irq_handler`,
        que TAMBIEN guarda `lr` en algun punto -- para su PROPIO
        retorno, mas adelante -- pero el valor al que hace BRANCHIND
        sale de leer `tabla[indice]` en memoria, nunca de la pila).
        Encontrado como bug real en Fase 5 (ver docs/DECISIONS.md
        2026-10-20): `saves_lr` solo no alcanza, porque una funcion
        puede guardar lr para SU PROPIO epilogo y, en un punto
        anterior, tambien despachar a otra direccion por una razon
        completamente distinta."""
        try:
            idx = next(i for i, insn in enumerate(self.instructions) if insn.address == insn_addr)
        except StopIteration:
            return False
        if idx == 0:
            return False
        prev_insn = self.instructions[idx - 1]
        has_load = False
        touches_sp = False
        for op in prev_insn.ops:
            if op.opcode == "LOAD":
                has_load = True
            for vn in op.inputs:
                if vn.space == "REG" and vn.key == "sp":
                    touches_sp = True
            if op.output is not None and op.output.space == "REG" and op.output.key == "sp":
                touches_sp = True
        return has_load and touches_sp


    # ---- helpers de expresion -------------------------------------------------

    def _unique_name(self, insn_addr: int, vn: Varnode) -> str:
        return f"u_{insn_addr:08x}_{vn.key}"

    def _ctype(self, size: int, signed: bool = False) -> str:
        table = SIZE_TO_SIGNED_CTYPE if signed else SIZE_TO_CTYPE
        if size not in table:
            raise UnsupportedOpcodeError(f"tamano de varnode no soportado: {size} bytes")
        return table[size]

    def _expr(self, insn_addr: int, vn: Varnode, signed: bool = False) -> str:
        if vn.space == "REG":
            expr = f"cpu->{vn.key}"
        elif vn.space == "UNIQUE":
            expr = self._unique_name(insn_addr, vn)
        elif vn.space == "CONST":
            expr = f"UINT32_C({vn.key})"
        elif vn.space == "RAM":
            # Varnode RAM usado como operando (no como destino de
            # CBRANCH/BRANCH/CALL, que se manejan aparte): es una
            # dereferencia implicita, tipicamente "ldr rX,[direccion]"
            # cargando una constante de un literal pool en ROM. El
            # desensamblado real confirma la dereferencia (corchetes).
            if vn.size not in SIZE_TO_READFN:
                raise UnsupportedOpcodeError(f"lectura RAM implicita de tamano no soportado: {vn.size}")
            expr = f"{SIZE_TO_READFN[vn.size]}(UINT32_C({vn.key}))"
        else:
            raise UnsupportedOpcodeError(f"varnode de espacio no soportado como operando: {vn.space}")
        if signed:
            return f"(({self._ctype(vn.size, signed=True)}){expr})"
        return expr

    def _declare_or_assign(self, insn_addr: int, out: Varnode, value_expr: str) -> str:
        if out.space == "REG":
            return f"cpu->{out.key} = ({self._ctype(out.size)})({value_expr});"
        if out.space == "UNIQUE":
            name = self._unique_name(insn_addr, out)
            key = (insn_addr, out.key)
            if key in self.declared_uniques:
                return f"{name} = ({self._ctype(out.size)})({value_expr});"
            self.declared_uniques.add(key)
            return f"{self._ctype(out.size)} {name} = ({self._ctype(out.size)})({value_expr});"
        raise UnsupportedOpcodeError(f"no se puede escribir en un varnode de espacio {out.space}")

    # ---- traduccion de operaciones ---------------------------------------------

    def _translate_op(self, insn_addr: int, op: PcodeOp) -> None:
        o = op.output
        ins = op.inputs

        def e(i: int, signed: bool = False) -> str:
            return self._expr(insn_addr, ins[i], signed=signed)

        def assign(value_expr: str) -> None:
            assert o is not None
            self.lines.append("    " + self._declare_or_assign(insn_addr, o, value_expr))

        if op.opcode == "COPY":
            assign(e(0))
        elif op.opcode == "INT_ADD":
            assign(f"{e(0)} + {e(1)}")
        elif op.opcode == "INT_SUB":
            assign(f"{e(0)} - {e(1)}")
        elif op.opcode == "INT_MULT":
            assign(f"{e(0)} * {e(1)}")
        elif op.opcode == "INT_AND":
            assign(f"{e(0)} & {e(1)}")
        elif op.opcode == "INT_OR":
            assign(f"{e(0)} | {e(1)}")
        elif op.opcode == "INT_XOR":
            assign(f"{e(0)} ^ {e(1)}")
        elif op.opcode == "INT_NEGATE":
            assign(f"~{e(0)}")
        elif op.opcode == "INT_2COMP":
            assert o is not None
            assign(f"-({self._ctype(o.size, signed=True)}){e(0)}")
        elif op.opcode == "INT_LEFT":
            assign(f"{e(0)} << {e(1)}")
        elif op.opcode == "INT_RIGHT":
            assign(f"{e(0)} >> {e(1)}")
        elif op.opcode == "INT_SRIGHT":
            assign(f"{e(0, signed=True)} >> {e(1)}")
        elif op.opcode == "INT_ZEXT":
            assign(e(0))
        elif op.opcode == "INT_SEXT":
            assign(e(0, signed=True))
        elif op.opcode == "SUBPIECE":
            shift_bytes = ins[1].key
            assign(f"{e(0)} >> ({shift_bytes} * 8)")
        elif op.opcode == "INT_EQUAL":
            assign(f"({e(0)} == {e(1)}) ? 1 : 0")
        elif op.opcode == "INT_NOTEQUAL":
            assign(f"({e(0)} != {e(1)}) ? 1 : 0")
        elif op.opcode == "INT_LESS":
            assign(f"({e(0)} < {e(1)}) ? 1 : 0")
        elif op.opcode == "INT_SLESS":
            assign(f"({e(0, signed=True)} < {e(1, signed=True)}) ? 1 : 0")
        elif op.opcode == "INT_LESSEQUAL":
            assign(f"({e(0)} <= {e(1)}) ? 1 : 0")
        elif op.opcode == "INT_SLESSEQUAL":
            assign(f"({e(0, signed=True)} <= {e(1, signed=True)}) ? 1 : 0")
        elif op.opcode == "INT_CARRY":
            if ins[0].size != 4:
                raise UnsupportedOpcodeError("INT_CARRY solo soportado para 32 bits por ahora")
            assign(f"pcode_carry32({e(0)}, {e(1)})")
        elif op.opcode == "INT_SCARRY":
            if ins[0].size != 4:
                raise UnsupportedOpcodeError("INT_SCARRY solo soportado para 32 bits por ahora")
            assign(f"pcode_scarry32({e(0, signed=True)}, {e(1, signed=True)})")
        elif op.opcode == "INT_SBORROW":
            if ins[0].size != 4:
                raise UnsupportedOpcodeError("INT_SBORROW solo soportado para 32 bits por ahora")
            assign(f"pcode_sborrow32({e(0, signed=True)}, {e(1, signed=True)})")
        elif op.opcode == "BOOL_NEGATE":
            assign(f"!{e(0)}")
        elif op.opcode == "BOOL_AND":
            assign(f"{e(0)} && {e(1)}")
        elif op.opcode == "BOOL_OR":
            assign(f"{e(0)} || {e(1)}")
        elif op.opcode == "BOOL_XOR":
            assign(f"({e(0)} != {e(1)}) ? 1 : 0")
        elif op.opcode == "LOAD":
            size = o.size
            if size not in SIZE_TO_READFN:
                raise UnsupportedOpcodeError(f"LOAD de tamano no soportado: {size}")
            addr_expr = self._expr(insn_addr, ins[1])
            assign(f"{SIZE_TO_READFN[size]}({addr_expr})")
        elif op.opcode == "STORE":
            addr_expr = self._expr(insn_addr, ins[1])
            size = ins[2].size
            if size not in SIZE_TO_WRITEFN:
                raise UnsupportedOpcodeError(f"STORE de tamano no soportado: {size}")
            value_expr = self._expr(insn_addr, ins[2])
            self.lines.append(f"    {SIZE_TO_WRITEFN[size]}({addr_expr}, {value_expr});")
        elif op.opcode == "CBRANCH":
            target = ins[0]
            if target.space != "RAM":
                raise UnsupportedOpcodeError("CBRANCH con destino que no es una direccion RAM")
            target_addr = int(target.key, 16)
            if target_addr not in self.insn_addrs:
                # Rama condicional que sale de los limites de la funcion:
                # no es representable como "if (cond) return/llamar", porque
                # si la condicion es falsa la ejecucion seguiria en la
                # instruccion siguiente, que tampoco pertenece a esta
                # funcion. Senal de limites de funcion mal puestos por
                # Ghidra (ver MalformedFunctionBoundaryError).
                raise MalformedFunctionBoundaryError(
                    f"CBRANCH en {insn_addr:08x} salta a 0x{target_addr:08x}, "
                    f"fuera de los limites de esta funcion (0x{self.func_addr:08x})"
                )
            self.branch_targets.add(target_addr)
            cond_expr = e(1)
            self.lines.append(f"    if ({cond_expr}) goto L_{target_addr:08x};")
        elif op.opcode == "BRANCH":
            target = ins[0]
            if target.space != "RAM":
                raise UnsupportedOpcodeError("BRANCH con destino que no es una direccion RAM")
            target_addr = int(target.key, 16)
            if target_addr not in self.insn_addrs:
                # Salto incondicional fuera de los limites de la funcion:
                # es un tail-call legitimo (ej. un thunk de 4 bytes que
                # solo hace "b otra_funcion"). Se traduce igual que CALL a
                # una direccion conocida, pero con return inmediato
                # despues (no hay "despues" al que volver dentro de esta
                # funcion).
                if target_addr in self.known_funcs:
                    self.called_funcs.add(target_addr)
                    self.lines.append(f"    func_{target_addr:08x}(cpu);")
                else:
                    self.lines.append(f"    dispatch_call(cpu, UINT32_C(0x{target_addr:08x}));")
                self.lines.append("    return;")
            else:
                self.branch_targets.add(target_addr)
                self.lines.append(f"    goto L_{target_addr:08x};")
        elif op.opcode == "CALL":
            target = ins[0]
            if target.space != "RAM":
                raise UnsupportedOpcodeError("CALL con destino que no es una direccion RAM")
            target_addr = int(target.key, 16)
            if target_addr in self.known_funcs:
                self.called_funcs.add(target_addr)
                self.lines.append(f"    func_{target_addr:08x}(cpu);")
            else:
                self.lines.append(f"    dispatch_call(cpu, UINT32_C(0x{target_addr:08x}));")
        elif op.opcode == "CALLIND":
            addr_expr = e(0)
            self.lines.append(f"    dispatch_call(cpu, {addr_expr});")
        elif op.opcode == "BRANCHIND":
            # Heuristica (corregida 2026-10-20 dos veces, ver
            # docs/DECISIONS.md -- el primer intento fue DEMASIADO
            # amplio, el segundo lo acota bien):
            #
            # Un BRANCHIND es el idiom de retorno Thumb-1/ARMv4T
            # "pop {rN}; bx rN" (no se puede hacer "pop {pc}" directo en
            # ese ISA) solo si la funcion en algun momento guardo lr en
            # memoria (`saves_lr`, para tener algo que restaurar) Y la
            # instruccion INMEDIATAMENTE ANTERIOR hizo un LOAD que
            # referencia `sp` (el "pop" real que puso el valor en rN) --
            # `_is_stack_pop_then_branch()`. Las DOS condiciones hacen
            # falta: una funcion de una sola instruccion "bx r0"
            # (trampolin) nunca guardo lr, asi que no puede ser un
            # retorno. Y una funcion real puede guardar lr para SU
            # PROPIO epilogo mas adelante, pero tener un BRANCHIND
            # ANTERIOR que sea un despacho genuino a otra direccion
            # (ej. `_user_irq_handler` despachando al sub-handler real
            # leido de una tabla en memoria, NO de la pila) -- exigir
            # SOLO `saves_lr` clasifico mal ese caso real como retorno
            # (encontrado y corregido durante la Fase 5: rompia
            # `_user_irq_handler` de verdad). El chequeo de "la anterior
            # hizo LOAD desde sp" distingue ambos casos sin necesitar
            # rastrear el valor completo de principio a fin.
            if self.saves_lr and self._is_stack_pop_then_branch(insn_addr):
                self.lines.append("    return;")
            else:
                # NO agregar "return;" aca (a diferencia del caso de
                # arriba): un despacho genuino (ej. `_user_irq_handler`
                # saltando al sub-handler real) es, en la practica, una
                # LLAMADA que SI vuelve -- el LR fue guardado en pila
                # ANTES (en el prologo real), y el sub-handler, al
                # terminar, hace su propio "pop {pc}" que retoma la
                # ejecucion justo DESPUES de este punto, no al llamador
                # original. Bug real encontrado en Fase 5
                # (docs/DECISIONS.md 2026-10-21): con el "return;" de
                # mas, el codigo generado DESPUES de este punto (ya
                # traducido, incluida la reescritura real de IE que
                # restaura el valor completo tras servir una
                # interrupcion) quedaba generado pero INALCANZABLE --
                # dispatch_call() ya ejecuta sincronicamente el
                # sub-handler completo antes de seguir, asi que dejar
                # que el flujo caiga a la instruccion siguiente (igual
                # que CALLIND) es lo correcto.
                addr_expr = e(0)
                self.lines.append(f"    dispatch_call(cpu, {addr_expr});")
        elif op.opcode == "CALLOTHER":
            userop = ins[0].key
            if userop == "0xf":
                # userop 15 = "software_interrupt" (instruccion `swi`,
                # confirmado con tools/lifter/ghidra_scripts/
                # ListUserops.java) -- la unica forma real de llamar a
                # la BIOS del GBA. El segundo input es el campo de
                # comentario de la instruccion -- y su ANCHO CAMBIA
                # segun el modo, confirmado con un caso real de cada
                # uno (ver docs/DECISIONS.md 2026-10-19):
                #   ARM (instruccion de 4 bytes): campo de 24 bits, el
                #     numero de SWI real vive en el byte alto (bits
                #     16-23) -- "swi 0x06" (Div) codifica como
                #     CONST:0x60000, hace falta ">>16".
                #   Thumb (instruccion de 2 bytes): campo de 8 bits
                #     completo, YA es el numero de SWI directo, sin
                #     desplazar -- "swi 0x0b" (CpuSet) codifica como
                #     CONST:0xb. Si se le aplicara ">>16" igual que a
                #     ARM, daria 0 (SoftReset) en vez de 11 (CpuSet) --
                #     bug real encontrado al re-liftear el barrido
                #     completo tras agregar este caso, confirmado
                #     ANTES de que llegara a ejecutarse mal en runtime.
                if len(ins) < 2 or ins[1].space != "CONST":
                    raise UnsupportedOpcodeError(
                        f"swi en {insn_addr:08x} sin operando CONST reconocible"
                    )
                length = self.insn_length.get(insn_addr)
                if length == 4:
                    swi_expr = f"(UINT32_C({ins[1].key}) >> 16)"
                elif length == 2:
                    swi_expr = f"UINT32_C({ins[1].key})"
                else:
                    raise UnsupportedOpcodeError(
                        f"swi en {insn_addr:08x}: largo de instruccion inesperado "
                        f"({length}), no se puede decidir si es ARM o Thumb"
                    )
                self.lines.append(f"    bios_swi(cpu, (uint32_t)({swi_expr}));")
            else:
                self.lines.append(f"    /* CALLOTHER ignorado (userop {userop}) */")
        elif op.opcode == "RETURN":
            self.lines.append("    return;")
        else:
            raise UnsupportedOpcodeError(
                f"opcode de p-code no soportado: {op.opcode} en {insn_addr:08x}"
            )

    # ---- generacion de la funcion completa --------------------------------------

    def _scan_branch_targets(self) -> None:
        """Pasada liviana, sin efectos secundarios sobre declared_uniques,
        solo para saber de antemano que direcciones necesitan un label C
        (CBRANCH/BRANCH se traducen antes de llegar a la instruccion
        destino, asi que hace falta saber esto antes de emitir texto)."""
        for insn in self.instructions:
            for op in insn.ops:
                if op.opcode in ("CBRANCH", "BRANCH"):
                    target = op.inputs[0]
                    if target.space == "RAM":
                        self.branch_targets.add(int(target.key, 16))

    def generate(self) -> str:
        self._scan_branch_targets()
        if self.entry_addr != self.instructions[0].address:
            # Entrada real distinta del inicio del rango exportado (ver
            # __init__): fuerza que su label exista aunque nada DENTRO
            # del rango lo referencie (el unico que "salta" ahi es el
            # goto sintetico que se agrega mas abajo).
            self.branch_targets.add(self.entry_addr)

        per_insn_text: dict[int, list[str]] = {}
        for insn in self.instructions:
            self.lines = []
            for op in insn.ops:
                self._translate_op(insn.address, op)
            per_insn_text[insn.address] = self.lines

        out: list[str] = []
        out.append("#include <stdint.h>")
        out.append('#include "cpu.h"')
        out.append('#include "bus.h"')
        out.append('#include "pcode_ops.h"')
        out.append('#include "dispatch.h"')
        out.append('#include "bios.h"')
        if self.presync_addrs:
            out.append('#include "dispatch_hook.h"')
        out.append("")
        out.append(f"void func_{self.func_addr:08x}(CpuState *cpu);")
        # Prototipos de las funciones que esta funcion llama directo: cada
        # .c generado es su propia unidad de traduccion, asi que sin esto
        # el compilador no tiene forma de saber la firma de antemano.
        for addr in sorted(self.called_funcs):
            out.append(f"void func_{addr:08x}(CpuState *cpu);")
        out.append("")
        out.append(f"void func_{self.func_addr:08x}(CpuState *cpu) {{")

        if self.entry_addr != self.instructions[0].address:
            # La ejecucion real arranca mas adelante que el inicio del
            # rango exportado (ver __init__) -- el preambulo entre
            # ambos solo se ejecuta cuando se llega por un salto hacia
            # atras real desde mas adelante, nunca en una llamada
            # nueva desde afuera.
            out.append(f"    goto L_{self.entry_addr:08x};")

        for insn in self.instructions:
            if insn.address in self.branch_targets:
                out.append(f"L_{insn.address:08x}: ;")
            if insn.address in self.presync_addrs:
                out.append(f"    dispatch_run_presync_hook(cpu, UINT32_C(0x{self.func_addr:08x}));")
            out.extend(per_insn_text[insn.address])

        out.append("}")
        out.append("")
        return "\n".join(out)
