#!/usr/bin/env python3
"""Verifica DE PUNTA A PUNTA el interprete de respaldo (src/runtime/interp.c):
saca una funcion real del conjunto lifteado, bootea el juego, y comprueba
que el resultado sea IDENTICO al del boot con esa funcion lifteada.

Por que hace falta ademas de los dos tests de la suite:

  * tests/runtime/test_interp.c verifica el interprete instruccion por
    instruccion, con encodings escritos a mano.
  * tests/runtime/test_interp_diff.c lo compara contra el C lifteado de
    funciones reales de la ROM, llamandolo DIRECTO.

Ninguno de los dos ejercita la CADENA COMPLETA que corre en el juego:
el lifter emitiendo `dispatch_call_mode()` con el modo correcto, la
tabla de despacho fallando la busqueda, el registro en el log, y el
interprete devolviendo el control al codigo lifteado -- mil veces por
segundo, con interrupciones, DMA y audio en el medio. Eso es lo que
verifica este script.

Como: quita UNA fila de symbols/functions.csv, vuelve a liftear (lo que
hace que los llamadores de esa funcion pasen de una llamada C directa a
`dispatch_call_mode()`), reconstruye, y corre `test_boot` con el mismo
input que el boot de referencia. Compara los volcados por frame (EWRAM,
IWRAM, VRAM, paleta, OAM y framebuffer) byte a byte, y el reloj de
ciclos de cada VBlankIntrWait. Tienen que ser identicos: el interprete
no es "parecido" al codigo lifteado, es el mismo modelo.

NO deja el repo tocado: restaura symbols/functions.csv con
`git checkout` y vuelve a liftear al final, pase o falle (incluso si se
interrumpe con Ctrl-C).

Cuesta dos corridas de Ghidra (una por cada re-lifteo) mas dos boots, o
sea varios minutos -- por eso es un script y no un test de la suite.

Uso:
    python tools/lifter/verify_interp_fallback.py [--function 080117d4]
                                                  [--frames 900]
                                                  [--input tools/trace/inputs/to_espanol6.csv]
"""

from __future__ import annotations

import argparse
import filecmp
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FUNCTIONS_CSV = ROOT / "symbols" / "functions.csv"
GENERATED_DIR = ROOT / "generated"
BUILD_DIR = ROOT / "build"
LIFTER_DIR = Path(__file__).resolve().parent

# Default: la funcion mas chica que el camino de arranque recorre de
# verdad (la llama func_08027cac, el update de frame). Chica a proposito
# -- interpretarla miles de veces no hace lento el experimento.
DEFAULT_FUNCTION = "080117d4"


def run(cmd: list[str], **kwargs) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, cwd=ROOT, text=True, capture_output=True, **kwargs)


def check(result: subprocess.CompletedProcess, what: str) -> None:
    if result.returncode != 0:
        print(f"ERROR en {what} (codigo {result.returncode})", file=sys.stderr)
        print(result.stdout[-4000:], file=sys.stderr)
        print(result.stderr[-4000:], file=sys.stderr)
        raise SystemExit(1)


def relift() -> None:
    check(run([sys.executable, str(LIFTER_DIR / "lift_all.py")]), "lift_all.py")
    check(run([sys.executable, str(LIFTER_DIR / "gen_dispatch_table.py")]),
          "gen_dispatch_table.py")


def rebuild() -> None:
    # Volver a correr cmake: la lista de generated/func_*.c se arma con un
    # GLOB, asi que si una desaparece o reaparece hay que regenerar los
    # archivos de build o ninja busca un .c que ya no existe.
    check(run(["cmake", "-S", ".", "-B", "build"]), "cmake configure")
    check(run(["cmake", "--build", "build", "--target", "test_boot"]),
          "cmake --build test_boot")


def boot(out_dir: Path, frames: int, input_csv: str, log: Path | None) -> str:
    out_dir.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    env["BOOT_FRAME_LIMIT"] = str(frames)
    env["BOOT_INPUT_CSV"] = input_csv
    env["BOOT_TRACE_OUT_DIR"] = str(out_dir)
    if log is not None:
        env["RECOMP_INTERP_LOG"] = str(log)
    else:
        env.pop("RECOMP_INTERP_LOG", None)
    exe = BUILD_DIR / ("test_boot.exe" if os.name == "nt" else "test_boot")
    result = subprocess.run([str(exe)], cwd=ROOT, text=True, capture_output=True, env=env)
    check(result, "test_boot")
    return result.stdout


def vblank_lines(stdout: str) -> list[str]:
    return [line for line in stdout.splitlines() if "VBlankIntrWait #" in line]


