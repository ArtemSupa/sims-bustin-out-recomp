#!/usr/bin/env python3
"""Liftea una funcion de la ROM (ARM/Thumb) a C: corre Ghidra headless
para exportar su p-code (tools/lifter/ghidra_scripts/ExportPcode.java) y
lo traduce con codegen.py. El archivo .c resultante va a generated/, que
nunca se commitea (contiene codigo derivado de la ROM, ver CLAUDE.md
principio 5) -- lo unico que se commitea es el lifter en si.

Uso:
    python tools/lifter/lift.py --function 08000288
    python tools/lifter/lift.py --function 08000288 --ghidra-dir C:/ghidra
"""

from __future__ import annotations

import argparse
import csv
import os
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from codegen import FunctionLifter, MalformedFunctionBoundaryError, UnsupportedOpcodeError  # noqa: E402
from pcode_parser import parse_pcode_file  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
SCRIPT_DIR = Path(__file__).resolve().parent / "ghidra_scripts"
PROJECT_DIR = ROOT / "build" / "ghidra"
PROJECT_NAME = "sims_bustin_out"
FUNCTIONS_CSV = ROOT / "symbols" / "functions.csv"
GENERATED_DIR = ROOT / "generated"


def default_ghidra_dir() -> Path:
    env = os.environ.get("GHIDRA_INSTALL_DIR")
    if env:
        return Path(env)
    if sys.platform.startswith("win"):
        return Path("C:/ghidra")
    return Path("/opt/ghidra")


def load_known_functions() -> set[int]:
    with open(FUNCTIONS_CSV, newline="") as f:
        return {int(row["address"], 16) for row in csv.DictReader(f)}


def load_function_modes() -> dict[int, bool]:
    """Direccion -> True si la funcion es THUMB. Sale de la columna
    `mode` de symbols/functions.csv, que es la fuente de verdad curada a
    mano (ver la nota de ExportFunctionsCsv.java en docs/PROGRESS.md: ese
    script NO preserva la curacion, nunca sobreescribir el CSV en bloque).

    El lifter lo necesita para emitir el MODO del destino de cada
    salto/llamada indirecta a `dispatch_call_mode()` -- ver _mode_expr()
    en codegen.py y el interprete de respaldo en src/runtime/interp.h."""
    with open(FUNCTIONS_CSV, newline="") as f:
        return {int(row["address"], 16): row["mode"].strip().upper() == "THUMB"
                for row in csv.DictReader(f)}


def export_pcode(func_addr_hex: str, ghidra_dir: Path, out_path: Path) -> None:
    analyzer = ghidra_dir / "support" / ("analyzeHeadless.bat" if sys.platform.startswith("win") else "analyzeHeadless")
    if not analyzer.exists():
        raise FileNotFoundError(f"No se encontró {analyzer}")

    cmd = [
        str(analyzer), str(PROJECT_DIR), PROJECT_NAME,
        "-process", "baserom.gba", "-noanalysis",
        "-postScript", "ExportPcode.java", func_addr_hex, str(out_path),
        "-scriptPath", str(SCRIPT_DIR),
    ]
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0 or not out_path.exists():
        print(result.stdout, file=sys.stderr)
        print(result.stderr, file=sys.stderr)
        raise RuntimeError(f"Ghidra no pudo exportar el p-code de {func_addr_hex}")


def export_pcode_range(start_hex: str, end_hex: str, ghidra_dir: Path, out_path: Path) -> None:
    """Como export_pcode(), pero pide el p-code de un RANGO de
    direcciones (ExportPcodeRange.java) en vez de depender de un objeto
    Function de Ghidra. Necesario para rutinas con multiples puntos de
    entrada y una cola de instrucciones compartida que se solapa con
    otra funcion ya delimitada -- ver docs/DECISIONS.md (2026-10-19)."""
    analyzer = ghidra_dir / "support" / ("analyzeHeadless.bat" if sys.platform.startswith("win") else "analyzeHeadless")
    if not analyzer.exists():
        raise FileNotFoundError(f"No se encontró {analyzer}")

    cmd = [
        str(analyzer), str(PROJECT_DIR), PROJECT_NAME,
        "-process", "baserom.gba", "-noanalysis",
        "-postScript", "ExportPcodeRange.java", start_hex, end_hex, str(out_path),
        "-scriptPath", str(SCRIPT_DIR),
    ]
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0 or not out_path.exists():
        print(result.stdout, file=sys.stderr)
        print(result.stderr, file=sys.stderr)
        raise RuntimeError(f"Ghidra no pudo exportar el p-code del rango {start_hex}-{end_hex}")


