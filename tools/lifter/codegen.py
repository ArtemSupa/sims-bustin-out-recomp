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

# Costo aproximado en ciclos de CPU, DERIVADO DEL P-CODE (no del
# mnemonico real de la instruccion -- ver docs/DECISIONS.md 2026-10-21):
# los sufijos de condicion/flag-S/modo de direccionamiento que Ghidra le
# pega al mnemonico (beq/ldrne/stmdb/...) son un pantano para matchear
# por texto (ya mordio a este proyecto una vez, ver el comentario de SWI
# mas abajo en _translate_op), y el p-code YA expone con precision
# cuantos accesos a memoria hace una instruccion real (Ghidra expande un
# `stmdb sp!,{r4,r5,r6,lr}` en 4 ops STORE explicitos, y una carga de
# literal pool `ldr r0,[pc,#imm]` se traduce via _expr() como un varnode
# RAM leido DIRECTO -- ver mas abajo, NUNCA genera un op LOAD).
#
# Esto NO modela ciclos exactos (nada de wait-states de memoria ni
# pipeline real) -- es una aproximacion DELIBERADA para que el
# *pacing* relativo entre decisiones de juego y VBlanks reales sea
# razonable (ver scheduler_tick(), src/runtime/scheduler.c). Un costo
# mal calibrado cambia el pacing, nunca la correccion semantica de una
# funcion ya verificada -- por eso, a diferencia del resto del
# traductor, esta funcion NUNCA levanta UnsupportedOpcodeError: siempre
# devuelve algo razonable.
CYCLE_BASE = 1          # fetch + ejecutar (1S), toda instruccion lo paga
CYCLE_LOAD_FIRST = 2    # primer acceso de lectura: 1S+1N+1I = 3 total
CYCLE_LOAD_EXTRA = 1    # cada lectura extra en la MISMA instruccion (ldm/pop)
CYCLE_STORE_EACH = 1    # cada escritura: 2N = 2 total (1 base + 1 aca)
CYCLE_MULT = 3          # mul/mla: 1S + mI (m=1..4) ~ 4 total
CYCLE_BRANCH = 2        # salto/llamada (se asume tomado): 2S+1N = 3 total
CYCLE_CALL_EXTRA = 1    # SOLO `bl`/`CALL` (llamada directa a target conocido):
                        # GBATEK Thumb "BL disp" = 3S+1N = 4 total, no 2S+1N=3
                        # como un `b` comun -- verificado 2026-10-30 contra
                        # GBATEK (WebSearch, no adivinado): "B disp: 2S+1N" vs
                        # "BL disp: 3S+1N", confirmado ademas que CALLIND/
                        # BRANCHIND (el idiom `mov lr,pc; bx rX`) y RETURN
                        # puro (`bx lr`) son casos DISTINTOS (GBATEK BX:
                        # 1S+1N=2, mas chico que el `CYCLE_BRANCH` generico
                        # que ya se les cobra -- un sobre-cobro ya existente,
                        # en la direccion CONTRARIA a la brecha de
                        # calibracion conocida, documentado pero sin tocar
                        # esta sesion para no abrir un segundo frente sin
                        # medir). Candidato elegido tras descartar con
                        # evidencia real otros dos (ver docs/DECISIONS.md
                        # 2026-10-30): el modelo N/S de wait-states de ROM
                        # reduciria el costo total (direccion contraria a lo
                        # que hace falta), y los shifts por registro (+1I
                        # real de GBATEK) no aparecen ni una sola vez en todo
                        # `generated/` (confirmado con grep, este ROM
                        # compilado con GCC siempre usa shifts inmediatos).
CYCLE_SWI = 9           # entrada/salida de modo SVC (el COSTO DEL CUERPO
                        # real de cada swi se cobra aparte, en bios.c)

