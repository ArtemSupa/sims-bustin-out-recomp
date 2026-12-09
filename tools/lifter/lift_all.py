#!/usr/bin/env python3
"""Intenta liftear TODAS las funciones de symbols/functions.csv de una, y
reporta cuantas compilan limpio a C vs. cuantas chocan con un opcode de
p-code sin soporte todavia (agrupado por tipo de error, para priorizar
que agregar despues).

No reemplaza la verificacion funcion por funcion con tests reales (eso
sigue siendo necesario antes de confiar en una funcion particular) -- es
un termometro de cobertura del traductor, para saber donde estamos antes
de invertir en mas opcodes.

Uso:
    python tools/lifter/lift_all.py [--ghidra-dir RUTA] [--report RUTA.csv]
"""

from __future__ import annotations

import argparse
import csv
import os
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from codegen import FunctionLifter, MalformedFunctionBoundaryError, UnsupportedOpcodeError  # noqa: E402
from pcode_parser import parse_pcode_file, parse_pcode_file_multi  # noqa: E402
from lift import export_pcode_range, load_function_modes  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
SCRIPT_DIR = Path(__file__).resolve().parent / "ghidra_scripts"
PROJECT_DIR = ROOT / "build" / "ghidra"
PROJECT_NAME = "sims_bustin_out"
FUNCTIONS_CSV = ROOT / "symbols" / "functions.csv"
GENERATED_DIR = ROOT / "generated"

