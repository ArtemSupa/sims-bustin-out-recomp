#!/usr/bin/env python3
"""Verifica la ROM local de The Sims: Bustin' Out (GBA) contra el hash
esperado registrado en docs/HARDWARE.md y extrae los datos del header.

Uso:
    python tools/analysis/verify_rom.py            # verifica contra el hash esperado
    python tools/analysis/verify_rom.py --update    # (re)escribe el hash esperado y el header en docs/HARDWARE.md

La ROM nunca se commitea (ver CLAUDE.md, principio 5): se espera en rom/baserom.gba,
una ruta ignorada por git.
"""

from __future__ import annotations

import argparse
import hashlib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ROM_PATH = ROOT / "rom" / "baserom.gba"
HARDWARE_MD = ROOT / "docs" / "HARDWARE.md"

# Offsets del header de ROM de GBA (GBATEK, "GBA Cartridge Header")
HEADER_TITLE_OFF = 0xA0
HEADER_TITLE_LEN = 12
HEADER_GAMECODE_OFF = 0xAC
HEADER_GAMECODE_LEN = 4
HEADER_MAKERCODE_OFF = 0xB0
HEADER_MAKERCODE_LEN = 2
HEADER_FIXED_OFF = 0xB2
HEADER_VERSION_OFF = 0xBC
HEADER_COMPLEMENT_OFF = 0xBD

MARKER_START = "<!-- ROM-INFO:START -->"
MARKER_END = "<!-- ROM-INFO:END -->"


def read_header(data: bytes) -> dict:
    title = data[HEADER_TITLE_OFF:HEADER_TITLE_OFF + HEADER_TITLE_LEN]
    game_code = data[HEADER_GAMECODE_OFF:HEADER_GAMECODE_OFF + HEADER_GAMECODE_LEN]
    maker_code = data[HEADER_MAKERCODE_OFF:HEADER_MAKERCODE_OFF + HEADER_MAKERCODE_LEN]
    fixed = data[HEADER_FIXED_OFF]
    version = data[HEADER_VERSION_OFF]
    complement = data[HEADER_COMPLEMENT_OFF]

    # Checksum de header: -(suma de bytes 0xA0..0xBC + 0x19) mod 256 debe ser el
    # byte de complemento en 0xBD.
    checksum_region = data[HEADER_TITLE_OFF:HEADER_COMPLEMENT_OFF]
    computed = (-(sum(checksum_region) + 0x19)) & 0xFF

    return {
        "title": title.decode("ascii", errors="replace").rstrip("\x00"),
        "game_code": game_code.decode("ascii", errors="replace"),
        "maker_code": maker_code.decode("ascii", errors="replace"),
        "fixed_byte_ok": fixed == 0x96,
        "version": version,
        "header_checksum_ok": computed == complement,
    }


def load_expected_sha1() -> str | None:
    if not HARDWARE_MD.exists():
        return None
    text = HARDWARE_MD.read_text(encoding="utf-8")
    m = re.search(r"SHA1 esperado:\**\s*`([0-9a-fA-F]{40})`", text)
    return m.group(1).lower() if m else None


def render_section(sha1: str, size: int, header: dict) -> str:
    return (
        f"{MARKER_START}\n"
        "### Header de la ROM (generado por `tools/analysis/verify_rom.py`)\n\n"
        "- **Archivo:** `rom/baserom.gba`\n"
        f"- **SHA1 esperado:** `{sha1}`\n"
        f"- **Tamaño:** {size} bytes ({size / (1024 * 1024):.2f} MiB)\n"
        f"- **Título:** `{header['title']}`\n"
        f"- **Código de juego:** `{header['game_code']}`\n"
        f"- **Código de fabricante:** `{header['maker_code']}`\n"
        f"- **Byte fijo (0x96) OK:** {header['fixed_byte_ok']}\n"
        f"- **Versión de software:** {header['version']}\n"
        f"- **Checksum de header OK:** {header['header_checksum_ok']}\n"
        f"{MARKER_END}"
    )


def write_rom_info(sha1: str, size: int, header: dict) -> None:
    section = render_section(sha1, size, header)

    if HARDWARE_MD.exists():
        text = HARDWARE_MD.read_text(encoding="utf-8")
    else:
        text = "# HARDWARE.md\n\n"

    if MARKER_START in text and MARKER_END in text:
        text = re.sub(
            re.escape(MARKER_START) + r".*?" + re.escape(MARKER_END),
            section,
            text,
            flags=re.DOTALL,
        )
    else:
        text = text.rstrip() + "\n\n" + section + "\n"

    HARDWARE_MD.write_text(text, encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--update",
        action="store_true",
        help="Registra el SHA1/header actuales como los esperados en docs/HARDWARE.md. "
        "Usar solo la primera vez que se coloca la ROM, o si el usuario autoriza "
        "explícitamente un cambio de versión de ROM.",
    )
    args = parser.parse_args()

    if not ROM_PATH.exists():
        print(f"ERROR: no se encontró la ROM en {ROM_PATH}", file=sys.stderr)
        print(
            "Coloca tu copia local de la ROM en rom/baserom.gba (no se commitea).",
            file=sys.stderr,
        )
        return 1

    data = ROM_PATH.read_bytes()
    sha1 = hashlib.sha1(data).hexdigest()
    header = read_header(data)
    expected = load_expected_sha1()

    print(f"Archivo:            {ROM_PATH}")
    print(f"Tamaño:             {len(data)} bytes")
    print(f"SHA1:               {sha1}")
    print(f"Título:             {header['title']}")
    print(f"Código de juego:    {header['game_code']}")
    print(f"Código fabricante:  {header['maker_code']}")
    print(f"Byte fijo OK:       {header['fixed_byte_ok']}")
    print(f"Versión:            {header['version']}")
    print(f"Checksum header OK: {header['header_checksum_ok']}")

    if args.update or expected is None:
        write_rom_info(sha1, len(data), header)
        print(f"\ndocs/HARDWARE.md actualizado con SHA1 esperado = {sha1}")
        return 0

    if sha1.lower() != expected:
        print("\nERROR: el SHA1 de la ROM no coincide con el esperado.", file=sys.stderr)
        print(f"  esperado: {expected}", file=sys.stderr)
        print(f"  obtenido: {sha1}", file=sys.stderr)
        return 1

    print("\nOK: la ROM coincide con el hash esperado.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