def lift_function(func_addr_hex: str, ghidra_dir: Path, range_end_hex: str | None = None,
                   range_start_hex: str | None = None, presync_addrs: frozenset[int] = frozenset()) -> Path:
    func_addr = int(func_addr_hex, 16)
    known_funcs = load_known_functions()
    if func_addr not in known_funcs:
        raise ValueError(f"0x{func_addr_hex} no está en {FUNCTIONS_CSV}")

    with tempfile.TemporaryDirectory(prefix="lift_") as tmpdir:
        pcode_path = Path(tmpdir) / "pcode.txt"
        if range_end_hex is not None:
            # `range_start_hex` (ver docs/DECISIONS.md 2026-10-20): un
            # punto de entrada real cuyo propio flujo salta hacia atras
            # a una direccion ANTERIOR a si mismo (dentro de la MISMA
            # rutina compartida) -- el rango que se le pide a Ghidra
            # arranca ahi (para que ese salto hacia atras no dispare
            # MalformedFunctionBoundaryError), pero la funcion C sigue
            # entrando por `func_addr_hex` (ver entry_addr en
            # FunctionLifter). Por defecto, igual que antes, el rango
            # arranca en `func_addr_hex` (ningun caso existente cambia).
            export_pcode_range(range_start_hex or func_addr_hex, range_end_hex, ghidra_dir, pcode_path)
        else:
            export_pcode(func_addr_hex, ghidra_dir, pcode_path)
        instructions = parse_pcode_file(str(pcode_path))

    lifter = FunctionLifter(func_addr, instructions, known_funcs, entry_addr=func_addr,
                             presync_addrs=presync_addrs,
                             thumb=load_function_modes().get(func_addr, False))
    c_source = lifter.generate()

    GENERATED_DIR.mkdir(parents=True, exist_ok=True)
    out_path = GENERATED_DIR / f"func_{func_addr:08x}.c"
    out_path.write_text(c_source, encoding="utf-8")
    return out_path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--function", required=True, help="Dirección hex de la función a liftear (ej. 08000288)")
    parser.add_argument("--ghidra-dir", default=None)
    parser.add_argument("--range-end", default=None,
                         help="Dirección hex donde termina el rango real (exclusiva/el primer byte que ya no es parte de la rutina). "
                              "Exporta p-code por RANGO en vez de por Function de Ghidra -- usar solo para las rutinas de "
                              "entrada múltiple con cola compartida documentadas en docs/DECISIONS.md (2026-10-19).")
    parser.add_argument("--range-start", default=None,
                         help="Dirección hex donde arranca el rango real pedido a Ghidra, si es DISTINTA de --function "
                              "(por defecto, igual que --function). Usar cuando --function (el destino real de "
                              "dispatch_call) salta hacia ATRAS a una dirección anterior a sí mismo dentro de la MISMA "
                              "rutina compartida -- el rango tiene que arrancar ahí para que ese salto real no dispare "
                              "MalformedFunctionBoundaryError, pero la función C generada sigue entrando por --function "
                              "(ver docs/DECISIONS.md 2026-10-20).")
    parser.add_argument("--presync-at", action="append", default=[],
                         help="Dirección hex de INSTRUCCIÓN (ej. la etiqueta de loop, NO necesariamente el inicio de "
                              "la función) donde insertar una llamada a dispatch_run_presync_hook() antes de esa "
                              "instrucción puntual -- para rutinas reales de \"esperar una interrupción ya ocurrida\" "
                              "llamadas DIRECTO por otra función (no vía dispatch_call). Repetible. "
                              "Ver docs/DECISIONS.md 2026-10-21.")
    args = parser.parse_args()

    ghidra_dir = Path(args.ghidra_dir) if args.ghidra_dir else default_ghidra_dir()

    try:
        presync_addrs = frozenset(int(a, 16) for a in args.presync_at)
        out_path = lift_function(args.function, ghidra_dir, range_end_hex=args.range_end,
                                  range_start_hex=args.range_start, presync_addrs=presync_addrs)
    except UnsupportedOpcodeError as e:
        print(f"ERROR: opcode de p-code sin soporte: {e}", file=sys.stderr)
        return 1
    except MalformedFunctionBoundaryError as e:
        print(f"ERROR: límites de función mal puestos (corregir symbols/, no forzar): {e}", file=sys.stderr)
        return 1
    except Exception as e:  # noqa: BLE001
        print(f"ERROR: {e}", file=sys.stderr)
        return 1

    print(f"Función 0x{args.function} lifteada a {out_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
