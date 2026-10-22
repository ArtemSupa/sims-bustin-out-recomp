#!/usr/bin/env python3
"""Compara la traza de `test_boot` (NUESTRA simulación, no BizHawk) contra
una traza golden en tests/golden/, y reporta el primer frame/región donde
diverge (criterio de salida de la Fase 2 del CLAUDE.md: "los tests pueden
comparar CUALQUIER BINARIO contra las trazas golden").

A diferencia de tests/compare_trace.py (que re-grabra con BizHawk para
verificar que la traza golden sigue siendo reproducible contra el
emulador de referencia), este script corre test_boot.exe con
BOOT_TRACE_OUT_DIR seteada -- test_boot vuelca los mismos datos crudos
que tools/trace/record_trace.lua (EWRAM/IWRAM/VRAM/PALRAM/OAM +
framebuffer convertido a RGB8), y este script los hashea con el mismo
formato CSV_HEADER para comparar fila por fila.

Uso:
    python tests/compare_boot_trace.py tests/golden/boot_120.csv [--boot-exe build/test_boot.exe]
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
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "trace"))

from run_trace import CSV_HEADER, REGIONS  # noqa: E402


def load_csv(path: Path) -> list[dict]:
    with open(path, newline="") as f:
        return list(csv.DictReader(f))


def build_own_trace_csv(scratch_dir: Path, num_frames: int, out_csv: Path) -> None:
    """Igual que run_trace.build_trace_csv(), pero el screen ya está en
    RGB8 crudo (test_boot lo vuelca directo, sin PNG) -- se hashea tal
    cual, sin decodificar nada."""
    out_csv.parent.mkdir(parents=True, exist_ok=True)
    with open(out_csv, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(CSV_HEADER)
        for frame in range(num_frames):
            row = [frame]
            for region in REGIONS:
                data = (scratch_dir / f"frame{frame}_{region}.bin").read_bytes()
                row.append(hashlib.sha1(data).hexdigest())
            screen_data = (scratch_dir / f"frame{frame}_screen.bin").read_bytes()
            row.append(hashlib.sha1(screen_data).hexdigest())
            writer.writerow(row)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("golden_csv", help="Traza golden a comparar, ej. tests/golden/boot_120.csv")
    parser.add_argument("--boot-exe", default=str(ROOT / "build" / "test_boot.exe"),
                         help="Ruta al binario test_boot ya compilado")
    parser.add_argument("--keep-scratch", action="store_true", help="No borrar el directorio de scratch (debug)")
    args = parser.parse_args()

    golden_csv = Path(args.golden_csv)
    meta_path = golden_csv.with_suffix(".meta.json")
    if not golden_csv.exists() or not meta_path.exists():
        print(f"ERROR: falta {golden_csv} o {meta_path}", file=sys.stderr)
        return 1

    meta = json.loads(meta_path.read_text(encoding="utf-8"))
    if meta["inputs"] is not None:
        print("ERROR: esta traza golden usa una secuencia de input real; "
              "test_boot todavía no sabe reproducir inputs (Fase 5, pendiente)", file=sys.stderr)
        return 1

    rom = ROOT / "rom" / "baserom.gba"
    if not rom.exists():
        print(f"ERROR: no se encontró la ROM en {rom}", file=sys.stderr)
        return 1
    rom_sha1 = hashlib.sha1(rom.read_bytes()).hexdigest()
    if rom_sha1 != meta["rom_sha1"]:
        print("ERROR: la ROM local no coincide con la que generó esta traza golden.", file=sys.stderr)
        print(f"  esperado: {meta['rom_sha1']}", file=sys.stderr)
        print(f"  obtenido: {rom_sha1}", file=sys.stderr)
        return 1

    boot_exe = Path(args.boot_exe)
    if not boot_exe.exists():
        print(f"ERROR: no se encontró el binario de test_boot en {boot_exe} "
              "(compilarlo con cmake --build primero)", file=sys.stderr)
        return 1

    scratch_dir = Path(tempfile.mkdtemp(prefix="gba_own_trace_"))
    try:
        env = os.environ.copy()
        env["BOOT_TRACE_OUT_DIR"] = str(scratch_dir)
        print(f"Corriendo {boot_exe} con BOOT_TRACE_OUT_DIR={scratch_dir} ...")
        result = subprocess.run([str(boot_exe)], env=env, cwd=ROOT, capture_output=True, text=True)
        print(result.stdout)
        if result.returncode != 0:
            print(f"ERROR: test_boot salió con código {result.returncode}", file=sys.stderr)
            print(result.stderr, file=sys.stderr)
            return 1

        fresh_csv = scratch_dir / "fresh_trace.csv"
        build_own_trace_csv(scratch_dir, meta["frames"], fresh_csv)

        golden_rows = load_csv(golden_csv)
        fresh_rows = load_csv(fresh_csv)
    finally:
        if not args.keep_scratch:
            shutil.rmtree(scratch_dir, ignore_errors=True)
        else:
            print(f"Scratch conservado en {scratch_dir}")

    regions = CSV_HEADER[1:]
    for golden_row, fresh_row in zip(golden_rows, fresh_rows):
        frame = golden_row["frame"]
        for region in regions:
            if golden_row[region] != fresh_row[region]:
                print(f"DIVERGENCIA en frame {frame}, {region}:")
                print(f"  golden: {golden_row[region]}")
                print(f"  actual: {fresh_row[region]}")
                return 1

    print(f"OK: {len(golden_rows)} frames coinciden exactamente con {golden_csv}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
