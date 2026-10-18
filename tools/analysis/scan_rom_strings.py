#!/usr/bin/env python3
"""Busca strings ASCII conocidas en rom/baserom.gba que puedan identificar
el chip de guardado, el motor de sonido o el compilador original, y muestra
el contexto alrededor de cada hit para distinguir texto real de
coincidencias de bytes al azar.

Uso:
    python tools/analysis/scan_rom_strings.py
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ROM_PATH = ROOT / "rom" / "baserom.gba"

# Candidatas conocidas para cada categoria (ver docs/HARDWARE.md para los
# hallazgos confirmados). Las de guardado son tags de version que la
# libreria oficial de backup del AGB SDK compila dentro del binario.
PATTERNS = [
    b"SRAM",
    b"EEPROM",
    b"FLASH",
    b"SAPPY",
    b"sappy",
    b"M4A",
    b"MP2K",
    b"CodeWarrior",
    b"GCC",
    b"arm-none-eabi",
    b"Metrowerks",
]


def show_context(data: bytes, offsets: list[int], pre: int = 16, post: int = 24) -> None:
    for off in offsets:
        chunk = data[max(0, off - pre):off + post]
        printable = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        print(f"  0x{off:X}: {printable!r}")


def main() -> int:
    if not ROM_PATH.exists():
        print(f"ERROR: no se encontró la ROM en {ROM_PATH}", file=sys.stderr)
        return 1

    data = ROM_PATH.read_bytes()

    for pattern in PATTERNS:
        offsets = [m.start() for m in re.finditer(re.escape(pattern), data)]
        print(f"{pattern.decode()}: {len(offsets)} hit(s)")
        if offsets:
            show_context(data, offsets[:5])
        print()

    return 0


if __name__ == "__main__":
    sys.exit(main())
