#!/usr/bin/env python3
"""Encuentra paletas del juego en la ROM y arma mods que las cambien.

POR QUE LAS PALETAS. En este juego los graficos estan comprimidos (se
busco cada trozo de VRAM vivo dentro de la ROM y no aparece ninguno),
pero las PALETAS estan guardadas tal cual: los 512 bytes de la paleta de
fondo del menu principal estan verbatim en el offset 0x0eefcce de la ROM,
los 512 iguales. Eso las convierte en el unico contenido del juego que hoy
se puede modificar sin reversear ningun formato -- y alcanza para
recolorear pantallas enteras, que es un mod de verdad.

COMO SE USA, en dos pasos.

1) Encontrar la paleta de la pantalla que se quiere cambiar. Hace falta un
   volcado de la paleta viva en esa pantalla, que lo da test_boot:

       BOOT_INPUT_CSV=tools/trace/inputs/to_main_menu.csv \\
       BOOT_FRAME_LIMIT=640 BOOT_TRACE_OUT_DIR=/tmp/tr \\
       BOOT_TRACE_EVERY=200 ./build/test_boot.exe

       python tools/mods/paleta.py buscar /tmp/tr/frame600_palram.bin

   Imprime, banco por banco, en que offset de la ROM esta cada uno. Un
   banco que no aparezca significa que esa pantalla lo armo por codigo o
   lo trajo comprimido, y entonces no se puede modificar asi.

2) Armar el mod. `hacer` lee la paleta del offset que se le diga, le
   aplica una transformacion y escribe un archivo de mod listo para usar:

       python tools/mods/paleta.py hacer 0eefcce --efecto rb --salida rom/sims_mods.txt

   Efectos: `rb` (intercambia rojo y azul), `gris`, `invertir`,
   `tinte:R,G,B`. Con `--banco N` se toca un solo banco de 16 colores en
   vez de los 16.

EL ARCHIVO QUE SALE NO SE COMMITEA. Son bytes derivados de la ROM
(CLAUDE.md principio 5): es la paleta original con unos bits cambiados.
Por eso .gitignore tapa sims_mods.txt y *.ips. Lo que si va al repo es
esta herramienta, que cualquiera puede correr con su propia ROM.

FORMATO BGR555 (GBATEK, "LCD Color Palettes"): cada color son 16 bits
little endian, bits 0-4 rojo, 5-9 verde, 10-14 azul, bit 15 sin usar. Ojo
que es BGR y no RGB: el rojo esta en los bits BAJOS. Equivocarse ahi da un
resultado que igual se ve "como un mod de color", asi que no se nota solo.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ROM_PATH = ROOT / "rom" / "baserom.gba"

ROM_BASE = 0x08000000
BANK_BYTES = 32          # 16 colores de 2 bytes
PALRAM_BYTES = 1024      # 512 de fondo + 512 de sprites


# ------------------------------------------------------------------
# BGR555
# ------------------------------------------------------------------
def unpack(v: int) -> tuple[int, int, int]:
    return (v & 0x1F, (v >> 5) & 0x1F, (v >> 10) & 0x1F)


def pack(r: int, g: int, b: int) -> int:
    clamp = lambda x: 0 if x < 0 else (31 if x > 31 else x)
    return clamp(r) | (clamp(g) << 5) | (clamp(b) << 10)


def efecto_rb(r, g, b):
    return (b, g, r)


def efecto_gris(r, g, b):
    # Luminancia perceptual (Rec. 601) y no el promedio: con el promedio
    # un rojo saturado y un azul saturado quedan del mismo gris, y una
    # pantalla "en blanco y negro" se vuelve una mancha plana.
    y = round(0.299 * r + 0.587 * g + 0.114 * b)
    return (y, y, y)


def efecto_invertir(r, g, b):
    return (31 - r, 31 - g, 31 - b)


def hacer_tinte(arg: str):
    try:
        partes = [float(x) for x in arg.split(",")]
    except ValueError:
        raise SystemExit(f"tinte: '{arg}' no son tres numeros separados por coma")
    if len(partes) != 3:
        raise SystemExit(f"tinte: hacen falta 3 factores (R,G,B), vinieron {len(partes)}")
    fr, fg, fb = partes
    return lambda r, g, b: (round(r * fr), round(g * fg), round(b * fb))


def resolver_efecto(nombre: str):
    if nombre == "rb":
        return efecto_rb
    if nombre == "gris":
        return efecto_gris
    if nombre == "invertir":
        return efecto_invertir
    if nombre.startswith("tinte:"):
        return hacer_tinte(nombre[len("tinte:"):])
    raise SystemExit(f"efecto desconocido: {nombre} "
                     "(hay: rb, gris, invertir, tinte:R,G,B)")


# ------------------------------------------------------------------
# buscar
# ------------------------------------------------------------------
def cmd_buscar(args: argparse.Namespace) -> int:
    rom = ROM_PATH.read_bytes()
    pal = Path(args.volcado).read_bytes()
    if len(pal) < PALRAM_BYTES:
        print(f"{args.volcado}: son {len(pal)} bytes, se esperaban "
              f"{PALRAM_BYTES} (es un volcado de paleta de BOOT_TRACE_OUT_DIR?)",
              file=sys.stderr)
        return 1

    print(f"{args.volcado}: {len(pal)} bytes de paleta viva")
    print()
    encontrados: list[tuple[int, int]] = []
    for banco in range(PALRAM_BYTES // BANK_BYTES):
        off = banco * BANK_BYTES
        chunk = pal[off:off + BANK_BYTES]
        cual = "fondo " if off < 512 else "sprite"
        n_banco = banco if off < 512 else banco - 16

        if len(set(chunk)) < 4:
            # Un banco casi uniforme (todo ceros, tipico de un banco sin
            # usar) matchearia en miles de lugares de la ROM al azar. Se
            # salta en vez de informar una direccion inventada.
            print(f"  {cual} banco {n_banco:2d}: casi uniforme, se omite "
                  f"(matchearia en cualquier lado)")
            continue

        hits = []
        i = rom.find(chunk)
        while i >= 0 and len(hits) < 3:
            hits.append(i)
            i = rom.find(chunk, i + 1)
        if not hits:
            print(f"  {cual} banco {n_banco:2d}: NO esta en la ROM "
                  f"(comprimido, o armado por codigo)")
            continue
        extra = "" if len(hits) == 1 else f"  (+{len(hits) - 1} mas, ambiguo)"
        print(f"  {cual} banco {n_banco:2d}: ROM {ROM_BASE + hits[0]:#010x}"
              f"  (offset {hits[0]:#09x}){extra}")
        encontrados.append((off, hits[0]))

    # Lo mas util para armar un mod no es el banco suelto sino el BLOQUE
    # contiguo: casi siempre la pantalla entera esta junta en la ROM, y
    # entonces un solo parche la cambia toda.
    print()
    bloques = []
    for off, rom_off in encontrados:
        if bloques and off == bloques[-1][1] and rom_off == bloques[-1][3]:
            bloques[-1][1] = off + BANK_BYTES
            bloques[-1][3] = rom_off + BANK_BYTES
        else:
            bloques.append([off, off + BANK_BYTES, rom_off, rom_off + BANK_BYTES])
    if not bloques:
        print("No se encontro ninguna paleta de esta pantalla en la ROM.")
        return 0

    # Los bancos "casi uniformes" se omitieron arriba porque buscarlos
    # solos da miles de falsos positivos -- pero si estan PEGADOS a un
    # bloque ya encontrado, su posicion en la ROM no hay que buscarla: se
    # deduce, y entonces solo queda verificarla. Asi se recupera, por
    # ejemplo, el banco 0 del menu principal (casi todo negro): el bloque
    # pasa de 192 a 512 bytes y un solo parche cambia la paleta entera.
    #
    # Es la diferencia entre "buscar a ciegas" (ambiguo) y "comprobar una
    # hipotesis concreta" (no ambiguo), que es la misma razon por la que
    # esto se puede afirmar sin adivinar nada.
    for bloque in bloques:
        while bloque[0] >= BANK_BYTES and bloque[2] >= BANK_BYTES:
            pal_a, rom_a = bloque[0] - BANK_BYTES, bloque[2] - BANK_BYTES
            if pal[pal_a:pal_a + BANK_BYTES] != rom[rom_a:rom_a + BANK_BYTES]:
                break
            bloque[0], bloque[2] = pal_a, rom_a
        limite = 512 if bloque[1] <= 512 else PALRAM_BYTES
        while bloque[1] < limite and bloque[3] + BANK_BYTES <= len(rom):
            pal_b, rom_b = bloque[1], bloque[3]
            if pal[pal_b:pal_b + BANK_BYTES] != rom[rom_b:rom_b + BANK_BYTES]:
                break
            bloque[1], bloque[3] = pal_b + BANK_BYTES, rom_b + BANK_BYTES

    print("Bloques contiguos (un parche cada uno cambia todo el bloque):")
    for pal_a, pal_b, rom_a, rom_b in bloques:
        print(f"  paleta {pal_a:#05x}..{pal_b:#05x}  <-  ROM {rom_a:#09x} "
              f"({rom_b - rom_a} bytes, {(rom_b - rom_a) // 2} colores)")
    mejor = max(bloques, key=lambda b: b[3] - b[2])
    print()
    print("Para probar un mod con el bloque mas grande:")
    print(f"  python tools/mods/paleta.py hacer {mejor[2]:08x} "
          f"--colores {(mejor[3] - mejor[2]) // 2} --efecto rb "
          f"--salida rom/sims_mods.txt")
    return 0


# ------------------------------------------------------------------
# hacer
# ------------------------------------------------------------------
def cmd_hacer(args: argparse.Namespace) -> int:
    rom = ROM_PATH.read_bytes()
    off = int(args.offset, 16)
    if off >= ROM_BASE:
        off -= ROM_BASE
    n_colores = args.colores
    largo = n_colores * 2
    if off + largo > len(rom):
        print(f"offset {off:#09x} + {largo} bytes se sale de la ROM "
              f"({len(rom)} bytes)", file=sys.stderr)
        return 1

    transf = resolver_efecto(args.efecto)
    original = rom[off:off + largo]
    nuevos = bytearray()
    cambiados = 0
    for i in range(0, largo, 2):
        v = original[i] | (original[i + 1] << 8)
        alto = v & 0x8000           # el bit 15 no se usa; se conserva igual
        r, g, b = unpack(v)
        nv = pack(*transf(r, g, b)) | alto
        if nv != v:
            cambiados += 1
        nuevos += bytes((nv & 0xFF, (nv >> 8) & 0xFF))

    nombre = args.nombre or f"Paleta {off:08x} ({args.efecto})"
    lineas = [
        f"# Generado por tools/mods/paleta.py",
        f"# ROM {ROM_BASE + off:#010x}, {n_colores} colores, efecto {args.efecto}.",
        f"# {cambiados} de {n_colores} colores cambiaron.",
        f"#",
        f"# NO COMMITEAR: son bytes derivados de la ROM (CLAUDE.md principio 5).",
        f"",
        f"[{nombre}]",
        f"activo = 1",
    ]
    # Se parte en lineas de 16 bytes para que el archivo se pueda leer y
    # editar a mano: una sola linea de 1024 digitos hexadecimales no es
    # revisable, y revisarla es justamente para lo que sirve el formato de
    # texto.
    por_linea = 16
    for i in range(0, largo, por_linea):
        trozo = nuevos[i:i + por_linea]
        hexs = " ".join(f"{b:02X}" for b in trozo)
        lineas.append(f"{ROM_BASE + off + i:08x} = {hexs}")
    texto = "\n".join(lineas) + "\n"

    salida = Path(args.salida)
    if salida.exists() and not args.sobreescribir:
        print(f"{salida} ya existe. Se agrega al final (usar "
              f"--sobreescribir para reemplazarlo).")
        with open(salida, "a", encoding="utf-8") as f:
            f.write("\n" + texto)
    else:
        salida.parent.mkdir(parents=True, exist_ok=True)
        salida.write_text(texto, encoding="utf-8")

    print(f"{salida}: mod \"{nombre}\" con {largo} bytes de parche "
          f"({cambiados}/{n_colores} colores cambiados).")
    if cambiados == 0:
        print("OJO: no cambio ningun color. Ese efecto sobre esos colores no "
              "hace nada (gris sobre grises, tinte 1,1,1, etc.).")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)

    b = sub.add_parser("buscar", help="en que offset de la ROM esta cada "
                                      "banco de un volcado de paleta")
    b.add_argument("volcado", help="frameN_palram.bin de BOOT_TRACE_OUT_DIR")
    b.set_defaults(func=cmd_buscar)

    h = sub.add_parser("hacer", help="arma un archivo de mod que cambia una "
                                     "paleta de la ROM")
    h.add_argument("offset", help="offset en la ROM, hexadecimal (0eefcce) "
                                  "o direccion (08eefcce)")
    h.add_argument("--colores", type=int, default=256,
                   help="cuantos colores de 16 bits tocar (default 256 = "
                        "la paleta de fondo entera)")
    h.add_argument("--efecto", default="rb",
                   help="rb | gris | invertir | tinte:R,G,B")
    h.add_argument("--nombre", default=None, help="nombre del mod")
    h.add_argument("--salida", default="rom/sims_mods.txt")
    h.add_argument("--sobreescribir", action="store_true",
                   help="reemplaza el archivo en vez de agregar al final")
    h.set_defaults(func=cmd_hacer)

    args = ap.parse_args()
    if not ROM_PATH.exists():
        print(f"No esta la ROM en {ROM_PATH}", file=sys.stderr)
        return 1
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
