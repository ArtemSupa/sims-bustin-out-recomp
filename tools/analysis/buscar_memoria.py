#!/usr/bin/env python3
"""Busca en la RAM del juego la direccion de un valor (dinero, energia, lo
que sea), comparando volcados sucesivos. Es la tecnica de Cheat Engine,
hecha con archivos para que quede reproducible.

POR QUE EXISTE
--------------
El motor de cheats (src/runtime/cheat.c) sabe aplicar escrituras, pero el
problema de verdad es SABER QUE DIRECCION tocar. Los codigos que circulan
por internet para GBA suelen venir cifrados, y aun los que no, no cubren lo
que uno quiera. Esto lo resuelve sin depender de nadie.

COMO SE USA
-----------
Dentro del juego, F11 escribe un volcado de la RAM (`volcado_001.bin`,
`volcado_002.bin`, ...). Conviene volcar EN PAUSA (tecla P): asi el valor
que se ve en pantalla es exactamente el que esta en la RAM.

Despues, aca se va filtrando. Dos formas, segun se sepa el numero o no:

  SI SE VE EL NUMERO EN PANTALLA (dinero, por ejemplo):

    1. En el juego: pausa, F11.           -> volcado_001.bin
    2. python tools/analysis/buscar_memoria.py volcado_001.bin --valor 2500
    3. Gastar plata. Pausa, F11.          -> volcado_002.bin
    4. python tools/analysis/buscar_memoria.py volcado_002.bin --valor 2300
    5. Repetir hasta que queden pocas.

  SI NO SE VE (una barra de energia, por ejemplo):

    1. Pausa, F11.                        -> volcado_001.bin
    2. python tools/analysis/buscar_memoria.py volcado_001.bin --todo
    3. Dejar que baje. Pausa, F11.        -> volcado_002.bin
    4. python tools/analysis/buscar_memoria.py volcado_002.bin --bajo
    5. Dejar que suba o quedarse quieto, volcar, y filtrar con --subio
       o --igual. Alternar es lo que descarta rapido.

El estado de la busqueda se guarda en `busqueda.json`, asi que cada
invocacion sigue desde donde quedo. `--reiniciar` empieza de cero.

Cuando queden pocas candidatas, se prueban una por una en
`sims_cheats.txt`:

    [Dinero]
    activo = 1
    02001234:32 = 999999

POR QUE EL ANCHO IMPORTA
------------------------
Un contador de 16 bits leido como 32 no se encuentra nunca. Por defecto se
buscan los tres anchos a la vez (8, 16 y 32) y el informe dice cual es cada
candidata; con `--ancho` se acota si ya se sabe.
"""

from __future__ import annotations

import argparse
import json
import os
import struct
import sys
from pathlib import Path

# Mismo formato que escribe ramdump_save() en src/platform/sdl_platform.c:
# EWRAM y despues IWRAM, crudos y sin encabezado.
EWRAM_BASE = 0x02000000
EWRAM_SIZE = 0x00040000
IWRAM_BASE = 0x03000000
IWRAM_SIZE = 0x00008000
DUMP_SIZE = EWRAM_SIZE + IWRAM_SIZE

ESTADO = "busqueda.json"


def offset_to_address(off: int) -> int:
    if off < EWRAM_SIZE:
        return EWRAM_BASE + off
    return IWRAM_BASE + (off - EWRAM_SIZE)


def leer_volcado(path: str) -> bytes:
    data = Path(path).read_bytes()
    if len(data) != DUMP_SIZE:
        raise SystemExit(
            f"{path} tiene {len(data)} bytes; se esperaban {DUMP_SIZE} "
            f"(256 KB de EWRAM + 32 KB de IWRAM). ¿Es un volcado del juego?")
    return data


def leer(data: bytes, off: int, ancho: int) -> int:
    if ancho == 8:
        return data[off]
    if ancho == 16:
        return struct.unpack_from("<H", data, off)[0]
    return struct.unpack_from("<I", data, off)[0]


def candidatas_iniciales(data: bytes, anchos: list[int], valor: int | None):
    """Primera pasada: todas las posiciones, o las que ya valen `valor`."""
    out = []
    for ancho in anchos:
        paso = ancho // 8
        tope = DUMP_SIZE - paso + 1
        for off in range(0, tope, paso):
            if valor is None or leer(data, off, ancho) == valor:
                out.append((off, ancho, leer(data, off, ancho)))
    return out


