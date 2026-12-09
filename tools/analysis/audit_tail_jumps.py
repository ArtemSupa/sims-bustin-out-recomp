#!/usr/bin/env python3
"""Busca en el C generado los SALTOS DE COLA traducidos como LLAMADAS: un
`dispatch_call()` a una direccion constante que no es un punto de entrada
registrado, o sea interior a otra funcion.

POR QUE EXISTE
--------------
Un `b <otra_funcion+N>` (salto, no `bl`) es una cola compartida: dos
entradas con prologos distintos que terminan en un mismo cuerpo. El lifter
lo emite como `dispatch_call(<direccion>)` seguido de `return`, que para una
LLAMADA estaria bien, pero para un SALTO rompe de dos formas:

  1. La direccion es interior a otra funcion, asi que no esta en la tabla de
     despacho y cae al interprete.
  2. El interprete corta cuando el PC vuelve al `lr` QUE TENIA AL ENTRAR.
     Pero el cuerpo compartido termina restaurando el `lr` real del
     prologo de la entrada que salto -- y estas rutinas usan `lr` como
     scratch justo antes del salto. Resultado: el `bx lr` del epilogo no se
     reconoce como retorno y el interprete SIGUE ejecutando el codigo del
     llamador, y del llamador del llamador, hasta chocar con alguna guarda.

Paso de verdad (2026-12-08): el usuario reporto un crash "al entrar al bar"
despues de ~15 minutos de juego. Era `func_030008a4` saltando a 0x030007DC,
a 28 bytes dentro de `FUN_030007c0` -- las dos variantes del mezclador de
Krawall. El interprete se iba por la rama equivocada y terminaba chocando
con la guarda de reentrada de VBlank. Ver docs/DECISIONS.md.

El arreglo de cada caso es una entrada en `RANGE_OVERRIDES` de
tools/lifter/lift_all.py que abarque el cuerpo compartido ADEMAS de la
entrada alternativa: asi el salto queda dentro de la funcion generada y se
emite como un `goto`, sin dispatch, sin interprete y sin `lr` de por medio.

Uso:
    python tools/analysis/audit_tail_jumps.py
"""

from __future__ import annotations

import csv
import glob
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GENERATED = ROOT / "generated"
FUNCTIONS_CSV = ROOT / "symbols" / "functions.csv"

DISPATCH_RE = re.compile(r"dispatch_call(?:_mode)?\(cpu, UINT32_C\(0x([0-9a-f]{8})\)")
TABLE_RE = re.compile(r"\{UINT32_C\(0x([0-9a-f]{8})\), func_")


def main() -> int:
    table_path = GENERATED / "dispatch_table.c"
    if not table_path.exists():
        print("Falta generated/dispatch_table.c -- correr "
              "tools/lifter/gen_dispatch_table.py.", file=sys.stderr)
        return 1
    registered = {int(m.group(1), 16)
                  for m in TABLE_RE.finditer(table_path.read_text(encoding="utf-8"))}

    funcs = []
    with open(FUNCTIONS_CSV, newline="") as f:
        for row in csv.DictReader(f):
            funcs.append((int(row["address"], 16), int(row["size_bytes"]), row["name"]))
    funcs.sort()

    def owner(addr: int):
        for fa, fs, name in funcs:
            if fa <= addr < fa + fs:
                return fa, name
        return None, None

    con_dueno = []
    sin_dueno = []
    for path in sorted(glob.glob(str(GENERATED / "func_*.c"))):
        src = Path(path).read_text(encoding="utf-8")
        quien = int(os.path.basename(path)[5:13], 16)
        for m in DISPATCH_RE.finditer(src):
            target = int(m.group(1), 16)
            if target in registered:
                continue
            fa, name = owner(target)
            if fa is None:
                sin_dueno.append((quien, target))
            else:
                con_dueno.append((quien, target, fa, name))

    total = len(con_dueno) + len(sin_dueno)
    if total == 0:
        print("Ningun salto de cola traducido como llamada. Todo despacho a "
              "direccion constante apunta a un punto de entrada registrado.")
        return 0

    print(f"{total} despacho(s) a una direccion constante que NO es un punto "
          f"de entrada registrado.")
    print()

    if con_dueno:
        print("CON dueno conocido -- arreglables ya con un RANGE_OVERRIDES que")
        print("abarque el cuerpo compartido ademas de la entrada alternativa:")
        for quien, target, fa, name in con_dueno:
            print(f"    func_{quien:08x} -> 0x{target:08X}  "
                  f"({target - fa} bytes dentro de {name}, 0x{fa:08X})")
            print(f"        sugerido:  0x{quien:08x}: (0x{fa:08x}, <fin de func_{quien:08x}>),")
        print()

    if sin_dueno:
        print("SIN dueno conocido -- el destino no cae en ninguna funcion de")
        print("symbols/functions.csv, asi que primero hay que delimitar la")
        print("funcion que lo contiene (discover_and_lift.py) y recien")
        print("despues poner el rango:")
        for quien, target in sin_dueno:
            print(f"    func_{quien:08x} -> 0x{target:08X}")
        print()

    print("Mientras no se arreglen, cada uno es un crash latente: el camino")
    print("solo se dispara si el juego llega a esa variante de la rutina.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
