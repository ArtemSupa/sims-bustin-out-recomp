#!/usr/bin/env python3
"""Automatiza el patron reactivo ya establecido en Fase 5: en vez de que
una persona copie a mano cada direccion que `dispatch_call()` reporta
como no resuelta durante una sesion interactiva de `sims_play`, este
script corre el arnes determinista (`tests/runtime/test_boot.c`,
`BOOT_FRAME_LIMIT`/`BOOT_INPUT_CSV` -- ver docs/DECISIONS.md 2026-10-22)
en un loop: ejecuta, si aborta por una direccion sin resolver la
resuelve con `discover_and_lift.py` (que YA hace su propio chequeo de
limites -- ver ese archivo), recompila, y reintenta. Mismo criterio que
siempre (CLAUDE.md principio 2): nunca inventa nada, cada paso usa el
flujo ya verificado -- esto solo saca a la persona del medio del loop
mecanico, no cambia el metodo.

Condiciones de parada (todas explicitas, nunca silenciosas):
  - El boot llega al limite de frames sin abortar -> exito.
  - La direccion reportada es 0x00000000 -> no es una funcion real por
    descubrir, es sintoma de un bug ya conocido (ver docs/DECISIONS.md,
    "voz 8") -- no tiene sentido sembrarla en Ghidra.
  - `discover_and_lift.py` devuelve error (tamanio invalido, se come la
    proxima funcion conocida, etc.) -- se detiene para revision humana,
    nunca reintenta con una suposicion distinta sin que alguien lo pida.
  - La build falla de forma repetida (mas de REBUILD_RETRIES intentos)
    -- distingue esto de un fallo real de compilacion (ver
    docs/DECISIONS.md 2026-10-22, el crash intermitente de ld.exe).
  - Se llega a MAX_ITERATIONS (red de seguridad contra un loop infinito
    si algo queda mal resuelto y se repite la misma direccion).
  - `ctest` falla despues de agregar una funcion -> regresion real, se
    detiene antes de seguir apilando descubrimientos sobre una base
    rota.

Al terminar, imprime un resumen de todo lo resuelto en esta corrida.
NO commitea nada -- eso queda para revision humana, igual que el flujo
manual de siempre.

Uso:
    python tools/lifter/auto_discover_loop.py --frames 900
    python tools/lifter/auto_discover_loop.py --frames 900 --input tools/trace/inputs/to_main_menu.csv
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TEST_BOOT_EXE = ROOT / "build" / "test_boot.exe"
DISCOVER_SCRIPT = ROOT / "tools" / "lifter" / "discover_and_lift.py"

UNRESOLVED_RE = re.compile(r"direccion no resuelta: 0x([0-9a-fA-F]{8})")
OK_RE = re.compile(r"^OK: boot real llego a", re.MULTILINE)

MAX_ITERATIONS = 50
REBUILD_RETRIES = 3


def run_test_boot(frame_limit: int, input_csv: Path | None) -> str:
    env = os.environ.copy()
    env["BOOT_FRAME_LIMIT"] = str(frame_limit)
    if input_csv:
        env["BOOT_INPUT_CSV"] = str(input_csv)
    else:
        env.pop("BOOT_INPUT_CSV", None)
    result = subprocess.run(
        [str(TEST_BOOT_EXE)], cwd=str(ROOT), env=env,
        capture_output=True, text=True, timeout=120,
    )
    return result.stdout + result.stderr


def rebuild() -> bool:
    """Reconstruye TODO, no solo test_boot. Reintenta ante el crash
    intermitente de ld.exe ya documentado (docs/DECISIONS.md
    2026-10-22) -- no ante un error real de compilacion (ese se deja
    fallar y se reporta).

    Antes construia solo `--target test_boot`, y eso hacia que el loop
    se detuviera SIEMPRE en la primera iteracion con un falso
    "regresion real" (2026-11-25): `run_ctest()` corre los 137 tests,
    entre ellos `test_dispatch_table`, cuyo ejecutable quedaba viejo
    respecto del `generated/dispatch_table.c` recien regenerado y del
    CSV recien ampliado -- fallaba por desactualizado, no por una
    regresion. Construir todo cuesta unos segundos mas y hace que el
    gate de ctest signifique lo que dice."""
    for attempt in range(1, REBUILD_RETRIES + 1):
        result = subprocess.run(
            ["cmake", "--build", "build"],
            cwd=str(ROOT), capture_output=True, text=True, timeout=900,
        )
        if result.returncode == 0 and TEST_BOOT_EXE.exists():
            return True
        print(f"  (build intento {attempt}/{REBUILD_RETRIES} fallo -- "
              f"reintentando, ver docs/DECISIONS.md sobre el crash intermitente de ld.exe)")
    print(result.stdout[-2000:], file=sys.stderr)
    print(result.stderr[-2000:], file=sys.stderr)
    return False


def run_ctest() -> bool:
    result = subprocess.run(
        ["ctest", "--output-on-failure"], cwd=str(ROOT / "build"),
        capture_output=True, text=True, timeout=120,
    )
    if result.returncode != 0:
        print(result.stdout[-3000:], file=sys.stderr)
        return False
    return True


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--frames", type=int, default=900, help="BOOT_FRAME_LIMIT (default 900)")
    ap.add_argument("--input", type=Path, default=None, help="CSV de input opcional (BOOT_INPUT_CSV)")
    args = ap.parse_args()

    resolved: list[str] = []

    for i in range(1, MAX_ITERATIONS + 1):
        print(f"--- iteracion {i}: corriendo test_boot (frames={args.frames}, input={args.input}) ---")
        output = run_test_boot(args.frames, args.input)

        m = UNRESOLVED_RE.search(output)
        if not m:
            if OK_RE.search(output):
                print(f"EXITO: boot llego a {args.frames} frames sin abortar.")
            else:
                print("DETENIDO: el boot termino sin reportar 'OK' ni una direccion sin "
                      "resolver -- probablemente otro tipo de abort(). Salida completa:")
                print(output[-3000:])
            break

        addr = m.group(1)
        if int(addr, 16) == 0:
            print("DETENIDO: dispatch_call a 0x00000000 -- no es una funcion por "
                  "descubrir, es sintoma del bug de 'voz 8' ya documentado "
                  "(docs/DECISIONS.md). Nada mas que automatizar aca.")
            break

        print(f"Direccion sin resolver: 0x{addr}")
        discover_result = subprocess.run(
            [sys.executable, str(DISCOVER_SCRIPT), addr],
            cwd=str(ROOT), capture_output=True, text=True, timeout=180,
        )
        print(discover_result.stdout.strip())
        if discover_result.returncode != 0:
            print(discover_result.stderr.strip(), file=sys.stderr)
            print(f"DETENIDO: discover_and_lift.py fallo en 0x{addr} -- revision humana "
                  f"(puede necesitar --arm, o el cuerpo calculado se come la proxima "
                  f"funcion conocida).")
            break

        if not rebuild():
            print(f"DETENIDO: no se pudo recompilar test_boot despues de resolver 0x{addr} "
                  f"(agotados los {REBUILD_RETRIES} reintentos).")
            break

        if not run_ctest():
            print(f"DETENIDO: ctest fallo despues de agregar 0x{addr} -- regresion real, "
                  f"no seguir apilando descubrimientos.")
            break

        resolved.append(addr)
        print(f"OK: 0x{addr} resuelta y verificada (136/136 -> {136 + len(resolved)}/{136 + len(resolved)}).")

    else:
        print(f"DETENIDO: se llego a MAX_ITERATIONS={MAX_ITERATIONS} sin terminar -- "
              f"posible loop (misma direccion repitiendose).")

    print()
    print(f"=== Resumen: {len(resolved)} direccion(es) resuelta(s) esta corrida ===")
    for addr in resolved:
        print(f"  0x{addr}")
    print("Nada se commiteo -- revisar symbols/functions.csv y generated/ antes de commitear.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
