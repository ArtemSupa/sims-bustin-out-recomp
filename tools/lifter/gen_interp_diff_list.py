#!/usr/bin/env python3
"""Genera generated/interp_diff_funcs.h: la lista de funciones reales de
la ROM sobre las que tests/runtime/test_interp_diff.c compara el
INTERPRETE de respaldo (src/runtime/interp.c) contra el codigo LIFTEADO
de la misma funcion.

Por que un generador y no una lista a mano: una lista curada a dedo se
vuelve una lista de "las que pasan", que es justo lo que CLAUDE.md
prohibe. Aca el criterio es mecanico y esta todo escrito:

  * Solo se consideran funciones que viven en ROM (0x08000000+). Las que
    viven en IWRAM (el driver de audio, el handler de IRQ, etc.) NO se
    pueden comparar asi: esos bytes solo existen despues de que el juego
    los COPIE desde ROM al arrancar, y en un `bus_init()` limpio IWRAM
    esta en cero. El camino lifteado funciona igual (tiene la semantica
    compilada adentro, no hace fetch), pero el interprete leeria ceros
    como si fueran codigo -- la comparacion no diria nada sobre el
    interprete. Esas funciones quedan cubiertas por los casos
    instruccion-por-instruccion de tests/runtime/test_interp.c.

  * Se descartan las funciones cuyo C generado no termina en un `return`
    real. Son funciones cuyo cuerpo, segun los limites que tiene Ghidra,
    se corta sin una instruccion de retorno (cae en la funcion de al
    lado). El camino lifteado se detiene ahi porque la funcion C termina;
    el interprete sigue el flujo REAL y sigue ejecutando. No son
    comparables, y ademas el contador que el script imprime sirve de
    termometro de cuantos limites de funcion habria que revisar.

  * Se descartan las funciones cuyo C generado contiene `dispatch_call_mode`
    (hacen un salto o llamada INDIRECTA). Con un estado inicial sintetico
    el registro destino es basura, asi que el camino lifteado saltaria a
    una direccion al azar -- eso no compara nada, solo revienta.

  * Se descartan las que contienen `bios_swi` (llaman a la BIOS). Varias
    SWI de esta ROM dependen de hooks que el arnes no registra
    (VBlankIntrWait), y otras arrancan DMA real: efectos que viven afuera
    de las regiones de memoria que el test puede snapshotear, asi que las
    dos corridas no serian comparables.

  * Del resto se toman las N mas CHICAS (por tamanio del C generado).
    Mismo criterio que ya usa el proyecto para avanzar ("partir por las
    mas simples", CLAUDE.md) y acota el costo del test: cada funcion se
    corre TRES veces (dos lifteadas para comprobar que el resultado es
    reproducible, una interpretada para comparar).

El modo ARM/Thumb de cada una sale de symbols/functions.csv, igual que en
el resto del lifter.

generated/ nunca se commitea (CLAUDE.md principio 5): este archivo vive
ahi por el mismo criterio que dispatch_table.c -- es codigo DERIVADO de
la ROM y de symbols/.

Uso:
    python tools/lifter/gen_interp_diff_list.py [--count 60]
"""

from __future__ import annotations

import argparse
import csv
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FUNCTIONS_CSV = ROOT / "symbols" / "functions.csv"
GENERATED_DIR = ROOT / "generated"
OUT_PATH = GENERATED_DIR / "interp_diff_funcs.h"

EXCLUDE_MARKERS = ("dispatch_call_mode", "dispatch_call(", "bios_swi")
ROM_BASE = 0x08000000
ROM_END = 0x0A000000  # exclusivo


def load_modes() -> dict[int, bool]:
    with open(FUNCTIONS_CSV, newline="") as f:
        return {int(row["address"], 16): row["mode"].strip().upper() == "THUMB"
                for row in csv.DictReader(f)}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--count", type=int, default=60,
                        help="cuantas funciones incluir (las mas chicas primero)")
    args = parser.parse_args()

    modes = load_modes()
    candidates: list[tuple[int, int]] = []  # (tamanio, direccion)
    excluded_indirect = 0
    excluded_not_rom = 0
    excluded_no_return = 0
    for path in sorted(GENERATED_DIR.glob("func_*.c")):
        addr = int(path.stem[len("func_"):], 16)
        if addr not in modes:
            continue
        if not (ROM_BASE <= addr < ROM_END):
            excluded_not_rom += 1
            continue
        text = path.read_text(encoding="utf-8")
        if any(marker in text for marker in EXCLUDE_MARKERS):
            excluded_indirect += 1
            continue
        if "    return;" not in text[-400:]:
            excluded_no_return += 1
            continue
        candidates.append((len(text), addr))

    if not candidates:
        print("No hay ninguna funcion candidata -- correr tools/lifter/lift_all.py "
              "primero.", file=sys.stderr)
        return 1

    candidates.sort()
    chosen = [addr for _, addr in candidates[:args.count]]

    lines = [
        "/* AUTOGENERADO por tools/lifter/gen_interp_diff_list.py -- NO EDITAR",
        " * A MANO. Volver a generar con:",
        " *   python tools/lifter/gen_interp_diff_list.py",
        " *",
        " * Funciones reales de la ROM sobre las que tests/runtime/",
        " * test_interp_diff.c compara el interprete de respaldo contra el C",
        " * lifteado de la MISMA funcion. El criterio de seleccion (mecanico,",
        " * no curado a mano) esta documentado en el script.",
        " */",
        "#ifndef RECOMP_INTERP_DIFF_FUNCS_H",
        "#define RECOMP_INTERP_DIFF_FUNCS_H",
        "",
        "#include <stdint.h>",
        "",
        "typedef struct {",
        "    uint32_t addr;",
        "    int      thumb;",
        "} InterpDiffFunc;",
        "",
        "static const InterpDiffFunc INTERP_DIFF_FUNCS[] = {",
    ]
    for addr in chosen:
        lines.append(f"    {{UINT32_C(0x{addr:08x}), {1 if modes[addr] else 0}}},")
    lines += [
        "};",
        "",
        "#define INTERP_DIFF_FUNC_COUNT "
        "((int)(sizeof(INTERP_DIFF_FUNCS) / sizeof(INTERP_DIFF_FUNCS[0])))",
        "",
        "#endif /* RECOMP_INTERP_DIFF_FUNCS_H */",
        "",
    ]

    GENERATED_DIR.mkdir(parents=True, exist_ok=True)
    OUT_PATH.write_text("\n".join(lines), encoding="utf-8")
    print(f"{OUT_PATH}: {len(chosen)} funcion(es) elegidas de "
          f"{len(candidates)} candidatas.")
    print(f"  descartadas: {excluded_not_rom} por vivir en IWRAM (sus bytes "
          f"solo existen despues de que el juego los copie), "
          f"{excluded_indirect} por hacer saltos indirectos o llamar a la "
          f"BIOS, {excluded_no_return} por no terminar en un `return` real.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