# Sobrecargo por wait-states de ROM en el FETCH de la instruccion misma
# -- ver docs/DECISIONS.md 2026-10-21 "modelar ciclos de CPU" (punto 7
# original) y 2026-10-22 (calibracion real). Un primer intento usó un
# costo FIJO (calibrado para WAITCNT ya reconfigurado a 3,1) -- pero
# WAITCNT arranca en su default de reset (N=4 ciclos, GBATEK "Gamepak
# Memory Wait Control") hasta que el juego lo reconfigura, y ESTA ROM
# lo hace como el PRIMER acto real de `main()` (confirmado,
# docs/HARDWARE.md): todo el crt0 + el inicio de `main()` corren bajo
# el default LENTO en hardware real. Un costo fijo para el valor rapido
# sobreestimaba la velocidad de ESE tramo por ~2.36x (medido contra
# BizHawk real, el punto exacto de la copia de `_user_irq_handler` a
# IWRAM -- docs/DECISIONS.md 2026-10-22). Reemplazado por una llamada
# real a `cycle_rom_wait_extra()` (src/runtime/cycle_hook.h), que lee
# el WAITCNT ACTUAL en cada instruccion -- SOLO se emite cuando la
# instruccion misma vive en ROM (0x08000000-0x09FFFFFF), nunca para el
# codigo ya copiado a IWRAM en runtime (el handler de IRQ, el mixer de
# audio, etc. -- ver "Codigo copiado a IWRAM" en docs/HARDWARE.md).
ROM_BASE = 0x08000000
ROM_END = 0x0A000000  # exclusivo

# Punto de sincronizacion PERIODICO (ver docs/DECISIONS.md 2026-10-22,
# "hallazgo mas profundo" de la entrada de calibracion): antes de esto,
# `cycle_tick(cpu)` SOLO se emitia en labels reales (branch_targets de
# loops) -- una funcion LARGA y estrictamente LINEAL (sin un solo
# loop; caso real confirmado, `FUN_080350b4`, 48 instrucciones, 0
# labels, parte de la inicializacion grafica de `main()`) deja que el
# CPU ejecute TODO su cuerpo -- incluida una transferencia de
# DMA/CpuSet cara -- antes de que el hardware tenga una sola
# oportunidad de ponerse al dia. El proximo sync real (en el label mas
# cercano, potencialmente en OTRA funcion de la cadena de llamadas)
# termina pagando de GOLPE una deuda grande que en hardware real se
# habria pagado intercalada con la ejecucion -- esto hace que un
# snapshot de "frame N" (`scheduler_set_frame_hook`) pueda reflejar
# trabajo de CPU que, en ciclos reales, ya avanzo bastante mas alla de
# ese frame. Este intervalo NO cambia CUANTO cuesta nada (eso ya lo
# paga `estimate_cycles()`/`cycle_rom_wait_extra()`), solo CADA CUANTAS
# instrucciones se le da al hardware la chance de alcanzar al CPU --
# mismo costo-cero en el camino comun que `cycle_tick()` ya tiene
# (chequeo rapido de 2 comparaciones, `scheduler_tick()` vuelve de
# inmediato si no hace falta avanzar nada). 16 es un balance deliberado
# (no medido con precision cycle-exact, mismo criterio que el resto de
# este modelo de "pacing razonable"): bastante chico para acotar el
# peor caso a unas pocas instrucciones de trabajo "gratis" acumulado
# entre syncs, bastante grande para no agregar overhead medible en el
# camino comun (la enorme mayoria de instrucciones no dispara ESTE
# chequeo, solo 1 de cada 16).
PERIODIC_SYNC_INTERVAL = 1

# Opcodes de control de flujo real: su primer input puede ser una
# direccion RAM (el DESTINO del salto/llamada), que no es una lectura de
# memoria -- hay que excluirlos del conteo generico de "varnode RAM como
# operando" de mas abajo, o cualquier CBRANCH/BRANCH/CALL se contaria
# como un acceso a memoria de mas.
_CONTROL_OPCODES = frozenset(
    {"CBRANCH", "BRANCH", "CALL", "CALLIND", "BRANCHIND", "RETURN", "CALLOTHER"}
)
_BRANCH_OPCODES = frozenset(
    {"CBRANCH", "BRANCH", "CALL", "CALLIND", "BRANCHIND", "RETURN"}
)


