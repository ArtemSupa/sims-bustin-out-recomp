#!/usr/bin/env python3
"""Convierte los volcados de framebuffer de `BOOT_TRACE_OUT_DIR`
(`frameN_screen.bin`, 240x160 pixeles RGB8 crudos, fila por fila -- ver
`dump_screen()` en tests/runtime/test_boot.c) a PNG, para poder MIRAR lo
que nuestro runtime dibujo.

Por que hacia falta: el proyecto ya tenia `png_decode.py`, que va en la
direccion contraria (PNG de BizHawk -> RGB8) para comparar hashes. Pero
comparar hashes dice "difiere", no "que se ve". Varias veces en este
proyecto la unica forma de entender un bug de render fue abrir la imagen
(el logo de EA, el color de la seleccion de idioma), y hasta ahora eso se
hacia a mano.

Escribe PNG con la biblioteca estandar (zlib + struct), sin dependencias.

Uso:
    python tools/trace/screen_to_png.py traces/es/frame1210_screen.bin
    python tools/trace/screen_to_png.py --dir traces/es --frames 1155,1210,1399
    python tools/trace/screen_to_png.py --dir traces/es --every 100
"""

from __future__ import annotations

import argparse
import struct
import sys
import zlib
from pathlib import Path

WIDTH = 240
HEIGHT = 160
BYTES_PER_PIXEL = 3


def encode_png(rgb: bytes, width: int = WIDTH, height: int = HEIGHT) -> bytes:
    """RGB8 crudo -> PNG de 8 bits por canal, sin filtro (filtro 0 por
    fila, que es lo que pide el formato antes de cada scanline)."""
    expected = width * height * BYTES_PER_PIXEL
    if len(rgb) != expected:
        raise ValueError(f"se esperaban {expected} bytes ({width}x{height} RGB8), "
                         f"vinieron {len(rgb)}")

    raw = bytearray()
    stride = width * BYTES_PER_PIXEL
    for y in range(height):
        raw.append(0)  # filtro "None" para esta fila
        raw += rgb[y * stride:(y + 1) * stride]

    def chunk(tag: bytes, data: bytes) -> bytes:
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)  # 2 = truecolor
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", ihdr)
            + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
            + chunk(b"IEND", b""))


def convert(path: Path, out: Path | None = None) -> Path:
    out = out or path.with_suffix(".png")
    out.write_bytes(encode_png(path.read_bytes()))
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("files", nargs="*", type=Path,
                        help="archivos frameN_screen.bin a convertir")
    parser.add_argument("--dir", type=Path, default=None,
                        help="directorio de volcados (BOOT_TRACE_OUT_DIR)")
    parser.add_argument("--frames", default=None,
                        help="lista de frames separados por coma, con --dir")
    parser.add_argument("--every", type=int, default=None,
                        help="convertir 1 de cada N frames, con --dir")
    args = parser.parse_args()

    targets: list[Path] = list(args.files)
    if args.dir is not None:
        if args.frames:
            targets += [args.dir / f"frame{int(n)}_screen.bin"
                        for n in args.frames.split(",")]
        else:
            found = sorted(args.dir.glob("frame*_screen.bin"),
                           key=lambda p: int(p.name[len("frame"):-len("_screen.bin")]))
            if args.every:
                found = [p for p in found
                         if int(p.name[len("frame"):-len("_screen.bin")]) % args.every == 0]
            targets += found

    if not targets:
        print("no hay nada para convertir (pasar archivos, o --dir con --frames/--every)",
              file=sys.stderr)
        return 1

    missing = 0
    for path in targets:
        if not path.exists():
            print(f"  falta {path}", file=sys.stderr)
            missing += 1
            continue
        out = convert(path)
        print(f"  {out}")
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