# Las 6 funciones mal delimitadas (lector de bitstream Elias-gamma con
# multiples entradas y una cola de instrucciones compartida que se
# SOLAPA con FUN_080003e0, ya bien delimitada): Function.getBody() de
# Ghidra no puede representar ese solape (OverlappingFunctionException,
# confirmado empiricamente), asi que para estas 6 direcciones se pide
# el p-code por RANGO (ExportPcodeRange.java) en vez de por el Function
# de cada una. Tamanos reales y el porque de cada rango en
# docs/DECISIONS.md (2026-10-19).
# Cada valor es (range_start, range_end): el rango real que hace falta
# pedirle a Ghidra. `range_start` es igual a la direccion (la clave)
# para los casos originales -- distinto SOLO cuando la propia entrada
# real salta hacia ATRAS a una direccion anterior a si misma dentro de
# la MISMA rutina compartida (ver FUN_030034b0 mas abajo y
# docs/DECISIONS.md 2026-10-20: entry_addr en FunctionLifter/codegen.py
# hace que la funcion C generada siga entrando por la direccion real
# aunque el rango exportado arranque antes).
RANGE_OVERRIDES: dict[int, tuple[int, int]] = {
    # Los dos puntos de entrada ALTERNATIVOS del mezclador de Krawall
    # (2026-12-08, encontrados persiguiendo un crash que reporto el usuario
    # "al entrar al bar" despues de ~15 minutos de juego).
    #
    # Forma real de los dos, identica:
    #
    #     FUN_03000604 / FUN_030007c0   <- entrada A
    #         stmdb sp!,{...}                 prologo propio
    #         ldrb r3,[r0,#0x1e]              una variante del parametro
    #         ...
    #       cuerpo_compartido:                <- 0x0300061c / 0x030007dc
    #         ...
    #         ldmia sp!,{...}; bx lr          epilogo UNICO
    #
    #     FUN_03000684 / FUN_030008a4   <- entrada B
    #         stmdb sp!,{...}                 su PROPIO prologo
    #         ldrb r3,[r0,#0x1f]              la OTRA variante del parametro
    #         add r1,r1,#8
    #         b cuerpo_compartido             <- salto, NO llamada
    #
    # El lifter traducia ese `b` como `dispatch_call(<direccion>)`, y la
    # direccion es interior a la otra funcion, asi que no esta en la tabla
    # de despacho y caia al interprete. Ahi se rompe de verdad: el cuerpo
    # compartido termina con `ldmia sp!,{...}` que restaura el `lr` REAL
    # (el que guardo el prologo de la entrada B), pero el interprete corta
    # cuando el PC vuelve al `lr` QUE TENIA AL ENTRAR -- y esa rutina usa
    # `lr` como scratch justo antes del salto (`add lr,r5,#1`). O sea que
    # el `bx lr` del epilogo no se reconoce como retorno y el interprete
    # SIGUE ejecutando el codigo del llamador, y del llamador del llamador,
    # hasta chocar con alguna guarda. En la partida del usuario choco con
    # la de reentrada de VBlank (un IRQ en servicio no puede esperar otro
    # VBlank) y aborto.
    #
    # Con el rango, el salto queda DENTRO de la funcion generada y se emite
    # como un `goto`: ni dispatch ni interprete ni `lr` de por medio.
    # Mismo mecanismo que el cluster de descompresion de abajo.
    0x03000684: (0x03000604, 0x030006a4),
    0x030008a4: (0x030007c0, 0x030008c8),
    # FUN_03000004 (la rutina de REINICIO del DMA de sonido de Krawall,
    # 2026-12-08): su cuerpo real son 76 bytes de ARM, 0x03000004 a
    # 0x0300004c (`bx lr`), y hace exactamente esto -- incrementar un
    # contador en [0x0300007c], apagar y volver a prender DMA1CNT_H, y
    # lo mismo con DMA2CNT_H si esta habilitado. Ese apagar-y-prender es
    # el UNICO mecanismo que tiene el motor de sonido para rebobinar la
    # direccion de origen al principio de su buffer de mezcla: el
    # controlador real copia SAD a un registro interno justo cuando se
    # habilita el canal (GBATEK), asi que sin el re-encendido el origen
    # trepa linealmente por la EWRAM para siempre.
    #
    # El problema: habia una entrada ESPURIA en symbols/functions.csv,
    # `03000024,THUMB,44`, que arranca a mitad de esta funcion ARM (en
    # el `orr r1,r1,#0x8000` que esta justo ENTRE el apagar y el
    # prender) y encima con el modo equivocado. Como Function.getBody()
    # de Ghidra no deja que dos funciones se solapen, el cuerpo de
    # FUN_03000004 quedaba cortado en 0x03000023: se emitia el `strh`
    # que APAGA el canal y la funcion C terminaba ahi. Medido: 1 solo
    # encendido y 398 apagados de DMA1CNT_H en 1600 frames, contra
    # ~400 pares apagar/prender en hardware real (BizHawk,
    # tools/trace/sound_dma_probe.lua). Resultado audible: el 94% de
    # las muestras en silencio y el resto basura leida de EWRAM
    # arbitraria -- los "pitidos e interferencias" que reporto el
    # usuario.
    #
    # La entrada espuria ya se saco del CSV; el rango de aca es lo que
    # hace falta ADEMAS, porque la funcion sigue definida en el proyecto
    # de Ghidra (mismo mecanismo que el resto de esta tabla).
    0x03000004: (0x03000004, 0x03000050),
    0x08000334: (0x08000334, 0x080003fc),
    0x080003ac: (0x080003ac, 0x080003fc),
    0x080003c8: (0x080003c8, 0x080003fc),
    0x030033b8: (0x030033b8, 0x03003480),
    0x03003430: (0x03003430, 0x03003480),
    0x0300344c: (0x0300344c, 0x03003480),
    # FUN_03003370 (encontrada en Fase 5, 2026-10-20, via
    # dispatch_call() real durante el intento de boot): Ghidra, en modo
    # ARM sin auto-analisis completo, le calcula un cuerpo de 608 bytes
    # que se come por encima a FUN_030033b8 (ya bien delimitada desde
    # Fase 3) -- se acota por RANGO a su vecino inmediato real en vez de
    # confiar en Function.getBody(). Termina con su propio
    # dispatch_call()+return real antes del limite (no comparte cola
    # con el cluster Elias-gamma de 030033b8/03003430/0300344c -- el
    # lifter NO levanto MalformedFunctionBoundaryError, que si hubiera
    # pasado con un solape real).
    0x03003370: (0x03003370, 0x030033b8),
    # FUN_030034b0 (encontrada en Fase 5, 2026-10-20, via dispatch_call()
    # real): rutina de descompresion (LZ77/RLE) con varios puntos de
    # entrada compartidos. Esta entrada en particular salta hacia atras
    # a 0x03003484 (dentro de su propio flujo, no un error de limites) --
    # el rango tiene que arrancar ahi para no disparar
    # MalformedFunctionBoundaryError, pero la funcion C sigue entrando
    # por 0x030034b0 (goto sintetico al inicio, ver entry_addr en
    # codegen.py). Comparte el mismo final real (0x03003698, el `bx lr`
    # autentico) que los 3 lectores de bitstream de arriba -- NO es una
    # coincidencia: esas 3 son las primitivas de bits que esta rutina
    # mas grande usa.
    0x030034b0: (0x03003484, 0x03003698),
    # _user_irq_handler (0x03001ba0, Fase 4): su tamano original (318
    # bytes) estaba MAL -- confirmado con evidencia cruzada real
    # (docs/DECISIONS.md 2026-10-21): la zona 0x03001ca0-0x03001cc8 (el
    # verdadero final, el `bx lr` real que CIERRA el ciclo
    # push-dispatch-pop) estaba analizada por Ghidra en modo THUMB en
    # vez de ARM (heredado de un analisis automatico viejo), generando
    # p-code sin sentido que el lifter traducia a codigo basura
    # inalcanzable. Confirmado via volcado crudo de palabras (DumpDwords)
    # + re-siembra en modo ARM (ReseedFunctionAt): esa zona es real,
    # contiene la restauracion de IE/SPSR tras despachar al sub-handler
    # (el `ldmia sp!,{r0,r1,r2,r3,lr}` + `strh` que faltaba, la causa
    # real de que IE quedara en 0 tras servir VBlank+VCount+Timer1 en la
    # misma vuelta del scheduler). El tamano real es 296 bytes, no 318
    # (symbols/functions.csv ya corregido).
    0x03001ba0: (0x03001ba0, 0x03001cc8),
    # FUN_03001c1c (encontrada en Fase 5, 2026-10-21, via dispatch_call()
    # real desde el mixer de audio -- ver docs/DECISIONS.md): punto de
    # entrada real DENTRO del mismo rango de _user_irq_handler (a mitad
    # de su cadena de chequeos de prioridad de IRQ), alcanzado por un
    # salto calculado (LR heredado de una llamada por registro + un
    # offset fijo) desde el mixer de audio -- confirmado contra BizHawk
    # real que esta rama de codigo compartido SI es parte del flujo real
    # del juego (el canal de audio que la alcanza se activa de verdad,
    # solo que mas tarde en terminos de frames reales que lo que
    # test_boot alcanza, por la limitacion de timing ya documentada).
    # Mismo mecanismo que el cluster de descompresion: el rango pedido a
    # Ghidra es el MISMO que _user_irq_handler completo (comparten
    # cuerpo), pero la funcion C generada entra por 0x03001c1c via el
    # goto sintetico (entry_addr).
    0x03001c1c: (0x03001ba0, 0x03001cc8),

    # ---- Bloque de despacho tipo switch en 0x08015fc0 (Fase 5,
    # 2026-11-25, encontrado al confirmar el nombre del Sim) ----
    #
    # No son funciones: son los CASOS de un switch. El bloque tiene la
    # forma, repetida una vez por caso:
    #
    #     08015fc0: bl <handler_del_caso>
    #     08015fc4: b  -> 08016006
    #     08015fc6: bl <handler_del_caso>
    #     08015fca: b  -> 08016006
    #     ...
    #     08016006: pop {r0}      <- epilogo COMPARTIDO por todos
    #     08016008: bx  r0
    #
    # Cada caso entra por su propio `bl` y despues salta al epilogo
    # comun. Lifteados con su tamanio "propio" (6-10 bytes) el salto al
    # epilogo cae fuera y se emite como dispatch_call, pidiendo
    # 0x08016006 -- que es una direccion de RETORNO, no una funcion
    # (la guarda nueva de discover_and_lift.py la rechaza, bien).
    #
    # El rango incluye el epilogo compartido. Es SEGURO (a diferencia
    # del caso de 0x08000698, ver docs/DECISIONS.md 2026-11-25): aca la
    # cola esta DESPUES de la entrada, asi que no se saltea ningun
    # prologo y no hay desbalance de pila -- confirmado con el aviso de
    # `cycle_check_stack()`, 0 avisos.
    # 0x08015f68 es la CABECERA del switch (calcula el indice y salta a
    # la tabla); tambien ramifica al epilogo compartido.
    0x08015f68: (0x08015f68, 0x0801600c),
    0x08015fc0: (0x08015fc0, 0x0801600c),
    0x08015fc6: (0x08015fc6, 0x0801600c),
    0x08015fcc: (0x08015fcc, 0x0801600c),
    0x08015fd2: (0x08015fd2, 0x0801600c),
    0x08015fd8: (0x08015fd8, 0x0801600c),
    0x08015fe4: (0x08015fe4, 0x0801600c),
    0x08015fea: (0x08015fea, 0x0801600c),
    0x08015ff0: (0x08015ff0, 0x0801600c),

    # Mismo patron, bloque distinto: 0x0802816c ramifica hacia adelante
    # a la cola compartida de 0x0802822e.
    # 0x08027fd4 `frame_scene_object_tick`: Ghidra corta su cuerpo en el
    # PRIMER salto indirecto (68 de 608 bytes), asi que el epilogo -- que
    # devuelve los 12 bytes del `push {r3,r4,r5}` con el que salva r8-r10
    # -- nunca se lifteaba. Resultado: perdia 12 bytes de pila por
    # llamada, lo que corrompia `r5` (callee-saved) con un `lr` y trababa
    # el loop principal del juego. Encontrado por
    # src/runtime/stack_balance.h en UNA corrida, despues de que la
    # investigacion a mano habia tardado seis niveles en llegar ahi (ver
    # docs/PROGRESS.md 2026-11-26). El final del rango es donde empieza la
    # funcion siguiente, verificado contra nuestros propios bytes: el
    # cuerpo resultante cierra la pila en 0 y termina en un retorno real.
    0x08027fd4: (0x08027fd4, 0x08028234),
    # Las otras 4 funciones que Ghidra corta en el PRIMER salto indirecto,
    # por la misma razon que 0x08027fd4 (ver arriba): el `bx rN` de un
    # `switch` compilado. Encontradas comparando nuestros limites contra
    # la decompilacion hermana (docs/PROGRESS.md 2026-11-26), y el final
    # de cada rango VERIFICADO contra nuestros propios datos con tres
    # chequeos independientes: (1) cae exactamente donde empieza la
    # funcion siguiente, sin solaparla; (2) el lifter no levanta
    # MalformedFunctionBoundaryError, o sea que ninguna rama condicional
    # del cuerpo salta afuera del rango; (3) el cuerpo resultante termina
    # en un retorno real.
    #
    # El final es el de las INSTRUCCIONES, no el de la funcion completa:
    # entre la ultima instruccion y el arranque de la funcion siguiente
    # hay un literal pool, y como Ghidra tiene esa zona SIN ANALIZAR (su
    # propia funcion termina antes, truncada), ExportPcodeRange la
    # desensambla linealmente como si fuera codigo. Incluirla producia
    # cuerpos que terminan en un `push` en vez de en un retorno --
    # medido, fue el primer intento con estos cuatro rangos.
    0x0800201c: (0x0800201c, 0x08002196),  # frame_decode_animation_commands
    0x0802ad1c: (0x0802ad1c, 0x0802adf4),  # frame_apply_movement_contact
    0x0803a1a4: (0x0803a1a4, 0x0803a40e),  # link_apply_received_events
    0x0803a41c: (0x0803a41c, 0x0803a4fe),  # transition_record_event
    0x0802816c: (0x0802816c, 0x08028234),
}