def estimate_cycles(insn: Instruction) -> int:
    n_load = n_store = n_mult = n_branch = n_swi = n_call = 0
    for op in insn.ops:
        if op.opcode == "LOAD":
            n_load += 1
        elif op.opcode == "STORE":
            n_store += 1
        elif op.opcode == "INT_MULT":
            n_mult += 1
        elif op.opcode == "CALL":
            n_branch += 1
            n_call += 1
        elif op.opcode in _BRANCH_OPCODES:
            n_branch += 1
        elif op.opcode == "CALLOTHER" and op.inputs and op.inputs[0].key == "0xf":
            n_swi += 1  # userop 0xf = software_interrupt (swi real)

        if op.opcode not in _CONTROL_OPCODES:
            # Lectura implicita de literal pool (ver _expr(): un varnode
            # RAM usado como operando, no como destino de salto, es
            # siempre una dereferencia real -- "ldr rX,[direccion]").
            for vn in op.inputs:
                if vn.space == "RAM":
                    n_load += 1

    cost = CYCLE_BASE
    if n_load:
        cost += CYCLE_LOAD_FIRST + CYCLE_LOAD_EXTRA * (n_load - 1)
    cost += CYCLE_STORE_EACH * n_store
    cost += CYCLE_MULT * n_mult
    cost += CYCLE_BRANCH if n_branch else 0  # un solo castigo por instruccion
    cost += CYCLE_CALL_EXTRA if n_call else 0  # `bl` real: 4 total, no 3
    cost += CYCLE_SWI * n_swi
    return cost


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
                 entry_addr: int | None = None, presync_addrs: frozenset[int] = frozenset(),
                 thumb: bool = False):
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
        # Mnemonico por direccion: hace falta para distinguir `bx` de
        # `mov pc`/`pop {pc}`, que el p-code representa IGUAL pero que
        # en ARMv4T tienen semantica de modo OPUESTA (ver _mode_expr()).
        self.insn_mnemonic = {insn.address: insn.mnemonic for insn in instructions}
        self.declared_uniques: set[str] = set()
        self.branch_targets: set[int] = set()
        self.called_funcs: set[int] = set()
        self.lines: list[str] = []
        self.saves_lr = self._computes_saves_lr()
        # Modo de ESTA funcion (viene de symbols/functions.csv via
        # lift.py, no se adivina). Se emite como el modo de destino de
        # cualquier salto/llamada que NO sea un `bx`: en ARMv4T no
        # existe `blx`, asi que una rama directa nunca cambia de modo.
        self.thumb_bit = 1 if thumb else 0
        # Fuente del enmascarado `pc = X & 0xfffffffe` de la
        # instruccion en curso -- ver INT_AND en _translate_op().
        self._pc_mask_src: str | None = None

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

    def _prepares_new_lr(self, insn_addr: int) -> bool:
        """True si la instruccion INMEDIATAMENTE ANTERIOR a `insn_addr`
        escribe un valor NUEVO a `lr` (cualquier op cuyo output sea
        REG:lr) -- el idiom real de un despacho que SI vuelve (`adr
        lr,<direccion_de_retorno>` o equivalente, justo antes del
        salto/bx real), confirmado en `_user_irq_handler`
        (0x03001c98 `adr lr,0x3001ca0` antes del `bx r0` en 0x03001c9c).

        Distingue esto de un TAIL-JUMP real (ej. `FUN_0803a41c`
        despachando a una tabla de 13 handlers via `bx r0`, SIN
        preparar ningun lr nuevo -- el handler destino hereda el `lr`
        del llamador ORIGINAL de esta funcion, y nunca vuelve aca).
        Encontrado como bug real (ver docs/DECISIONS.md): el fix
        anterior (quitar el `return;` para CUALQUIER despacho genuino)
        resolvia `_user_irq_handler` pero rompia este otro caso real,
        de semantica opuesta -- las dos condiciones (saves_lr+pop, y
        esta) hacen falta para decidir bien los tres casos posibles."""
        try:
            idx = next(i for i, insn in enumerate(self.instructions) if insn.address == insn_addr)
        except StopIteration:
            return False
        if idx == 0:
            return False
        prev_insn = self.instructions[idx - 1]
        for op in prev_insn.ops:
            if op.output is not None and op.output.space == "REG" and op.output.key == "lr":
                return True
        return False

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

    def _mode_expr(self, insn_addr: int) -> str:
        """Expresion C para el MODO (ARM/Thumb) del destino de un salto o
        llamada INDIRECTA, para pasarsela a dispatch_call_mode().

        La regla es la del hardware, y depende del MNEMONICO, no solo del
        p-code: en ARMv4T la UNICA instruccion que cambia de modo es `bx`
        (y `blx`, que no existe en v4T). Todo lo demas que escribe el pc
        -- `mov pc,rN`, `pop {pc}`, `ldm {...,pc}`, `add pc,rN` -- IGNORA
        el bit 0 y deja el modo como estaba.

          - Mnemonico `bx`/`blx` y la instruccion enmascaro el bit 0 del
            pc (`pc = X & 0xfffffffe`): el modo ES el bit 0 de X, igual
            que en el hardware.

          - Cualquier otra cosa: el modo sigue siendo el de esta funcion.

        La distincion por mnemonico NO es cosmetica, y mirar solo el
        p-code no alcanza: Ghidra traduce `mov pc,rN` y `bx rN` EXACTAMENTE
        igual (los dos emiten `pc = X & 0xfffffffe` seguido de BRANCHIND),
        pero su semantica de modo es opuesta. Confundirlos costo un crash
        real (ver docs/PROGRESS.md 2026-11-26): el `switch` de
        `scene_palette_menu_step` despacha con `mov pc,r0` desde una tabla
        de saltos que -- correctamente -- guarda direcciones PARES, porque
        `mov pc` no hace interworking. Al leer ese 0 como "modo ARM", el
        destino Thumb se interpretaba como ARM, decodificaba basura y
        terminaba en un `swi` inventado que abortaba el juego.

        (El proyecto ya se habia quemado una vez matcheando mnemonicos por
        texto -- ver el comentario de SWI en _translate_op. La diferencia
        aca es que no se matchea una familia entera con sufijos variables:
        `bx`/`blx` no llevan sufijo de flags ni de direccionamiento, solo
        condicion, y el `startswith` la cubre.)
        """
        mnemonic = self.insn_mnemonic.get(insn_addr, "").lower()
        if self._pc_mask_src is not None and mnemonic.startswith(("bx", "blx")):
            return f"(int)(({self._pc_mask_src}) & UINT32_C(1))"
        return str(self.thumb_bit)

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
            # `pc = X & 0xfffffffe` es la firma exacta de un `bx`: el
            # hardware saca el bit 0 de la direccion y lo usa para
            # ELEGIR EL MODO (ARM si 0, Thumb si 1). El p-code conserva
            # el enmascarado pero no el bit, asi que se guarda de donde
            # salio (`X`) para que el BRANCHIND/CALLIND de mas abajo
            # pueda pasarle el modo real a dispatch_call_mode() -- sin
            # eso, el interprete de respaldo (src/runtime/interp.h)
            # tendria que adivinar como decodificar el destino.
            if (o is not None and o.space == "REG" and o.key == "pc"
                    and ins[1].space == "CONST"
                    and int(ins[1].key, 16) == 0xFFFFFFFE):
                self._pc_mask_src = e(0)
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
            # Wait-state real del DATO leido (EWRAM, etc.) -- ver
            # cycle_mem_access_extra() en cycle_hook.h. Se evalua
            # addr_expr dos veces a proposito (acá y en el read de
            # abajo): es siempre una expresion pura (registro/const/
            # suma), nunca tiene efectos de lado, ver _expr().
            self.lines.append(f"    g_cpu_cycles += cycle_mem_access_extra({addr_expr}, {size});")
            if ROM_BASE <= insn_addr < ROM_END:
                self._load_count_in_insn += 1
                load_base = 2 if self._load_count_in_insn == 1 else 1
                # El orden importa: marcar PRIMERO establece "la proxima
                # fetch es N" como base; el credito (si aplica) lo
                # cancela DESPUES. Al reves, el marcado pisaria lo que
                # el credito recien limpio.
                self.lines.append("    cycle_rom_mark_next_fetch_n();")
                self.lines.append(
                    f"    g_cpu_cycles += cycle_rom_prefetch_credit("
                    f"(int32_t)(cycle_mem_access_extra({addr_expr}, {size}) + {load_base}u), "
                    f"{addr_expr}, UINT32_C(0x{insn_addr:08x}), {self._current_insn_thumb});"
                )
            assign(f"{SIZE_TO_READFN[size]}({addr_expr})")
        elif op.opcode == "STORE":
            addr_expr = self._expr(insn_addr, ins[1])
            size = ins[2].size
            if size not in SIZE_TO_WRITEFN:
                raise UnsupportedOpcodeError(f"STORE de tamano no soportado: {size}")
            value_expr = self._expr(insn_addr, ins[2])
            self.lines.append(f"    g_cpu_cycles += cycle_mem_access_extra({addr_expr}, {size});")
            if ROM_BASE <= insn_addr < ROM_END:
                self.lines.append("    cycle_rom_mark_next_fetch_n();")
                self.lines.append(
                    f"    g_cpu_cycles += cycle_rom_prefetch_credit("
                    f"(int32_t)(cycle_mem_access_extra({addr_expr}, {size}) + 1u), "
                    f"{addr_expr}, UINT32_C(0x{insn_addr:08x}), {self._current_insn_thumb});"
                )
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
            if ROM_BASE <= target_addr < ROM_END:
                # Refill real de pipeline (N+S del destino) -- ADITIVO
                # sobre el costo normal de la instruccion destino (que
                # sigue cobrando su propio fetch S/N via
                # cycle_rom_fetch_cost(), sin reemplazo -- verificado
                # contra las funciones reales de gbarecomp, ver
                # docs/DECISIONS.md 2026-10-30 "sexto intento"). Solo
                # cuando la rama SE TOMA de verdad.
                self.lines.append(
                    f"    if ({cond_expr}) {{ g_cpu_cycles += "
                    f"cycle_rom_fetch_extra(1) + cycle_rom_fetch_extra(0); "
                    f"goto L_{target_addr:08x}; }}"
                )
            else:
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
                    self.lines.append(
                        f"    dispatch_call_mode(cpu, UINT32_C(0x{target_addr:08x}), "
                        f"{self.thumb_bit});")
                self.lines.append("    return;")
            else:
                self.branch_targets.add(target_addr)
                if ROM_BASE <= target_addr < ROM_END:
                    self.lines.append(
                        "    g_cpu_cycles += cycle_rom_fetch_extra(1) + cycle_rom_fetch_extra(0);"
                    )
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
                self.lines.append(
                    f"    dispatch_call_mode(cpu, UINT32_C(0x{target_addr:08x}), "
                    f"{self.thumb_bit});")
            # Una llamada real tambien vacia el pipeline al volver -- el
            # flag de "proxima fetch es N" no debe sobrevivir el viaje
            # de ida y vuelta (puede haber corrido codigo IWRAM sin
            # tocar el flag en absoluto).
            self.lines.append("    g_rom_next_fetch_is_n = 0u;")
        elif op.opcode == "CALLIND":
            addr_expr = e(0)
            self.lines.append(f"    dispatch_call_mode(cpu, {addr_expr}, {self._mode_expr(insn_addr)});")
            self.lines.append("    g_rom_next_fetch_is_n = 0u;")
        elif op.opcode == "BRANCHIND":
            # Heuristica de TRES casos (corregida varias veces, ver
            # docs/DECISIONS.md -- cada correccion anterior resolvio un
            # caso real pero rompio otro de semantica opuesta, hasta
            # tener las dos señales independientes de abajo):
            #
            # Caso 1 -- RETORNO real: el idiom Thumb-1/ARMv4T "pop {rN};
            # bx rN" (no se puede hacer "pop {pc}" directo en ese ISA):
            # la funcion guardo lr en memoria en algun punto
            # (`saves_lr`) Y la instruccion INMEDIATAMENTE ANTERIOR hizo
            # un LOAD que referencia `sp` (el "pop" real que puso el
            # valor en rN) -- `_is_stack_pop_then_branch()`.
            #
            # Caso 2 -- DESPACHO que SI vuelve: la instruccion
            # INMEDIATAMENTE ANTERIOR prepara un valor NUEVO para `lr`
            # (`_prepares_new_lr()`, ej. `adr lr,<retorno>` antes de
            # `bx r0`) -- el sub-handler destino, al terminar, vuelve
            # a la instruccion siguiente de ESTA funcion (confirmado en
            # `_user_irq_handler`, que asi restaura IE tras despachar).
            # NO lleva `return;`: dispatch_call() ya ejecuta
            # sincronicamente el sub-handler completo antes de seguir,
            # dejar caer el flujo a la instruccion siguiente (igual que
            # CALLIND) es lo correcto.
            #
            # Caso 3 -- TAIL-JUMP real que NUNCA vuelve: ninguna de las
            # dos señales de arriba (ej. `FUN_0803a41c` despachando a
            # una tabla de 13 handlers via `bx r0` sin preparar ningun
            # lr nuevo -- el handler hereda el lr del LLAMADOR
            # ORIGINAL, nunca vuelve aca). Encontrado como regresion
            # real del fix del Caso 2 (docs/DECISIONS.md 2026-10-21): el
            # fix resolvio `_user_irq_handler` pero, al faltar esta
            # distincion, tambien dejaba de poner `return;` en este
            # caso de semantica opuesta -- SI lleva `return;`.
            # CORRECCION 2026-11-25: la condicion era
            # `self.saves_lr and self._is_stack_pop_then_branch(...)`.
            # El `saves_lr` sobraba y ademas hacia dano.
            #
            # Sobraba porque el contraejemplo que lo motivo (el despacho
            # por tabla de `_user_irq_handler`, que guarda lr para su
            # propio epilogo pero salta a `tabla[indice]`) ya lo rechaza
            # la OTRA señal: ahi el LOAD del destino NO viene de `sp`,
            # asi que `_is_stack_pop_then_branch()` da False por su
            # cuenta. Las dos condiciones no eran independientes: la
            # segunda implica lo que la primera queria asegurar.
            #
            # Hacia dano porque falla justo en los PUNTOS DE ENTRADA
            # SECUNDARIOS: una direccion que se liftea sin incluir el
            # `push {lr}` de la funcion que la contiene no tiene
            # `saves_lr`, asi que su `pop {rN}; bx rN` final -- que es un
            # retorno por construccion -- se emitia como
            # `dispatch_call(cpu, lr)`. Eso pedia la direccion de retorno
            # como si fuera una funcion nueva, y sembrarla generaba un C
            # que entra salteando el prologo pero ejecuta el epilogo:
            # underflow de pila. Es la cadena exacta que congelaba el
            # menu principal (ver docs/DECISIONS.md 2026-11-25).
            #
            # Se conserva la precedencia del Caso 2: si la instruccion
            # anterior prepara un lr NUEVO, es un despacho que vuelve, no
            # un retorno.
            if (self._is_stack_pop_then_branch(insn_addr)
                    and not self._prepares_new_lr(insn_addr)):
                self.lines.append("    return;")
            else:
                addr_expr = e(0)
                if not self._prepares_new_lr(insn_addr):
                    # Caso 3-bis -- SWITCH COMPILADO, no un tail-jump.
                    #
                    # Un `switch` de C compilado para Thumb termina en un
                    # `bx rN` cuyo destino sale de una tabla de direcciones
                    # y cae SIEMPRE dentro de la MISMA funcion (los casos y
                    # el `default`, que normalmente es el epilogo
                    # compartido). Tratarlo como un salto que se va de la
                    # funcion es incorrecto de dos maneras: el flujo nunca
                    # vuelve al epilogo, asi que la funcion RETORNA SIN
                    # RESTAURAR LA PILA, y los destinos se piden como si
                    # fueran funciones nuevas.
                    #
                    # Eso no es teorico: es la causa raiz del bloqueador de
                    # la pantalla de personalizacion (ver docs/PROGRESS.md
                    # 2026-11-26). `frame_scene_object_tick` (0x08027fd4)
                    # tiene un switch de 59 casos; su `bx r0` se emitia
                    # como "llamar afuera y retornar", perdiendo los 12
                    # bytes del `push {r4,r5,lr}` en cada llamada. Esos 12
                    # bytes corrompian `r5` -- callee-saved -- con un `lr`,
                    # y con eso el loop principal del juego leia
                    # `vblank_count` desde ROM, obtenia 0 y no podia salir
                    # nunca de su espera de VBlank.
                    #
                    # El arreglo no necesita resolver la tabla: si el
                    # destino es la direccion de CUALQUIER instruccion de
                    # esta funcion, es un salto interno y se traduce como
                    # `goto`. Si no lo es, se conserva exactamente el
                    # comportamiento anterior (tail-jump real: despachar y
                    # retornar), que es el caso de `FUN_0803a41c`
                    # despachando a 13 handlers que viven en otras
                    # funciones.
                    internal = sorted(self.insn_addrs - {insn_addr})
                    if internal:
                        self.lines.append(f"    switch ({addr_expr}) {{")
                        for target in internal:
                            self.branch_targets.add(target)
                            self.lines.append(
                                f"    case UINT32_C(0x{target:08x}): goto L_{target:08x};")
                        self.lines.append("    default: break;")
                        self.lines.append("    }")
                    self.lines.append(
                        f"    dispatch_call_mode(cpu, {addr_expr}, {self._mode_expr(insn_addr)});")
                    self.lines.append("    return;")
                else:
                    self.lines.append(
                        f"    dispatch_call_mode(cpu, {addr_expr}, {self._mode_expr(insn_addr)});")
                    self.lines.append("    g_rom_next_fetch_is_n = 0u;")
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
        for index, insn in enumerate(self.instructions):
            self.lines = []
            # Costo de ciclos de ESTA instruccion real, antes de traducir
            # su efecto (ver estimate_cycles() y docs/DECISIONS.md
            # 2026-10-21) -- toda funcion lo paga, no solo las que tienen
            # loops, por eso va afuera del chequeo de branch_targets.
            self.lines.append(f"    g_cpu_cycles += {estimate_cycles(insn)};")
            if ROM_BASE <= insn.address < ROM_END:
                self.lines.append("    g_cpu_cycles += cycle_rom_fetch_cost();")
            self._current_insn_thumb = 1 if insn.length == 2 else 0
            self._load_count_in_insn = 0
            self._pc_mask_src = None
            for op in insn.ops:
                self._translate_op(insn.address, op)
            # Punto de sincronizacion PERIODICO, independiente de labels
            # (ver docs/DECISIONS.md 2026-10-22, "hallazgo mas profundo"):
            # cycle_tick() solo corria antes en branch_targets (loops) --
            # una funcion LARGA y estrictamente LINEAL (sin un solo loop,
            # caso real confirmado: FUN_080350b4, 48 instrucciones, 0
            # labels) deja que el CPU ejecute TODO su cuerpo (incluida
            # una transferencia de DMA/CpuSet cara) antes de que el
            # hardware tenga una sola oportunidad de ponerse al dia --
            # el proximo sync (en el label mas cercano, en OTRA funcion
            # de la cadena de llamadas) termina pagando de GOLPE una
            # deuda que en hardware real se habria pagado intercalada
            # con la ejecucion. PERIODIC_SYNC_INTERVAL acota cuantas
            # instrucciones pueden ejecutarse sin chequeo, sin importar
            # si hay loops: no cambia CUANTO cuesta nada (eso ya lo paga
            # estimate_cycles()), solo CADA CUANTO se le da al hardware
            # la chance de alcanzar al CPU -- mismo costo-cero en el
            # camino comun que cycle_tick() ya tiene (chequeo rapido,
            # scheduler_tick() vuelve de inmediato si no hace falta
            # avanzar nada).
            if (index + 1) % PERIODIC_SYNC_INTERVAL == 0:
                self.lines.append("    cycle_tick(cpu);")
            per_insn_text[insn.address] = self.lines

        out: list[str] = []
        out.append("#include <stdint.h>")
        out.append('#include "cpu.h"')
        out.append('#include "bus.h"')
        out.append('#include "pcode_ops.h"')
        out.append('#include "dispatch.h"')
        out.append('#include "bios.h"')
        out.append('#include "cycle_hook.h"')
        out.append('#include "stack_balance.h"')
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
        # Chequeo de balance de pila (ver src/runtime/stack_balance.h): se
        # anota el `sp` de entrada y se compara en CADA camino de retorno.
        # Las fugas de pila son la clase de bug que mas veces freno este
        # proyecto, y siempre se encontraron retrocediendo desde un sintoma
        # lejano -- la ultima estaba a SEIS niveles de distancia del
        # sintoma visible. En los targets que no linkean stack_balance.c
        # (los ~120 tests de funcion individual) el header deja estas dos
        # llamadas en nada, asi que no cambian de comportamiento.
        out.append("    const uint32_t sp_entry__ = stack_balance_enter(cpu->sp);")
        leave = (f"    stack_balance_leave(UINT32_C(0x{self.func_addr:08x}), "
                 f"sp_entry__, cpu->sp);")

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
                # Paga la "deuda" de ciclos de las instrucciones ya
                # ejecutadas ANTES de cualquier espera explicita de BIOS
                # que pueda venir a continuacion (ver estimate_cycles() y
                # docs/DECISIONS.md 2026-10-21) -- por eso va antes del
                # presync, no despues, aunque hoy ninguna direccion
                # conocida comparte ambos en el mismo label.
                out.append("    cycle_tick(cpu);")
            if insn.address in self.presync_addrs:
                out.append(f"    dispatch_run_presync_hook(cpu, UINT32_C(0x{self.func_addr:08x}));")
            for line in per_insn_text[insn.address]:
                if line == "    return;":
                    out.append(leave)
                out.append(line)

        # Caida por el final del cuerpo: tambien es un retorno.
        out.append(leave)
        out.append("}")
        out.append("")
        return "\n".join(out)
