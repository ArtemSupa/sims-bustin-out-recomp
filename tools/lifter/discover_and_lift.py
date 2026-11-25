#!/usr/bin/env python3
"""Automatiza el patron mecanico de la Fase 5 ("resolver el proximo
dispatch_call sin resolver"): dada una direccion real encontrada por
dispatch_call() en tiempo de ejecucion (una funcion real del juego,
alcanzable solo por un salto/llamada indirecta, nunca catalogada por el
analisis estatico de Fase 1), la siembra en el proyecto de Ghidra
EXISTENTE (nunca --overwrite, ver docs/DECISIONS.md 2026-10-20 para el
incidente real que eso causo), consulta su tamanio real, la agrega a
symbols/functions.csv en orden, y la liftea.

A proposito NO corre en loop solo -- cada invocacion resuelve UNA
direccion por vez, y el llamador (una persona, no este script) decide
si seguir, mirando que la funcion lifteada tenga sentido antes de
continuar. Asume modo THUMB (el modo real de prácticamente todo el
código de juego confirmado hasta ahora en symbols/functions.csv,
ver docs/HARDWARE.md "Compilador original") -- si una direccion
resulta ser ARM, pasar --arm.

Uso:
    python tools/lifter/discover_and_lift.py 0x0800dfcc
    python tools/lifter/discover_and_lift.py 0x0800dfcc --arm
"""
from __future__ import annotations

import argparse
import csv
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FUNCTIONS_CSV = ROOT / "symbols" / "functions.csv"
SCRIPT_DIR = ROOT / "tools" / "analysis" / "ghidra_scripts"
PROJECT_DIR = ROOT / "build" / "ghidra"
PROJECT_NAME = "sims_bustin_out"


def default_ghidra_dir() -> Path:
    import os
    env = os.environ.get("GHIDRA_INSTALL_DIR")
    if env:
        return Path(env)
    if sys.platform.startswith("win"):
        return Path("C:/ghidra")
    return Path("/opt/ghidra")


def run_headless(args: list[str], ghidra_dir: Path) -> str:
    analyzer = ghidra_dir / "support" / ("analyzeHeadless.bat" if sys.platform.startswith("win") else "analyzeHeadless")
    cmd = [str(analyzer), str(PROJECT_DIR), PROJECT_NAME, "-process", "baserom.gba", "-noanalysis"] + args + ["-scriptPath", str(SCRIPT_DIR)]
    result = subprocess.run(cmd, capture_output=True, text=True, cwd=str(ROOT))
    if result.returncode != 0:
        print(result.stdout, file=sys.stderr)
        print(result.stderr, file=sys.stderr)
        raise RuntimeError("Ghidra headless fallo")
    return result.stdout


def load_rows() -> list[tuple[int, str, int, str]]:
    with open(FUNCTIONS_CSV, newline="") as f:
        return [(int(r["address"], 16), r["mode"], int(r["size_bytes"]), r["name"]) for r in csv.DictReader(f)]


def write_rows(rows: list[tuple[int, str, int, str]]) -> None:
    rows.sort()
    with open(FUNCTIONS_CSV, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["address", "mode", "size_bytes", "name"])
        for addr, mode, size, name in rows:
            w.writerow([f"{addr:08x}", mode, size, name])


def check_mode_against_bytes(addr: int, want_arm: bool) -> str | None:
    """Chequeo de seguridad de MODO, previo a sembrar nada.

    Por que existe (ver docs/DECISIONS.md 2026-11-25): sembrar una
    direccion con el modo equivocado fue la causa raiz del bloqueador
    historico de este proyecto -- `030009b0` estaba declarada THUMB
    siendo ARM, y los 156 bytes de ARM leidos como Thumb produjeron una
    cadena de basura que terminaba en `dispatch_call(0)`, el crash que
    se persiguio durante semanas creyendolo un problema del modelo de
    ciclos. En la misma sesion el loop automatico volvio a sembrar mal
    `03000728` (prologo ARM, sembrada THUMB). No es un riesgo teorico.

    Devuelve None si no hay objecion, o un mensaje si el modo pedido
    contradice los bytes reales. Solo mira direcciones de ROM, que es lo
    unico que se puede leer sin un dump: para IWRAM avisa que no pudo
    chequear, en vez de callarse.
    """
    if addr < 0x08000000:
        return None  # IWRAM: sin dump no hay con que chequear.
    rom = ROOT / "rom" / "baserom.gba"
    if not rom.exists():
        return None
    off = addr - 0x08000000
    with open(rom, "rb") as f:
        f.seek(off)
        raw = f.read(4)
    if len(raw) < 4:
        return None
    word = int.from_bytes(raw, "little")
    half = int.from_bytes(raw[:2], "little")

    if want_arm and (addr % 4) != 0:
        return (f"0x{addr:08x} no esta alineada a 4 bytes: no puede ser el inicio "
                f"de una funcion ARM.")

    # Prologos inequivocos. `stmdb sp!,{..}` y `mov r12,sp` (APCS de
    # ARM-ADS, el compilador real de la libreria de sonido de este juego).
    arm_prologue = ((word & 0x0FFF0000) == 0x092D0000
                    or word == 0xE1A0C00D
                    or (word & 0x0FFFFFFF) == 0x052DE004)
    thumb_prologue = (half & 0xFE00) == 0xB400  # push {..}

    if want_arm and thumb_prologue and not arm_prologue:
        return (f"0x{addr:08x} empieza con un `push` THUMB ({half:04x}) pero se pidio --arm.")
    if (not want_arm) and arm_prologue and (addr % 4) == 0:
        return (f"0x{addr:08x} empieza con un prologo ARM ({word:08x}) pero se va a sembrar "
                f"como THUMB (el default). Si es ARM de verdad, pasar --arm.")
    return None