# Direcciones reales confirmadas (ver docs/DECISIONS.md 2026-10-21) como
# rutinas de "esperar una interrupcion ya ocurrida" sin pasar por swi --
# llamadas DIRECTO por otras funciones lifteadas (BL a una direccion ya
# conocida, resuelto como llamada C directa por el lifter, no via
# dispatch_call), asi que necesitan presync_addrs (ver codegen.py) para
# no quedarse esperando por siempre un bit que ningun IRQ real llega a
# escribir en nuestro modelo de ejecucion instantanea. Cada valor es la
# direccion de instruccion donde insertar el presync -- la etiqueta del
# LOOP que chequea el bit, NUNCA el inicio de la funcion (que todavia
# limpia el flag de una espera anterior, ver codegen.py).
#
# FUN_0801f970 (loop en 0x0801f980): limpia bit0 de la palabra de flags
# de software en IWRAM 0x03001da0 y hace polling de ese mismo bit -- el
# que FUN_0801f680 (el handler real de VBlank, mismo literal pool
# 0x03001da0) de verdad pone en 1, con la misma convencion de bits ya
# confirmada para VCount/HBlank/Timer0/Timer3 en docs/HARDWARE.md.
PRESYNC_ADDRS_BY_FUNC: dict[int, frozenset[int]] = {
    0x0801f970: frozenset({0x0801f980}),
}


