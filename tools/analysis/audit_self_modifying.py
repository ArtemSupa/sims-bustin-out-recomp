#!/usr/bin/env python3
"""Audita el codigo de IWRAM contra la imagen original de la ROM y reporta
cada palabra que el juego REESCRIBIO en runtime.

POR QUE EXISTE
--------------
Una recompilacion estatica congela el codigo tal como estaba cuando se
analizo. Si el juego reescribe sus propias instrucciones, la funcion C
generada se queda para siempre con UNA de las dos versiones -- y el bug
aparece lejisimo de la causa.

Paso de verdad (2026-12-08): el handler del IRQ de Timer1 del motor de
sonido escribe un `bx lr` encima de `0x0300004C` para desactivar su propia
cola de un solo uso, que es justo la que programa el periodo definitivo del
reloj de muestreo. El proyecto de Ghidra se sembro desde un volcado de IWRAM
tomado DESPUES de ese auto-parche, asi que para nosotros esa cola no
existia: la ultima parte de cada buffer de audio no se reproducia nunca, 15
veces por segundo. El usuario lo oyo como "retrasos o saltos, como
artefactos". Ver docs/DECISIONS.md.

Encontrarlo costo medio dia. Encontrarlo con esto es una corrida: la ROM
tiene la version original de cada bloque que se copia a IWRAM, asi que
cualquier diferencia contra la IWRAM viva ES una automodificacion (o un
dato mutable dentro del cuerpo, que el informe distingue por contexto).

COMO USARLO
-----------
Primero hace falta un volcado de IWRAM de hardware real, en un momento
avanzado de la partida (cuanto mas lejos, mas auto-parches ya ocurrieron):

    tools/trace/dump_iwram.lua   (ver ahi mismo como correrlo con BizHawk)

y despues:

    python tools/analysis/audit_self_modifying.py --iwram volcado.bin

Toda direccion que aparezca en el informe y caiga dentro del cuerpo de una
funcion es candidata a `SELF_MODIFYING` en
tools/lifter/gen_dispatch_table.py, que la saca de la tabla de despacho para
que corra INTERPRETADA -- el interprete lee cada instruccion de la memoria
viva, que es la unica forma de serle fiel a un codigo que se reescribe solo.

COMO ENCUENTRA EL ORIGEN EN LA ROM
----------------------------------
El codigo de IWRAM no se copia de un solo bloque: el juego lo trae de varios
lugares distintos de la ROM. Asi que para cada funcion se busca su cuerpo en
la ROM por FIRMA, probando ventanas en varios offsets -- si el auto-parche
cayo justo en la primera ventana, otra ventana igual lo encuentra. De los
candidatos se queda el que hace coincidir mas palabras del cuerpo, y las que
no coinciden son el resultado.
"""

from __future__ import annotations

import argparse
import csv
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ROM_PATH = ROOT / "rom" / "baserom.gba"
FUNCTIONS_CSV = ROOT / "symbols" / "functions.csv"

IWRAM_BASE = 0x03000000
IWRAM_SIZE = 0x8000
ROM_BASE = 0x08000000

# Ventanas de firma: (offset dentro del cuerpo, cuantos bytes). Varias, para
# que un auto-parche en una no arruine la busqueda entera.
SIGNATURE_WINDOWS = ((0, 24), (24, 24), (48, 24), (12, 16))


def load_iwram_functions() -> list[tuple[int, int, str, str]]:
    out = []
    with open(FUNCTIONS_CSV, newline="") as f:
        for row in csv.DictReader(f):
            addr = int(row["address"], 16)
            if IWRAM_BASE <= addr < IWRAM_BASE + IWRAM_SIZE:
                out.append((addr, int(row["size_bytes"]), row["mode"], row["name"]))
    out.sort()
    return out


def find_rom_base(rom: bytes, body: bytes) -> tuple[int, int] | None:
    """Devuelve (offset en la ROM del cuerpo, palabras que coinciden) para el
    mejor candidato, o None si ninguna ventana aparece en la ROM."""
    best = None
    seen_bases: set[int] = set()
    for win_off, win_len in SIGNATURE_WINDOWS:
        if win_off + win_len > len(body):
            continue
        sig = body[win_off:win_off + win_len]
        start = 0
        while True:
            hit = rom.find(sig, start)
            if hit < 0:
                break
            start = hit + 1
            base = hit - win_off
            if base < 0 or base + len(body) > len(rom) or base in seen_bases:
                continue
            seen_bases.add(base)
            cand = rom[base:base + len(body)]
            matches = sum(1 for i in range(0, len(body) & ~3, 4)
                          if cand[i:i + 4] == body[i:i + 4])
            if best is None or matches > best[1]:
                best = (base, matches)
    return best


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--iwram", required=True,
                    help="volcado binario de IWRAM (32 KB) de hardware real")
    ap.add_argument("--rom", default=str(ROM_PATH))
    args = ap.parse_args()

    rom = Path(args.rom).read_bytes()
    iwram = Path(args.iwram).read_bytes()
    if len(iwram) < IWRAM_SIZE:
        print(f"El volcado de IWRAM tiene {len(iwram)} bytes; se esperaban "
              f"{IWRAM_SIZE}.", file=sys.stderr)
        return 1

    funcs = load_iwram_functions()
    print(f"Auditando {len(funcs)} funciones de IWRAM de symbols/functions.csv")
    print(f"  ROM:    {args.rom}")
    print(f"  IWRAM:  {args.iwram}")
    print()

    sin_origen = []
    total_difs = 0
    for addr, size, mode, name in funcs:
        off = addr - IWRAM_BASE
        body = iwram[off:off + size]
        found = find_rom_base(rom, body)
        if found is None:
            sin_origen.append((addr, size, mode, name))
            continue
        base, _ = found
        difs = []
        for i in range(0, size & ~3, 4):
            w_rom = struct.unpack_from("<I", rom, base + i)[0]
            w_iw = struct.unpack_from("<I", body, i)[0]
            if w_rom != w_iw:
                difs.append((addr + i, ROM_BASE + base + i, w_rom, w_iw))
        if difs:
            total_difs += len(difs)
            print(f"{name} ({mode}, {size} bytes, 0x{addr:08X}) "
                  f"<- ROM 0x{ROM_BASE + base:08X}")
            for a, ra, wr, wi in difs:
                print(f"    0x{a:08X}  ROM(0x{ra:08X})={wr:08x}  IWRAM={wi:08x}")
            print()

    if total_difs == 0:
        print("Ninguna diferencia: ningun cuerpo de funcion de IWRAM se "
              "reescribe en runtime.")
    else:
        print(f"{total_difs} palabra(s) reescritas en runtime.")
        print()
        print("Cada una es codigo AUTOMODIFICANTE o un dato mutable dentro del")
        print("cuerpo. Para las que sean codigo, agregar la funcion a")
        print("SELF_MODIFYING en tools/lifter/gen_dispatch_table.py para que")
        print("corra interpretada en vez de lifteada.")

    if sin_origen:
        print()
        print("Funciones cuyo cuerpo NO se encontro en la ROM (se copian")
        print("comprimidas, se generan en runtime, o estan tan modificadas que")
        print("ninguna ventana de firma calza -- mirarlas a mano):")
        for addr, size, mode, name in sin_origen:
            print(f"    {name} ({mode}, {size} bytes, 0x{addr:08X})")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
