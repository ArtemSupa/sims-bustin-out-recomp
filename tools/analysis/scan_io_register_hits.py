#!/usr/bin/env python3
"""Escanea funciones ya lifteadas (generated/*.c) buscando lecturas de
literal pool que apuntan a registros de I/O del GBA (0x04000000-0x040003FF).

El codegen del lifter traduce "ldr rX, [pc, #imm]" (constantes que no
caben como inmediato Thumb/ARM, como casi cualquier direccion de I/O)
como `mem_read32(UINT32_C(<direccion ROM del literal pool>))` -- la
direccion de ROM queda como texto en el .c generado, pero el VALOR que
hay ahi (ej. 0x04000204 para REG_WAITCNT) NO aparece como texto: hay que
leerlo de la ROM real. Este script hace eso para cada funcion dada,
cruza el valor contra una tabla de registros conocidos de GBATEK, y
reporta los hits -- una forma rapida de ir nombrando subsistemas sin
decompilar a mano cada uno.

Uso:
    python tools/analysis/scan_io_register_hits.py 0800109c 0800ad04 ...
    python tools/analysis/scan_io_register_hits.py --all   # las 384 que compilan

No modifica nada; es una herramienta de lectura/triage, igual que
scan_rom_strings.py en Fase 1.
"""
import argparse
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ROM_PATH = ROOT / "rom" / "baserom.gba"
GENERATED_DIR = ROOT / "generated"

LITERAL_RE = re.compile(r"mem_read32\(UINT32_C\((0x[0-9a-fA-F]+)\)\)")

# Subconjunto de registros de I/O conocidos (GBATEK) que ya nos importan
# para este proyecto -- ampliar a medida que haga falta. Direcciones
# exactas, sin alias por alineacion (ver bug corregido mas abajo: antes
# se enmascaraba a multiplo de 4, lo que confundia pares de registros de
# 16 bits separados por solo 2 bytes, ej. DISPSTAT 0x04 vs VCOUNT 0x06).
KNOWN_IO_REGS = {
    0x04000000: "REG_DISPCNT",
    0x04000004: "REG_DISPSTAT",
    0x04000006: "REG_VCOUNT",
    0x04000008: "REG_BG0CNT",
    0x0400000A: "REG_BG1CNT",
    0x0400000C: "REG_BG2CNT",
    0x0400000E: "REG_BG3CNT",
    0x04000010: "REG_BG0HOFS",
    0x04000012: "REG_BG0VOFS",
    0x04000020: "REG_BG2PA",
    0x04000022: "REG_BG2PB",
    0x04000024: "REG_BG2PC",
    0x04000026: "REG_BG2PD",
    0x04000028: "REG_BG2X",
    0x0400002C: "REG_BG2Y",
    0x04000030: "REG_BG3PA",
    0x04000032: "REG_BG3PB",
    0x04000034: "REG_BG3PC",
    0x04000036: "REG_BG3PD",
    0x04000038: "REG_BG3X",
    0x0400003C: "REG_BG3Y",
    0x04000040: "REG_WIN0H",
    0x04000042: "REG_WIN1H",
    0x04000044: "REG_WIN0V",
    0x04000046: "REG_WIN1V",
    0x04000048: "REG_WININ",
    0x0400004A: "REG_WINOUT",
    0x0400004C: "REG_MOSAIC",
    0x04000050: "REG_BLDCNT",
    0x04000052: "REG_BLDALPHA",
    0x04000054: "REG_BLDY",
    0x04000060: "REG_SOUND1CNT_L",
    0x04000062: "REG_SOUND1CNT_H",
    0x04000064: "REG_SOUND1CNT_X",
    0x04000068: "REG_SOUND2CNT_L",
    0x0400006C: "REG_SOUND2CNT_H",
    0x04000070: "REG_SOUND3CNT_L",
    0x04000072: "REG_SOUND3CNT_H",
    0x04000074: "REG_SOUND3CNT_X",
    0x04000078: "REG_SOUND4CNT_L",
    0x0400007C: "REG_SOUND4CNT_H",
    0x04000080: "REG_SOUNDCNT_L",
    0x04000082: "REG_SOUNDCNT_H",
    0x04000084: "REG_SOUNDCNT_X",
    0x04000088: "REG_SOUNDBIAS",
    0x040000A0: "REG_FIFO_A",
    0x040000A4: "REG_FIFO_B",
    0x040000B0: "REG_DMA0SAD",
    0x040000B4: "REG_DMA0DAD",
    0x040000B8: "REG_DMA0CNT_L",
    0x040000BA: "REG_DMA0CNT_H",
    0x040000BC: "REG_DMA1SAD",
    0x040000C0: "REG_DMA1DAD",
    0x040000C4: "REG_DMA1CNT_L",
    0x040000C6: "REG_DMA1CNT_H",
    0x040000C8: "REG_DMA2SAD",
    0x040000CC: "REG_DMA2DAD",
    0x040000D0: "REG_DMA2CNT_L",
    0x040000D2: "REG_DMA2CNT_H",
    0x040000D4: "REG_DMA3SAD",
    0x040000D8: "REG_DMA3DAD",
    0x040000DC: "REG_DMA3CNT_L",
    0x040000DE: "REG_DMA3CNT_H",
    0x04000100: "REG_TM0CNT_L",
    0x04000102: "REG_TM0CNT_H",
    0x04000104: "REG_TM1CNT_L",
    0x04000106: "REG_TM1CNT_H",
    0x04000108: "REG_TM2CNT_L",
    0x0400010A: "REG_TM2CNT_H",
    0x0400010C: "REG_TM3CNT_L",
    0x0400010E: "REG_TM3CNT_H",
    0x04000120: "REG_SIODATA32",
    0x04000128: "REG_SIOCNT",
    0x0400012A: "REG_SIODATA8",
    0x04000130: "REG_KEYINPUT",
    0x04000132: "REG_KEYCNT",
    0x04000134: "REG_RCNT",
    0x04000200: "REG_IE",
    0x04000202: "REG_IF",
    0x04000204: "REG_WAITCNT",
    0x04000208: "REG_IME",
    0x04000300: "REG_POSTFLG",
    0x04000301: "REG_HALTCNT",
}