def main() -> int:
    ap = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("volcado", help="el volcado nuevo (volcado_NNN.bin)")
    ap.add_argument("--valor", type=lambda x: int(x, 0),
                    help="el valor que tiene AHORA (decimal, o 0x... en hexa)")
    ap.add_argument("--todo", action="store_true",
                    help="primera pasada sin saber el valor: toma todo")
    ap.add_argument("--bajo", action="store_true", help="bajo desde el volcado anterior")
    ap.add_argument("--subio", action="store_true", help="subio desde el anterior")
    ap.add_argument("--cambio", action="store_true", help="cambio, no importa hacia donde")
    ap.add_argument("--igual", action="store_true", help="NO cambio desde el anterior")
    ap.add_argument("--ancho", type=int, choices=(8, 16, 32),
                    help="acotar a un ancho (por defecto se prueban los tres)")
    ap.add_argument("--reiniciar", action="store_true", help="empezar la busqueda de cero")
    ap.add_argument("--mostrar", type=int, default=20,
                    help="cuantas candidatas listar (default 20)")
    ap.add_argument("--estado", default=ESTADO)
    args = ap.parse_args()

    data = leer_volcado(args.volcado)
    anchos = [args.ancho] if args.ancho else [8, 16, 32]

    filtros = [args.bajo, args.subio, args.cambio, args.igual]
    if sum(1 for f in filtros if f) > 1:
        raise SystemExit("Elegir un solo filtro de comparacion por vez.")

    previo = None
    if not args.reiniciar and os.path.exists(args.estado):
        previo = json.loads(Path(args.estado).read_text(encoding="utf-8"))

    if previo is None:
        if not args.todo and args.valor is None:
            raise SystemExit(
                "Es la primera pasada: hace falta --valor <numero> si se ve en\n"
                "pantalla, o --todo si no se sabe.")
        cands = candidatas_iniciales(data, anchos, args.valor)
        print(f"Primera pasada sobre {args.volcado}: {len(cands)} candidata(s).")
    else:
        anteriores = previo["candidatas"]
        cands = []
        for off, ancho, viejo in anteriores:
            if args.ancho and ancho != args.ancho:
                continue
            nuevo = leer(data, off, ancho)
            if args.valor is not None:
                ok = (nuevo == args.valor)
            elif args.bajo:
                ok = nuevo < viejo
            elif args.subio:
                ok = nuevo > viejo
            elif args.cambio:
                ok = nuevo != viejo
            elif args.igual:
                ok = nuevo == viejo
            else:
                raise SystemExit(
                    "Hace falta un filtro: --valor N, --bajo, --subio, "
                    "--cambio o --igual.")
            if ok:
                cands.append((off, ancho, nuevo))
        print(f"De {len(anteriores)} candidatas quedaron {len(cands)}.")

    Path(args.estado).write_text(
        json.dumps({"volcado": args.volcado, "candidatas": cands}),
        encoding="utf-8")

    if not cands:
        print()
        print("No quedo ninguna. Lo mas probable:")
        print("  - el valor que se ve en pantalla no es el que esta guardado")
        print("    (muchos juegos muestran uno y guardan otro: por ejemplo la")
        print("    energia como 0..100 en pantalla y 0..1000 en memoria);")
        print("  - el filtro no fue el correcto para lo que paso entre volcados;")
        print("  - el dato no esta en EWRAM ni en IWRAM.")
        print("Volver a empezar con --reiniciar --todo y filtrar por")
        print("--bajo / --subio / --igual, que no depende de saber el numero.")
        return 0

    print()
    for off, ancho, val in cands[:args.mostrar]:
        print(f"  0x{offset_to_address(off):08X}:{ancho:<2} = {val}"
              f"  (0x{val:X})")
    if len(cands) > args.mostrar:
        print(f"  ... y {len(cands) - args.mostrar} mas")

    print()
    if len(cands) <= 5:
        print("Ya son pocas: probarlas una por una en sims_cheats.txt.")
        off, ancho, _ = cands[0]
        print()
        print("    [Mi cheat]")
        print("    activo = 1")
        print(f"    {offset_to_address(off):08X}:{ancho} = 999")
    else:
        print("Siguiente paso: hacer que el valor cambie dentro del juego,")
        print("volcar de nuevo (pausa + F11) y volver a filtrar.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
