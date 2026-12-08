#!/usr/bin/env python3
"""Reconstruye el estado COMPLETO de los registros de PPU en un frame
dado, a partir del log de `tools/trace/ppu_feature_probe.lua`, y lo
escribe en el formato `0xDIRECCION=0xVALOR` que consume
`render_real_state` (ver tools/trace/render_real_state.c).

Por que hace falta reconstruirlo en vez de leerlo: en hardware real
muchos registros de PPU son WRITE-ONLY (los scrolls BGxHOFS/VOFS, las
ventanas WIN0H..WIN1V, BLDY, MOSAIC y los parametros afines). Leerlos de
vuelta no devuelve lo que el hardware ve. La sonda los captura
enganchando las ESCRITURAS, asi que el valor vigente en el frame N es la
ultima escritura en cualquier frame <= N.

Los registros que SI son legibles vienen en las lineas `SNAP`, que la
sonda emite solo cuando algo cambia -- asi que vale la ultima `SNAP` con
frame <= N.

Uso:
    python tools/trace/ppu_state_at.py traces/ppu_real2.txt 7500 \\
        traces/regs7500.txt
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

# Direccion de cada registro por nombre, tal como los llama la sonda.
ADDR = {
    "DISPCNT": 0x04000000, "DISPSTAT": 0x04000004,
    "BG0CNT": 0x04000008, "BG1CNT": 0x0400000A,
    "BG2CNT": 0x0400000C, "BG3CNT": 0x0400000E,
    "BG0HOFS": 0x04000010, "BG0VOFS": 0x04000012,
    "BG1HOFS": 0x04000014, "BG1VOFS": 0x04000016,
    "BG2HOFS": 0x04000018, "BG2VOFS": 0x0400001A,
    "BG3HOFS": 0x0400001C, "BG3VOFS": 0x0400001E,
    "BG2PA": 0x04000020, "BG2PB": 0x04000022,
    "BG2PC": 0x04000024, "BG2PD": 0x04000026,
    "BG2X": 0x04000028, "BG2Y": 0x0400002C,
    "BG3PA": 0x04000030, "BG3PB": 0x04000032,
    "BG3PC": 0x04000034, "BG3PD": 0x04000036,
    "BG3X": 0x04000038, "BG3Y": 0x0400003C,
    "WIN0H": 0x04000040, "WIN1H": 0x04000042,
    "WIN0V": 0x04000044, "WIN1V": 0x04000046,
    "WININ": 0x04000048, "WINOUT": 0x0400004A,
    "MOSAIC": 0x0400004C,
    "BLDCNT": 0x04000050, "BLDALPHA": 0x04000052, "BLDY": 0x04000054,
}

FRAME_RE = re.compile(r"^frame=(\d+)\s+(SNAP|WR)\s+(.*)$")
PAIR_RE = re.compile(r"([A-Z0-9]+)=([0-9a-fA-F]+)")


def state_at(log_path: Path, target_frame: int) -> dict[str, int]:
    """Ultimo valor conocido de cada registro en un frame <= target."""
    state: dict[str, int] = {}
    for line in log_path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = FRAME_RE.match(line)
        if not m:
            continue
        frame = int(m.group(1))
        if frame > target_frame:
            break
        for name, value in PAIR_RE.findall(m.group(3)):
            if name in ADDR:
                # En una linea WR el formato es "REG=valor xN @Llo..hi";
                # PAIR_RE ya se queda solo con el par REG=valor.
                state[name] = int(value, 16) & 0xFFFF
    return state


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log", type=Path, help="salida de ppu_feature_probe.lua")
    parser.add_argument("frame", type=int)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()

    state = state_at(args.log, args.frame)
    if not state:
        print(f"no se encontro ningun registro para el frame {args.frame} en "
              f"{args.log}", file=sys.stderr)
        return 1

    lines = [f"# estado de PPU del HARDWARE REAL en el frame {args.frame}",
             f"# reconstruido de {args.log.name} (ver ppu_state_at.py)"]
    for name in sorted(state, key=lambda n: ADDR[n]):
        lines.append(f"0x{ADDR[name]:08X}=0x{state[name]:04X}  # {name}")
    args.out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{args.out}: {len(state)} registros del frame {args.frame}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