def load_rom() -> bytes:
    if not ROM_PATH.exists():
        sys.exit(f"no se encontro la ROM en {ROM_PATH}")
    return ROM_PATH.read_bytes()


def rom_read32(rom: bytes, addr: int) -> int:
    off = addr - 0x08000000
    if off < 0 or off + 4 > len(rom):
        return None
    return struct.unpack_from("<I", rom, off)[0]


def scan_function(rom: bytes, func_addr: str):
    path = GENERATED_DIR / f"func_{func_addr}.c"
    if not path.exists():
        return []
    text = path.read_text()
    hits = []
    for m in LITERAL_RE.finditer(text):
        rom_addr = int(m.group(1), 16)
        value = rom_read32(rom, rom_addr)
        if value is None:
            continue
        if 0x04000000 <= value <= 0x040003FF:
            name = KNOWN_IO_REGS.get(value)
            hits.append((rom_addr, value, name))
    return hits


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("functions", nargs="*", help="direcciones hex (sin 0x), ej. 0800109c")
    parser.add_argument("--all", action="store_true", help="escanea todos los generated/func_*.c")
    args = parser.parse_args()

    rom = load_rom()

    if args.all:
        targets = sorted(p.stem[len("func_"):] for p in GENERATED_DIR.glob("func_*.c"))
    else:
        if not args.functions:
            parser.error("pasa direcciones o --all")
        targets = args.functions

    any_hits = False
    for func_addr in targets:
        hits = scan_function(rom, func_addr)
        if hits:
            any_hits = True
            print(f"FUN_{func_addr}:")
            for rom_addr, value, name in hits:
                label = name if name else "(desconocido)"
                print(f"  literal pool 0x{rom_addr:08X} -> 0x{value:08X}  {label}")
    if not any_hits:
        print("sin hits de I/O conocidos")


if __name__ == "__main__":
    main()
