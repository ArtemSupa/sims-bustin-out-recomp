#!/usr/bin/env python3
"""Compara una traza recién grabada contra una traza golden en
tests/golden/, y reporta el primer frame/región donde diverge (criterio de
salida de la Fase 2 del CLAUDE.md).

Lee los parámetros de grabación (ROM, cantidad de frames, secuencia de
input) desde el archivo <golden>.meta.json que escribe
tools/trace/run_trace.py junto con cada traza, para asegurarse de
reproducir exactamente las mismas condiciones.

Uso:
    python tests/compare_trace.py tests/golden/boot_120.csv
"""

from __future__ import annotations

import csv
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "trace"))

from run_trace import CSV_HEADER, build_trace_csv, default_bizhawk_dir, record  # noqa: E402

import shutil
import tempfile


def load_csv(path: Path) -> list[dict]:
    with open(path, newline="") as f:
        return list(csv.DictReader(f))


def main() -> int:
    if len(sys.argv) != 2:
        print(f"Uso: {sys.argv[0]} <traza_golden.csv>", file=sys.stderr)
        return 1

    golden_csv = Path(sys.argv[1])
    meta_path = golden_csv.with_suffix(".meta.json")
    if not golden_csv.exists() or not meta_path.exists():
        print(f"ERROR: falta {golden_csv} o {meta_path}", file=sys.stderr)
        return 1

    meta = json.loads(meta_path.read_text(encoding="utf-8"))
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

    inputs_csv = Path(meta["inputs"]) if meta["inputs"] else None

    scratch_dir = Path(tempfile.mkdtemp(prefix="gba_trace_verify_"))
    try:
        bizhawk_dir = default_bizhawk_dir()
        record(rom, meta["frames"], inputs_csv, bizhawk_dir, scratch_dir)

        fresh_csv = scratch_dir / "fresh_trace.csv"
        build_trace_csv(scratch_dir, meta["frames"], fresh_csv)

        golden_rows = load_csv(golden_csv)
        fresh_rows = load_csv(fresh_csv)
    finally:
        shutil.rmtree(scratch_dir, ignore_errors=True)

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