def compare_dirs(a: Path, b: Path) -> list[str]:
    names_a = sorted(p.name for p in a.iterdir())
    names_b = sorted(p.name for p in b.iterdir())
    if names_a != names_b:
        only_a = set(names_a) - set(names_b)
        only_b = set(names_b) - set(names_a)
        return [f"la lista de volcados no coincide (solo en A: {sorted(only_a)[:5]}, "
                f"solo en B: {sorted(only_b)[:5]})"]
    match, mismatch, errors = filecmp.cmpfiles(a, b, names_a, shallow=False)
    del match
    return [f"{name}: distinto" for name in mismatch] + \
           [f"{name}: no se pudo comparar" for name in errors]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--function", default=DEFAULT_FUNCTION,
                        help="direccion hex (sin 0x) de la funcion a sacar del "
                             "conjunto lifteado")
    parser.add_argument("--frames", type=int, default=900)
    parser.add_argument("--input", default="tools/trace/inputs/to_espanol6.csv")
    args = parser.parse_args()

    addr_key = args.function.lower()
    csv_text = FUNCTIONS_CSV.read_text(encoding="utf-8")
    if f"\n{addr_key}," not in csv_text:
        print(f"{addr_key} no esta en {FUNCTIONS_CSV}", file=sys.stderr)
        return 1

    tmp = Path(tempfile.mkdtemp(prefix="interp_fallback_"))
    dir_a, dir_b = tmp / "lifteada", tmp / "interpretada"
    log_b = tmp / "interp.log"
    restored = False

    try:
        print(f"[1/5] Boot de REFERENCIA ({args.frames} frames, "
              f"{args.function} lifteada)...")
        rebuild()
        out_a = boot(dir_a, args.frames, args.input, None)

        print(f"[2/5] Quitando {addr_key} de symbols/functions.csv...")
        lines = csv_text.splitlines(keepends=True)
        kept = [line for line in lines if not line.lower().startswith(addr_key + ",")]
        if len(kept) != len(lines) - 1:
            print(f"se esperaba quitar exactamente 1 fila, se quitaron "
                  f"{len(lines) - len(kept)}", file=sys.stderr)
            return 1
        FUNCTIONS_CSV.write_text("".join(kept), encoding="utf-8")
        gen_file = GENERATED_DIR / f"func_{addr_key}.c"
        gen_file.unlink(missing_ok=True)

        print("[3/5] Volviendo a liftear (ahora sus llamadores usan "
              "dispatch_call_mode)...")
        relift()
        callers = [p.name for p in GENERATED_DIR.glob("func_*.c")
                   if f"dispatch_call_mode(cpu, UINT32_C(0x{addr_key})" in
                   p.read_text(encoding="utf-8")]
        if not callers:
            print(f"ningun llamador quedo usando dispatch_call_mode para "
                  f"0x{addr_key}: el experimento no probaria nada "
                  f"(elegir otra funcion con --function)", file=sys.stderr)
            return 1
        print(f"       {len(callers)} llamador(es) ahora pasan por el "
              f"dispatcher: {', '.join(sorted(callers)[:4])}"
              f"{'...' if len(callers) > 4 else ''}")

        print(f"[4/5] Boot con {addr_key} INTERPRETADA...")
        rebuild()
        out_b = boot(dir_b, args.frames, args.input, log_b)

        print("[5/5] Comparando...")
        if not log_b.exists():
            print("FALLO: el interprete nunca se uso (no hay log), asi que un "
                  "boot identico no probaria nada.", file=sys.stderr)
            return 1
        logged = [line for line in log_b.read_text(encoding="utf-8").splitlines()
                  if line and not line.startswith("#")]
        print(f"       el interprete registro: {', '.join(logged) or '(nada)'}")
        if not logged:
            print("FALLO: el log del interprete quedo vacio.", file=sys.stderr)
            return 1

        problems = compare_dirs(dir_a, dir_b)
        n_dumps = len(list(dir_a.iterdir()))
        if problems:
            print(f"FALLO: {len(problems)} de {n_dumps} volcados difieren:",
                  file=sys.stderr)
            for p in problems[:20]:
                print(f"  {p}", file=sys.stderr)
            return 1

        va, vb = vblank_lines(out_a), vblank_lines(out_b)
        if va != vb:
            print(f"FALLO: el reloj de ciclos difiere ({len(va)} vs {len(vb)} "
                  f"VBlankIntrWait)", file=sys.stderr)
            for x, y in zip(va, vb):
                if x != y:
                    print(f"  lifteada:     {x}\n  interpretada: {y}", file=sys.stderr)
                    break
            return 1

        print(f"\nOK: con 0x{addr_key} EJECUTADA POR EL INTERPRETE, el boot de "
              f"{args.frames} frames da un resultado IDENTICO byte a byte "
              f"({n_dumps} volcados: EWRAM, IWRAM, VRAM, paleta, OAM y "
              f"framebuffer) y con el MISMO reloj de ciclos en los "
              f"{len(va)} VBlankIntrWait.")
        return 0
    finally:
        print("\nRestaurando symbols/functions.csv y volviendo a liftear...")
        subprocess.run(["git", "checkout", "--", "symbols/functions.csv"], cwd=ROOT)
        restored = True
        relift()
        rebuild()
        shutil.rmtree(tmp, ignore_errors=True)
        if restored:
            print("Repo restaurado.")


if __name__ == "__main__":
    sys.exit(main())