def check_not_return_address(addr: int, want_arm: bool) -> str | None:
    """Chequeo de seguridad: żla direccion es la DIRECCION DE RETORNO de
    un `bl` que esta justo antes?

    Por que existe (ver docs/DECISIONS.md 2026-11-25): sembrar
    `0x08000698` -- que es la instruccion siguiente a un `bl`, dentro de
    un loop -- costo horas. No es un punto de entrada de nada; se
    lifteo como funcion con `--range-start`, el C generado entro
    salteando el prologo pero ejecutando el epilogo, y eso desbordo la
    pila hasta pasarse del tope de IWRAM. De ahi salio el menu
    principal congelado.

    Una direccion asi aparece pedida por `dispatch_call` cuando el
    lifter emite mal un retorno (despacha a `lr` en vez de retornar).
    La respuesta correcta nunca es sembrarla: es arreglar el retorno.
    """
    rom = ROOT / "rom" / "baserom.gba"
    if addr < 0x08000000 or not rom.exists():
        return None
    off = addr - 0x08000000
    if off < 4:
        return None
    with open(rom, "rb") as f:
        f.seek(off - 4)
        prev = f.read(4)
    if len(prev) < 4:
        return None

    if want_arm:
        if (addr % 4) == 0:
            w = int.from_bytes(prev, "little")
            # BL de ARM: cond != 0xF y bits 27-24 == 0b1011.
            if ((w >> 28) & 0xF) != 0xF and ((w >> 24) & 0x0F) == 0x0B:
                return (f"los 4 bytes antes de 0x{addr:08x} son un `bl` de ARM "
                        f"({w:08x}): esta direccion es su RETORNO, no una funcion.")
        return None

    hi = int.from_bytes(prev[0:2], "little")
    lo = int.from_bytes(prev[2:4], "little")
    # Par BL de Thumb: mitad alta 0xF000-0xF7FF, mitad baja 0xF800-0xFFFF
    # (o 0xE800-0xEFFF para BLX).
    if 0xF000 <= hi <= 0xF7FF and (0xF800 <= lo <= 0xFFFF or 0xE800 <= lo <= 0xEFFF):
        return (f"los 4 bytes antes de 0x{addr:08x} son un par `bl` de THUMB "
                f"({hi:04x} {lo:04x}): esta direccion es su RETORNO, no una funcion. "
                f"Casi seguro el lifter emitio mal un retorno (despacho a `lr` en vez "
                f"de `return`) -- hay que arreglar ESO, no sembrar esta direccion.")
    return None


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("address", help="Direccion hex (con o sin 0x) reportada por dispatch_call")
    ap.add_argument("--arm", action="store_true", help="Modo ARM en vez de THUMB (default)")
    ap.add_argument("--force-mode", action="store_true",
                    help="Sembrar aunque el prologo real contradiga el modo pedido "
                         "(ultimo recurso: el chequeo acerto en todos los casos reales vistos)")
    ap.add_argument("--ghidra-dir", default=None)
    args = ap.parse_args()

    addr = int(args.address, 16)
    thumb = 0 if args.arm else 1
    ghidra_dir = Path(args.ghidra_dir) if args.ghidra_dir else default_ghidra_dir()

    objection = check_mode_against_bytes(addr, args.arm) or check_not_return_address(addr, args.arm)
    if objection and not args.force_mode:
        print(f"ERROR de modo: {objection}", file=sys.stderr)
        print("No se siembra nada. Revisar los bytes a mano; si de verdad corresponde, "
              "re-correr con --force-mode.", file=sys.stderr)
        return 1
    if addr < 0x08000000:
        print(f"AVISO: 0x{addr:08x} esta en IWRAM -- no se pudo chequear el modo contra los "
              f"bytes (hace falta un dump). Verificar a mano que {'ARM' if args.arm else 'THUMB'} "
              f"sea correcto.", file=sys.stderr)

    rows = load_rows()
    if any(a == addr for a, _, _, _ in rows):
        print(f"0x{addr:08x} ya esta en symbols/functions.csv -- nada que hacer", file=sys.stderr)
        return 1

    name = f"FUN_{addr:08x}"
    scratch_csv = ROOT / "build" / "discover_scratch.csv"
    print(f"Sembrando 0x{addr:08x} (modo {'ARM' if args.arm else 'THUMB'})...")
    out = run_headless([
        "-postScript", "SeedFunctionAt.java", f"{addr:08x}", str(thumb), name,
        "-postScript", "ExportFunctionsCsv.java", str(scratch_csv),
    ], ghidra_dir)
    print(out.splitlines()[-1] if out.strip() else "(sin salida)")

    size = None
    with open(scratch_csv, newline="") as f:
        for row in csv.DictReader(f):
            if int(row["address"], 16) == addr:
                size = int(row["size_bytes"])
                break
    scratch_csv.unlink(missing_ok=True)

    if size is None:
        print(f"ERROR: Ghidra no reporto un tamanio real para 0x{addr:08x} -- revisar a mano", file=sys.stderr)
        return 1

    # Chequeo real de seguridad (encontrado en Fase 5, 2026-10-20): si
    # el modo quedo mal (ej. se asumio THUMB por convencion de la zona
    # pero la direccion real es ARM, o viceversa), Function.getBody()
    # de Ghidra sin auto-analisis completo puede calcular un cuerpo que
    # se come por encima la PROXIMA funcion ya conocida -- no es un
    # error que lift.py detecte solo (no hay MalformedFunctionBoundaryError
    # para esto, esa es para CBRANCH fuera de limites, un caso distinto).
    next_known = min((a for a, _, _, _ in rows if a > addr), default=None)
    if next_known is not None and addr + size > next_known:
        print(
            f"ADVERTENCIA: el cuerpo calculado (0x{addr:08x}+{size}=0x{addr+size:08x}) "
            f"se pasa de la proxima funcion conocida (0x{next_known:08x}) -- probablemente "
            f"el modo esta mal, o hace falta --range-end como las 6 funciones de cola "
            f"compartida de Fase 3 (ver docs/DECISIONS.md). NO se agrega a mano.",
            file=sys.stderr,
        )
        return 1

    rows.append((addr, "ARM" if args.arm else "THUMB", size, name))
    write_rows(rows)
    print(f"symbols/functions.csv: agregada 0x{addr:08x} ({'ARM' if args.arm else 'THUMB'}, {size} bytes, {name})")

    lift_result = subprocess.run(
        [sys.executable, str(ROOT / "tools" / "lifter" / "lift.py"), "--function", f"{addr:08x}"],
        cwd=str(ROOT), capture_output=True, text=True,
    )
    print(lift_result.stdout.strip())
    if lift_result.returncode != 0:
        print(lift_result.stderr, file=sys.stderr)
        return 1

    gen_result = subprocess.run(
        [sys.executable, str(ROOT / "tools" / "lifter" / "gen_dispatch_table.py")],
        cwd=str(ROOT), capture_output=True, text=True,
    )
    print(gen_result.stdout.strip())

    # Reconfigurar CMake es obligatorio despues de un archivo generated/
    # nuevo: el target `generated_funcs` arma su lista de fuentes con
    # file(GLOB ...), que CMake solo re-evalua al reconfigurar -- sin
    # este paso, el .c nuevo queda afuera de la build (ar/nm lo muestran
    # como "U", referencia sin resolver) y ld falla sin mensaje claro
    # (ver docs/DECISIONS.md 2026-10-23, "glob stale de CMake").
    reconf_result = subprocess.run(
        ["cmake", "-S", ".", "-B", "build"],
        cwd=str(ROOT), capture_output=True, text=True,
    )
    if reconf_result.returncode != 0:
        print("ERROR: fallo 'cmake -S . -B build' despues de agregar el archivo nuevo:", file=sys.stderr)
        print(reconf_result.stdout[-2000:], file=sys.stderr)
        print(reconf_result.stderr[-2000:], file=sys.stderr)
        return 1
    print("CMake reconfigurado (recoge el .c nuevo en el proximo build).")

    gen_file = ROOT / "generated" / f"func_{addr:08x}.c"
    deps = set()
    if gen_file.exists():
        import re
        text = gen_file.read_text(encoding="utf-8")
        for m in re.finditer(r"func_([0-9a-f]{8})\(cpu\)", text):
            deps.add(m.group(1))
    known = {f"{a:08x}" for a, _, _, _ in rows}
    missing_deps = sorted(d for d in deps if d not in known)
    if missing_deps:
        print("Dependencias directas TODAVIA sin liftear (van a necesitar su propio paso):")
        for d in missing_deps:
            print(f"  0x{d}")
    else:
        print("Todas las dependencias directas ya estaban conocidas.")

    return 0


if __name__ == "__main__":
    sys.exit(main())
