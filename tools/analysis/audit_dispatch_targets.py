#!/usr/bin/env python3
"""Revisa los `dispatch_call()` a direccion CONSTANTE del C generado y los
separa en dos cosas que NO son lo mismo:

  (A) LLAMADAS (`bl`) a funciones que todavia no estan lifteadas.
      Correctas. Corren interpretadas y punto. Liftearlas es una mejora de
      cobertura y de velocidad, no un arreglo de bug.

  (B) SALTOS (`b`) a una direccion INTERIOR de otra funcion.
      Esto si es un bug latente. Es una "cola compartida": dos entradas con
      prologos distintos que terminan en un mismo cuerpo. El lifter lo
      emite como llamada, la direccion no esta en la tabla y cae al
      interprete -- y el interprete corta cuando el PC vuelve al `lr` que
      tenia AL ENTRAR, que no es el que restaura el epilogo compartido.
      Resultado: sigue ejecutando el codigo del llamador hasta chocar con
      alguna guarda. Paso de verdad (2026-12-08, el crash "al entrar al
      bar"); ver docs/DECISIONS.md.

POR QUE IMPORTA LA DISTINCION
-----------------------------
La primera version de esta herramienta no la hacia y reportaba las seis
que habia como "crashes latentes". Cuatro eran `bl` a funciones reales --
perfectamente correctas -- y dos eran el bug de verdad. Una herramienta que
grita lobo hace perder mas tiempo del que ahorra.

COMO SE DISTINGUEN
------------------
Un `bl` deja el registro de enlace apuntando a la instruccion siguiente, y
el lifter lo emite como una asignacion a `cpu->lr` con una constante JUSTO
antes del despacho. Un `b` no toca `lr`. Eso se lee del C generado sin
ambiguedad.

Como segunda comprobacion, para los saltos se mira si el destino cae dentro
del cuerpo de alguna funcion conocida: si cae, es cola compartida seguro.

ARREGLOS
--------
  (A) `python tools/lifter/discover_and_lift.py 0x<direccion>`
  (B) una entrada en `RANGE_OVERRIDES` de tools/lifter/lift_all.py que
      abarque el cuerpo compartido ADEMAS de la entrada alternativa, para
      que el salto quede dentro de la funcion generada y salga como `goto`.

Uso:
    python tools/analysis/audit_dispatch_targets.py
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
# `cpu->lr = (uint32_t)(UINT32_C(0x...));` con o sin el `| UINT32_C(0x1)`
# del bit de Thumb. Es lo que emite el lifter para un `bl`.
LR_SET_RE = re.compile(r"cpu->lr\s*=\s*\(uint32_t\)\(UINT32_C\(0x[0-9a-f]+\)")

# Cuantas lineas antes del despacho se mira para encontrar el `lr`. El
# lifter mete entre medio el calculo de ciclos, asi que no es la linea
# inmediatamente anterior.
LOOKBACK = 8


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

    llamadas = []   # (quien, destino) -- bl a funcion sin liftear
    saltos = []     # (quien, destino, duenio, nombre) -- b, el caso peligroso
    for path in sorted(glob.glob(str(GENERATED / "func_*.c"))):
        lines = Path(path).read_text(encoding="utf-8").splitlines()
        quien = int(os.path.basename(path)[5:13], 16)
        for i, line in enumerate(lines):
            m = DISPATCH_RE.search(line)
            if not m:
                continue
            target = int(m.group(1), 16)
            if target in registered:
                continue
            contexto = "\n".join(lines[max(0, i - LOOKBACK):i])
            es_llamada = LR_SET_RE.search(contexto) is not None
            if es_llamada:
                llamadas.append((quien, target))
            else:
                fa, name = owner(target)
                saltos.append((quien, target, fa, name))

    if saltos:
        print(f"{len(saltos)} SALTO(S) traducidos como llamada -- ESTO ES UN BUG")
        print("LATENTE. Un `b` a una direccion interior de otra funcion hace que")
        print("el interprete no reconozca el retorno y siga ejecutando el codigo")
        print("del llamador. Arreglo: RANGE_OVERRIDES en tools/lifter/lift_all.py")
        print("que abarque el cuerpo compartido ademas de la entrada alternativa.")
        print()
        for quien, target, fa, name in saltos:
            if fa is None:
                print(f"    func_{quien:08x} -> 0x{target:08X}  "
                      f"(el destino no cae en ninguna funcion conocida)")
            else:
                print(f"    func_{quien:08x} -> 0x{target:08X}  "
                      f"({target - fa} bytes dentro de {name}, 0x{fa:08X})")
                print(f"        sugerido:  0x{quien:08x}: (0x{fa:08x}, <fin de func_{quien:08x}>),")
        print()
    else:
        print("SALTOS traducidos como llamada: NINGUNO.")
        print("No queda ninguna cola compartida mal traducida.")
        print()

    if llamadas:
        print(f"{len(llamadas)} llamada(s) (`bl`) a funciones todavia no")
        print("lifteadas. NO son un bug: corren interpretadas y el interprete")
        print("las ejecuta bien (pone `lr`, la funcion retorna, todo cierra).")
        print("Liftearlas es cobertura y velocidad, no correctitud:")
        print()
        destinos = sorted({t for _, t in llamadas})
        for t in destinos:
            quienes = sorted({q for q, tt in llamadas if tt == t})
            desde = ", ".join(f"func_{q:08x}" for q in quienes[:3])
            if len(quienes) > 3:
                desde += f" y {len(quienes) - 3} mas"
            print(f"    0x{t:08X}   llamada desde {desde}")
        print()
        print("    python tools/lifter/discover_and_lift.py 0x%08x" % destinos[0])
    else:
        print("Llamadas a funciones sin liftear: NINGUNA.")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
