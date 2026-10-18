"""Decodificador PNG minimo, solo para los screenshots que genera
BizHawk (siempre 8 bits por canal, RGB sin alpha, sin interlace). No es un
decodificador PNG general -- alcanza para extraer los pixeles crudos y
poder hashearlos, sin agregar una dependencia externa (Pillow, etc.)."""

from __future__ import annotations

import struct
import zlib


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def decode_png_rgb8(data: bytes) -> bytes:
    """Devuelve los pixeles crudos (width*height*3 bytes, RGB) de un PNG
    8-bit truecolor sin interlace. Lanza ValueError si el PNG no calza con
    ese formato esperado."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("no es un archivo PNG")

    pos = 8
    width = height = bit_depth = color_type = interlace = None
    idat = bytearray()

    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        ctype = data[pos + 4:pos + 8]
        chunk_data = data[pos + 8:pos + 8 + length]
        if ctype == b"IHDR":
            width, height, bit_depth, color_type, _comp, _filt, interlace = struct.unpack(
                ">IIBBBBB", chunk_data
            )
        elif ctype == b"IDAT":
            idat.extend(chunk_data)
        elif ctype == b"IEND":
            break
        pos += 8 + length + 4  # length + type + data + CRC

    if width is None:
        raise ValueError("PNG sin IHDR")
    if bit_depth != 8 or color_type != 2 or interlace != 0:
        raise ValueError(
            f"formato PNG no soportado (bit_depth={bit_depth}, color_type={color_type}, "
            f"interlace={interlace}); este decodificador solo entiende RGB8 sin interlace"
        )

    raw = zlib.decompress(bytes(idat))
    bpp = 3  # RGB8
    stride = width * bpp
    out = bytearray(height * stride)
    prev = bytearray(stride)

    offset = 0
    for y in range(height):
        filter_type = raw[offset]
        offset += 1
        line = bytearray(raw[offset:offset + stride])
        offset += stride

        if filter_type == 0:
            pass
        elif filter_type == 1:  # Sub
            for x in range(stride):
                a = line[x - bpp] if x >= bpp else 0
                line[x] = (line[x] + a) & 0xFF
        elif filter_type == 2:  # Up
            for x in range(stride):
                line[x] = (line[x] + prev[x]) & 0xFF
        elif filter_type == 3:  # Average
            for x in range(stride):
                a = line[x - bpp] if x >= bpp else 0
                b = prev[x]
                line[x] = (line[x] + (a + b) // 2) & 0xFF
        elif filter_type == 4:  # Paeth
            for x in range(stride):
                a = line[x - bpp] if x >= bpp else 0
                b = prev[x]
                c = prev[x - bpp] if x >= bpp else 0
                line[x] = (line[x] + _paeth(a, b, c)) & 0xFF
        else:
            raise ValueError(f"tipo de filtro PNG desconocido: {filter_type}")

        out[y * stride:(y + 1) * stride] = line
        prev = line

    return bytes(out)
