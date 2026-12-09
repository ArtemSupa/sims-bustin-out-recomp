#!/usr/bin/env python3
"""Encuentra paletas del juego en la ROM y arma mods que las cambien.

POR QUE LAS PALETAS. En este juego los graficos estan comprimidos (se
busco cada trozo de VRAM vivo dentro de la ROM y no aparece ninguno),
pero las PALETAS estan guardadas tal cual: los 480 bytes de la paleta de
la pantalla de titulo estan verbatim en el offset 0x0fc7232 de la ROM, los
480 iguales. Eso las convierte en el unico contenido del juego que hoy se
puede modificar sin reversear ningun formato -- y alcanza para recolorear
pantallas enteras, que es un mod de verdad.

COMO SE USA, en tres pasos. El tercero no es opcional: ya se dio por bueno
un mod que no se veia (ver el paso 3).

1) Encontrar la paleta de la pantalla que se quiere cambiar. Hace falta un
   volcado de la paleta viva en esa pantalla, que lo da test_boot. OJO con
   llegar DE VERDAD a la pantalla: los CSV de entrada aprietan botones en
   frames concretos, y cortar antes deja el juego en otra pantalla -- asi
   se parcheo una vez la paleta de la seleccion de idioma creyendo que era
   la del menu.

       BOOT_INPUT_CSV=tools/trace/inputs/to_name_done.csv \\
       BOOT_FRAME_LIMIT=1000 BOOT_TRACE_OUT_DIR=/tmp/tr \\
       BOOT_TRACE_EVERY=900 ./build/test_boot.exe

       python tools/mods/paleta.py buscar /tmp/tr/frame900_palram.bin

   Pantallas ya ubicadas: titulo en el frame 900 de to_name_done.csv,
   seleccion de idioma en el frame 600 de to_main_menu.csv, nombre del Sim
   en el frame 1200 de to_name_done.csv.

   Imprime, banco por banco, en que offset de la ROM esta cada uno. Un
   banco que no aparezca significa que esa pantalla lo armo por codigo o
   lo trajo comprimido, y entonces no se puede modificar asi.

2) Armar el mod. `hacer` lee la paleta del offset que se le diga, le
   aplica una transformacion y escribe un archivo de mod listo para usar:

       python tools/mods/paleta.py hacer 00fc7232 --colores 240 --efecto rb \\
              --salida rom/sims_mods.txt

   Efectos: `rb` (intercambia rojo y azul), `gris`, `invertir`,
   `tinte:R,G,B`.

   Por defecto parchea TODAS las copias del bloque que haya en la ROM, no
   solo la del offset pedido. Una paleta suele estar repetida y desde
   afuera no se puede saber cual carga el juego: la de la pantalla de
   titulo esta dos veces y la primera no es la buena. Escribir una copia
   que el juego no usa no hace nada malo, asi que parcharlas todas sale
   gratis y elimina la clase de error entera.

3) Verificar que el mod SE VE, que no es lo mismo que que funcione:

       python tools/mods/paleta.py verificar rom/sims_mods.txt \
              --input tools/trace/inputs/to_name_done.csv --frame 900

   Corre el boot con y sin el parche y compara el framebuffer. Mira dos
   cosas, y la segunda es la que decide: cuantos pixeles cambiaron, y
   cuanto cambiaron. Un mod puede cambiar el 95% de la pantalla y ser
   invisible si cada pixel se movio dos tonos -- paso de verdad, con un
   intercambio de rojo y azul sobre un fondo violeta oscuro.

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

    # TODAS las copias del bloque, no solo la que se pidio.
    #
    # POR QUE, y es la leccion mas cara de esta herramienta: una paleta
    # suele estar repetida en la ROM, y NO hay forma de saber desde
    # afuera cual de las copias es la que el juego carga. La paleta de la
    # pantalla de titulo esta dos veces, en 0x08ee3d7a y en 0x08fc7232;
    # parchear la primera (la que devuelve una busqueda) no cambia UN SOLO
    # PIXEL, porque el juego usa la segunda. Eso ya paso (2026-12-09) y
    # costo un "no vi nada" del usuario.
    #
    # Parchear una copia que el juego no usa no hace absolutamente nada
    # malo: son bytes que nadie lee. Asi que parcharlas TODAS es gratis y
    # elimina la clase de error entera, en vez de pedirle al usuario que
    # adivine. Con --solo-una se vuelve al comportamiento literal.
    copias = [off]
    if not args.solo_una:
        copias = []
        i = rom.find(original)
        while i >= 0:
            copias.append(i)
            i = rom.find(original, i + 1)
        if off not in copias:
            copias.append(off)      # no deberia pasar, pero no perderla
        copias.sort()

    nombre = args.nombre or f"Paleta {off:08x} ({args.efecto})"
    lineas = [
        f"# Generado por tools/mods/paleta.py",
        f"# ROM {ROM_BASE + off:#010x}, {n_colores} colores, efecto {args.efecto}.",
        f"# {cambiados} de {n_colores} colores cambiaron.",
    ]
    if len(copias) > 1:
        lineas.append(f"# El bloque esta {len(copias)} veces en la ROM y se "
                      f"parchean todas: desde afuera no se puede saber cual")
        lineas.append(f"# carga el juego, y escribir una copia que no usa no "
                      f"hace nada malo.")
    lineas += [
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
    for copia in copias:
        if len(copias) > 1:
            lineas.append(f"# copia en {ROM_BASE + copia:#010x}")
        for i in range(0, largo, por_linea):
            trozo = nuevos[i:i + por_linea]
            hexs = " ".join(f"{b:02X}" for b in trozo)
            lineas.append(f"{ROM_BASE + copia + i:08x} = {hexs}")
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

    print(f"{salida}: mod \"{nombre}\" con {largo * len(copias)} bytes de "
          f"parche ({cambiados}/{n_colores} colores cambiados"
          + (f", {len(copias)} copias del bloque" if len(copias) > 1 else "")
          + ").")
    if cambiados == 0:
        print("OJO: no cambio ningun color. Ese efecto sobre esos colores no "
              "hace nada (gris sobre grises, tinte 1,1,1, etc.).")
    print()
    print("Verificar que de verdad SE VE, antes de darlo por bueno:")
    print(f"  python tools/mods/paleta.py verificar {salida} "
          f"--input tools/trace/inputs/to_name_done.csv --frame 900")
    return 0


# ------------------------------------------------------------------
# verificar
# ------------------------------------------------------------------
# Un cambio de canal por debajo de esto no se nota mirando la pantalla,
# menos todavia en un GBA escalado. El numero sale de un caso real: un
# intercambio de rojo y azul sobre un fondo violeta oscuro movio el color
# dominante de (74,0,66) a (66,0,74) -- 8 de 255 de diferencia, el 87% de
# la pantalla, y el usuario no vio absolutamente nada (2026-12-09).
DELTA_NOTABLE = 24


def _medir(a: bytes, b: bytes) -> tuple[int, int, int, float, int]:
    """(pixeles, distintos, notables, delta promedio, delta maximo)."""
    n = len(a) // 3
    distintos = 0
    notables = 0
    suma = 0
    maxd = 0
    for i in range(n):
        pa = a[3 * i:3 * i + 3]
        pb = b[3 * i:3 * i + 3]
        d = max(abs(x - y) for x, y in zip(pa, pb))
        if d:
            distintos += 1
        if d >= DELTA_NOTABLE:
            notables += 1
        suma += d
        if d > maxd:
            maxd = d
    return n, distintos, notables, suma / n if n else 0.0, maxd


def cmd_verificar(args: argparse.Namespace) -> int:
    """Corre el juego con y sin el mod y compara el framebuffer.

    POR QUE MIDE DOS COSAS Y NO UNA. "Cuantos pixeles cambiaron" no
    alcanza: un mod puede cambiar el 95% de la pantalla y ser invisible si
    cada pixel se movio dos tonos. Eso paso de verdad (2026-12-09): un
    intercambio de rojo y azul sobre un fondo violeta oscuro dio 94,8% de
    pixeles distintos y el usuario no vio nada, porque el color dominante
    pasaba de (74,0,66) a (66,0,74).

    Por eso lo que decide es el DELTA DE CANAL PROMEDIO sobre la pantalla
    entera. Un mod que se ve da decenas sobre 255; uno invisible da menos
    de 5 aunque "cambie" casi todo.
    """
    import os
    import subprocess
    import tempfile

    exe = Path(args.exe)
    if not exe.exists():
        print(f"No esta {exe}. Compilar con: cmake --build build --target test_boot",
              file=sys.stderr)
        return 1
    mod = Path(args.mod)
    if not mod.exists():
        print(f"No esta el mod {mod}", file=sys.stderr)
        return 1

    tmp = Path(tempfile.mkdtemp(prefix="paleta_verif_"))
    salidas = {}
    # "con" NO se puede usar como nombre de carpeta: en Windows CON, PRN,
    # AUX y NUL son nombres de dispositivo reservados y mkdir falla con un
    # "nombre de directorio no valido" que no se parece en nada a la causa.
    for etiqueta, usar_mod in (("base", False), ("parchado", True)):
        d = tmp / etiqueta
        d.mkdir()
        env = dict(os.environ)
        env["BOOT_TRACE_OUT_DIR"] = str(d)
        env["BOOT_TRACE_EVERY"] = str(args.frame)
        env["BOOT_FRAME_LIMIT"] = str(args.frame + 50)
        if args.input:
            env["BOOT_INPUT_CSV"] = args.input
        if usar_mod:
            env["BOOT_MODS"] = str(mod)
        else:
            env.pop("BOOT_MODS", None)
        print(f"  corriendo {etiqueta} ({args.frame + 50} frames)...")
        subprocess.run([str(exe)], env=env, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL, check=False)
        f = d / f"frame{args.frame}_screen.bin"
        if not f.exists():
            print(f"No se genero {f}: el boot no llego al frame {args.frame}",
                  file=sys.stderr)
            return 1
        salidas[etiqueta] = f

    a = salidas["base"].read_bytes()
    b = salidas["parchado"].read_bytes()
    if len(a) != len(b):
        print("los dos framebuffers tienen distinto tamano", file=sys.stderr)
        return 1
    n, distintos, notables, promedio, maxd = _medir(a, b)
    pct_notables = 100.0 * notables / n if n else 0.0

    print()
    print(f"frame {args.frame}:")
    print(f"  pixeles distintos            {distintos}/{n} "
          f"({100 * distintos / n:.1f}%)")
    print(f"  cambiados de forma NOTABLE   {notables}/{n} ({pct_notables:.1f}%)"
          f"   <- lo que decide")
    print(f"  delta de canal promedio      {promedio:.1f}/255")
    print(f"  delta maximo                 {maxd}/255")
    print()

    # Lo que decide es cuanta PANTALLA cambio de forma notable, no el
    # promedio ni la cuenta de pixeles distintos.
    #
    # El promedio no sirve porque mezcla dos cosas opuestas: "cambio
    # poquito en todos lados" (invisible) y "cambio muchisimo en un
    # rincon" (visible pero chico) pueden dar el mismo numero. El caso
    # real que motivo esto daba 94,8% de pixeles distintos y 18,7 de
    # promedio, y era invisible: casi todo el cambio eran 8/255 sobre el
    # fondo. Medido asi da 1,8% de pantalla notable, que es la verdad.
    if distintos == 0:
        print("EL MOD NO HIZO NADA. Si la paleta esta repetida en la ROM, "
              "puede que")
        print("este parcheada la copia que el juego NO usa (correr `hacer` sin "
              "--solo-una,")
        print("que parchea todas). Si no, esa pantalla no usa esa paleta.")
        return 1
    for etiqueta in ("base", "parchado"):
        print(f"  {salidas[etiqueta]}")
    print("Mirarlo:")
    print(f"  python tools/trace/screen_to_png.py {salidas['parchado']}")
    print()
    if pct_notables < 1.0:
        print(f"NO SE VA A NOTAR. Solo el {pct_notables:.1f}% de la pantalla "
              f"cambio de verdad;")
        print("el resto se movio tan poco que no se distingue. Probar un "
              "efecto mas")
        print("fuerte (invertir) u otra paleta.")
        return 1
    if pct_notables < 10.0:
        print(f"CAMBIA ALGO CHICO: el {pct_notables:.1f}% de la pantalla. "
              f"Puede ser lo que")
        print("se queria (un detalle, un boton) o puede ser que la paleta "
              "grande de esta")
        print("pantalla sea otra. Mirar el PNG antes de darlo por bueno.")
        return 0
    print(f"EL MOD SE VE: cambia el {pct_notables:.1f}% de la pantalla.")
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
    h.add_argument("--solo-una", dest="solo_una", action="store_true",
                   help="parchea solo el offset pedido, no todas las copias "
                        "del bloque en la ROM (por defecto se parchean todas, "
                        "ver el comentario en cmd_hacer)")
    h.set_defaults(func=cmd_hacer)

    v = sub.add_parser("verificar", help="corre el juego con y sin el mod y "
                                         "dice si el cambio SE VE")
    v.add_argument("mod", help="archivo de mod a verificar")
    v.add_argument("--frame", type=int, default=900,
                   help="frame a comparar (default 900 = pantalla de titulo)")
    v.add_argument("--input", default="tools/trace/inputs/to_name_done.csv",
                   help="CSV de entrada para llegar a esa pantalla")
    v.add_argument("--exe", default="build/test_boot.exe")
    v.set_defaults(func=cmd_verificar)

    args = ap.parse_args()
    if not ROM_PATH.exists():
        print(f"No esta la ROM en {ROM_PATH}", file=sys.stderr)
        return 1
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
