#!/usr/bin/env python3
"""Corre la ROM en BizHawk (core mGBA) de forma headless durante N frames,
aplicando opcionalmente una secuencia de input, y genera una traza con el
hash SHA1 por frame de EWRAM/IWRAM/VRAM/PALRAM/OAM y de la pantalla
renderizada.

La traza resultante es solo hashes (20 bytes por región por frame) -- no
contiene datos de la ROM ni assets extraídos, así que es segura de
commitear en tests/golden/ (ver CLAUDE.md, principio 5). Los dumps crudos
intermedios viven en un directorio de scratch temporal que se borra al
terminar.

Uso:
    python tools/trace/run_trace.py --frames 120 --out tests/golden/boot_120.csv
    python tools/trace/run_trace.py --frames 120 --inputs secuencia.csv --out traza.csv

Requiere BizHawk instalado (variable de entorno BIZHAWK_DIR, o la ruta por
defecto detectada vía winget en esta máquina) con su core de GBA (mgba.dll).
"""

from __future__ import annotations

import argparse
import csv
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ROM_PATH = ROOT / "rom" / "baserom.gba"
SCRIPT_DIR = Path(__file__).resolve().parent
LUA_SCRIPT = SCRIPT_DIR / "record_trace.lua"

REGIONS = ["ewram", "iwram", "vram", "palram", "oam"]
CSV_HEADER = ["frame"] + [f"{r}_sha1" for r in REGIONS] + ["screen_sha1"]


def default_bizhawk_dir() -> Path:
    env = os.environ.get("BIZHAWK_DIR")
    if env:
        return Path(env)
    packages = Path(os.environ.get("LOCALAPPDATA", "")) / "Microsoft" / "WinGet" / "Packages"
    matches = list(packages.glob("TASEmulators.BizHawk_*"))
    if matches:
        return matches[0]
    return Path("C:/BizHawk")


def find_emuhawk(bizhawk_dir: Path) -> Path:
    exe = bizhawk_dir / "EmuHawk.exe"
    if not exe.exists():
        raise FileNotFoundError(f"No se encontró EmuHawk.exe en {bizhawk_dir}")
    return exe


def record(rom: Path, num_frames: int, inputs_csv: Path | None, bizhawk_dir: Path, scratch_dir: Path) -> None:
    emuhawk = find_emuhawk(bizhawk_dir)

    config_path = scratch_dir / "trace_config.txt"
    lines = [f"num_frames={num_frames}", f"out_dir={scratch_dir}"]
    # TRACE_EVERY: volcar 1 de cada N frames (default 1 = todos). Un
    # volcado completo son ~500 KB por frame, asi que una corrida de
    # miles de frames llena varios GB cuando lo que se quiere mirar son
    # unos pocos. Mismo muestreo que BOOT_TRACE_EVERY del lado nuestro,
    # para poder comparar frame contra frame.
    every = os.environ.get("TRACE_EVERY")
    if every:
        lines.append(f"every={int(every)}")
    if inputs_csv:
        # Ruta absoluta: el cwd de EmuHawk al arrancar no es la raiz del
        # repo, asi que una ruta relativa no se resuelve del lado de Lua.
        lines.append(f"inputs={inputs_csv.resolve()}")
    config_path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    env = os.environ.copy()
    env["TRACE_CONFIG_PATH"] = str(config_path)

    cmd = [str(emuhawk), "--chromeless", f"--lua={LUA_SCRIPT}", str(rom)]
    result = subprocess.run(cmd, env=env)
    if result.returncode != 0:
        raise RuntimeError(f"EmuHawk salió con código {result.returncode}")


def build_trace_csv(scratch_dir: Path, num_frames: int, out_csv: Path) -> None:
    sys.path.insert(0, str(SCRIPT_DIR))
    from png_decode import decode_png_rgb8  # noqa: E402

    out_csv.parent.mkdir(parents=True, exist_ok=True)
    with open(out_csv, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(CSV_HEADER)
        for frame in range(num_frames):
            # Con TRACE_EVERY > 1 la mayoria de los frames no tiene
            # volcado: se saltean en vez de reventar.
            screen = scratch_dir / f"frame{frame}_screen.png"
            if not screen.exists():
                continue
            row = [frame]
            for region in REGIONS:
                data = (scratch_dir / f"frame{frame}_{region}.bin").read_bytes()
                row.append(hashlib.sha1(data).hexdigest())
            pixels = decode_png_rgb8(screen.read_bytes())
            row.append(hashlib.sha1(pixels).hexdigest())
            writer.writerow(row)


def write_meta(out_csv: Path, rom: Path, num_frames: int, inputs_csv: Path | None) -> None:
    """Escribe <out_csv con extension .meta.json> con los parámetros
    necesarios para reproducir esta traza exactamente (usado por
    tests/compare_trace.py para no comparar trazas de ROMs distintas)."""
    meta = {
        "rom_sha1": hashlib.sha1(rom.read_bytes()).hexdigest(),
        "frames": num_frames,
        "inputs": str(inputs_csv) if inputs_csv else None,
    }
    meta_path = out_csv.with_suffix(".meta.json")
    meta_path.write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--rom", default=str(ROM_PATH), help="Ruta a la ROM (default: rom/baserom.gba)")
    parser.add_argument("--frames", type=int, required=True, help="Cantidad de frames a avanzar")
    parser.add_argument("--inputs", default=None, help="CSV de secuencia de input (opcional)")
    parser.add_argument("--out", required=True, help="Ruta del CSV de salida con los hashes por frame")
    parser.add_argument("--bizhawk-dir", default=None, help="Directorio de instalación de BizHawk")
    parser.add_argument("--keep-scratch", action="store_true", help="No borrar el directorio de scratch (debug)")
    args = parser.parse_args()

    rom = Path(args.rom)
    if not rom.exists():
        print(f"ERROR: no se encontró la ROM en {rom}", file=sys.stderr)
        return 1

    bizhawk_dir = Path(args.bizhawk_dir) if args.bizhawk_dir else default_bizhawk_dir()
    inputs_csv = Path(args.inputs) if args.inputs else None

    scratch_dir = Path(tempfile.mkdtemp(prefix="gba_trace_"))
    try:
        print(f"Grabando {args.frames} frames (scratch: {scratch_dir}) ...")
        t0 = time.time()
        record(rom, args.frames, inputs_csv, bizhawk_dir, scratch_dir)
        print(f"Grabación terminada en {time.time() - t0:.1f}s. Calculando hashes...")
        out_csv = Path(args.out)
        build_trace_csv(scratch_dir, args.frames, out_csv)
        write_meta(out_csv, rom, args.frames, inputs_csv)
        print(f"Traza escrita en {args.out}")
    finally:
        if not args.keep_scratch:
            shutil.rmtree(scratch_dir, ignore_errors=True)
        else:
            print(f"Scratch conservado en {scratch_dir}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