def default_ghidra_dir() -> Path:
    env = os.environ.get("GHIDRA_INSTALL_DIR")
    if env:
        return Path(env)
    if sys.platform.startswith("win"):
        return Path("C:/ghidra")
    return Path("/opt/ghidra")


def export_all_pcode(ghidra_dir: Path, out_path: Path) -> None:
    analyzer = ghidra_dir / "support" / ("analyzeHeadless.bat" if sys.platform.startswith("win") else "analyzeHeadless")
    if not analyzer.exists():
        raise FileNotFoundError(f"No se encontró {analyzer}")

    cmd = [
        str(analyzer), str(PROJECT_DIR), PROJECT_NAME,
        "-process", "baserom.gba", "-noanalysis",
        "-postScript", "ExportAllPcode.java", str(out_path),
        "-scriptPath", str(SCRIPT_DIR),
    ]
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0 or not out_path.exists():
        print(result.stdout, file=sys.stderr)
        print(result.stderr, file=sys.stderr)
        raise RuntimeError("Ghidra no pudo exportar el p-code de todas las funciones")


def load_known_functions() -> set[int]:
    with open(FUNCTIONS_CSV, newline="") as f:
        return {int(row["address"], 16) for row in csv.DictReader(f)}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ghidra-dir", default=None)
    parser.add_argument("--report", default=None, help="Ruta para un CSV con el resultado de cada función")
    args = parser.parse_args()

    ghidra_dir = Path(args.ghidra_dir) if args.ghidra_dir else default_ghidra_dir()
    known_funcs = load_known_functions()
    # Modo ARM/Thumb de cada funcion (columna `mode` del CSV): el lifter lo
    # necesita para emitir el modo del destino de cada salto indirecto a
    # dispatch_call_mode() -- ver _mode_expr() en codegen.py.
    func_modes = load_function_modes()

    with tempfile.TemporaryDirectory(prefix="liftall_") as tmpdir:
        pcode_path = Path(tmpdir) / "all_pcode.txt"
        print("Exportando p-code de todas las funciones (una sola corrida de Ghidra)...")
        export_all_pcode(ghidra_dir, pcode_path)
        print("Parseando...")
        all_instructions = parse_pcode_file_multi(str(pcode_path))

        if RANGE_OVERRIDES:
            print(f"Exportando p-code por rango para {len(RANGE_OVERRIDES)} "
                  "función(es) con límites mal puestos (ver docs/DECISIONS.md)...")
            for addr, (range_start, range_end) in RANGE_OVERRIDES.items():
                range_path = Path(tmpdir) / f"range_{addr:08x}.txt"
                export_pcode_range(f"{range_start:08x}", f"{range_end:08x}", ghidra_dir, range_path)
                all_instructions[addr] = parse_pcode_file(str(range_path))

    GENERATED_DIR.mkdir(parents=True, exist_ok=True)

    results: list[tuple[int, str, str]] = []  # (addr, status, detail)
    error_counter: Counter[str] = Counter()

    for addr in sorted(known_funcs):
        instructions = all_instructions.get(addr)
        if not instructions:
            results.append((addr, "sin_pcode", "no se encontraron instrucciones"))
            continue
        try:
            entry_addr = addr if addr in RANGE_OVERRIDES else None
            presync_addrs = PRESYNC_ADDRS_BY_FUNC.get(addr, frozenset())
            lifter = FunctionLifter(addr, instructions, known_funcs, entry_addr=entry_addr,
                                     presync_addrs=presync_addrs,
                                     thumb=func_modes.get(addr, False))
            c_source = lifter.generate()
        except UnsupportedOpcodeError as e:
            results.append((addr, "no_soportado", str(e)))
            # Agrupar por el opcode, no por el mensaje completo (que
            # incluye la dirección y varía por instancia).
            first_word = str(e).split(":")[0].split(" en ")[0]
            error_counter[first_word] += 1
            continue
        except MalformedFunctionBoundaryError as e:
            results.append((addr, "limites_mal_puestos", str(e)))
            error_counter["límites de función mal puestos (ver CLAUDE.md)"] += 1
            continue
        except Exception as e:  # noqa: BLE001
            results.append((addr, "error_inesperado", f"{type(e).__name__}: {e}"))
            error_counter[f"inesperado:{type(e).__name__}"] += 1
            continue

        out_path = GENERATED_DIR / f"func_{addr:08x}.c"
        out_path.write_text(c_source, encoding="utf-8")
        results.append((addr, "ok", ""))

    total = len(results)
    ok = sum(1 for _, status, _ in results if status == "ok")
    print(f"\n{ok}/{total} funciones lifteadas a C sin errores de traducción "
          f"({ok * 100 // total if total else 0}%).")
    print("(Esto NO significa que compilen ni que sean correctas -- solo que")
    print(" el traductor reconoció todos los opcodes de p-code que usan.)\n")

    if error_counter:
        print("Razones de falla más comunes:")
        for reason, count in error_counter.most_common(15):
            print(f"  {count:4d}  {reason}")

    if args.report:
        report_path = Path(args.report)
        report_path.parent.mkdir(parents=True, exist_ok=True)
        with open(report_path, "w", newline="") as f:
            writer = csv.writer(f)
            writer.writerow(["address", "status", "detail"])
            for addr, status, detail in results:
                writer.writerow([f"{addr:08x}", status, detail])
        print(f"\nReporte detallado: {report_path}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
