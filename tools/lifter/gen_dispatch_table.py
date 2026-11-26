#!/usr/bin/env python3
"""Genera generated/dispatch_table.c: una implementacion REAL de
dispatch_call() (ver src/runtime/dispatch.h) que conoce TODAS las
funciones de symbols/functions.csv que ya tienen un generated/func_
<direccion>.c real -- a diferencia de src/runtime/dispatch.c, que sigue
existiendo sin tocar (tabla chica mantenida a mano, la usan los ~90
tests de funciones individuales que solo necesitan linkear un puñado de
funciones, no las ~390 completas).

generated/ nunca se commitea (CLAUDE.md principio 5: contiene codigo
derivado de la ROM) -- por eso este archivo de salida tambien vive ahi
(aunque el no incluye datos de la ROM en si, es codigo DERIVADO de
symbols/functions.csv + que funciones existen localmente, asi que
corresponde al mismo lugar, mismo criterio que lift.py/lift_all.py).
Hay que volver a correr este script cada vez que se liftean nuevas
funciones (lift.py/lift_all.py), igual que cualquier otro paso de
tools/lifter/.

Uso:
    python tools/lifter/gen_dispatch_table.py
"""

from __future__ import annotations

import csv
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FUNCTIONS_CSV = ROOT / "symbols" / "functions.csv"
GENERATED_DIR = ROOT / "generated"
OUT_PATH = GENERATED_DIR / "dispatch_table.c"

HEADER = """/* AUTOGENERADO por tools/lifter/gen_dispatch_table.py -- NO EDITAR A
 * MANO. Volver a generar con:
 *   python tools/lifter/gen_dispatch_table.py
 *
 * Mapea cada direccion conocida de symbols/functions.csv que YA tiene
 * un generated/func_<direccion>.c real a su funcion -- para que
 * dispatch_call() pueda resolver un salto/llamada indirecta a
 * CUALQUIERA de las funciones lifteadas, no solo a las pocas
 * registradas a mano en src/runtime/dispatch.c (ese archivo sigue
 * existiendo para los tests de funciones individuales, que solo
 * necesitan linkear un punado de funciones -- linkear ESTE archivo en
 * cambio requiere TODOS los .c de generated/ que aparecen abajo).
 */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>

#include "cpu.h"
#include "dispatch.h"
#include "dispatch_hook.h"
#include "interp.h"

"""

FOOTER_TEMPLATE = """
typedef struct {{
    uint32_t address;
    void (*func)(CpuState *cpu);
}} DispatchEntry;

static const DispatchEntry DISPATCH_TABLE[] = {{
{entries}}};

static const int DISPATCH_TABLE_LEN = (int)(sizeof(DISPATCH_TABLE) / sizeof(DISPATCH_TABLE[0]));

void dispatch_call_mode(CpuState *cpu, uint32_t target, int thumb) {{
    uint32_t addr = target & ~UINT32_C(1);
    dispatch_run_presync_hook(cpu, addr);
    for (int i = 0; i < DISPATCH_TABLE_LEN; i++) {{
        if (DISPATCH_TABLE[i].address == addr) {{
            DISPATCH_TABLE[i].func(cpu);
            return;
        }}
    }}
    /* No esta lifteada: se registra (CLAUDE.md: "se registra en un log")
     * y se interpreta (CLAUDE.md: "y se cae a un interprete de
     * respaldo"). Ver src/runtime/interp.h. */
    if (thumb < 0) {{
        fprintf(stderr,
            "dispatch_call: direccion no resuelta: 0x%08X, y quien llamo no "
            "dijo el modo\\n"
            "  (ARM o Thumb). Sin eso el interprete de respaldo tendria que "
            "adivinar como\\n"
            "  decodificar los bytes -- se aborta en vez de arriesgar eso. "
            "Usar\\n"
            "  dispatch_call_mode() con el modo real, como hace el codigo "
            "generado.\\n",
            target);
        abort();
    }}
    interp_log_unresolved(addr, thumb);
    interp_run_function(cpu, addr, thumb);
}}

void dispatch_call(CpuState *cpu, uint32_t target) {{
    dispatch_call_mode(cpu, target, -1);
}}

int dispatch_is_registered(uint32_t addr) {{
    uint32_t masked = addr & ~UINT32_C(1);
    for (int i = 0; i < DISPATCH_TABLE_LEN; i++) {{
        if (DISPATCH_TABLE[i].address == masked) {{
            return 1;
        }}
    }}
    return 0;
}}
"""


def load_known_functions() -> list[int]:
    with open(FUNCTIONS_CSV, newline="") as f:
        return sorted(int(row["address"], 16) for row in csv.DictReader(f))


def main() -> int:
    addresses = load_known_functions()

    declarations = []
    entries = []
    missing = 0
    for addr in addresses:
        func_name = f"func_{addr:08x}"
        gen_file = GENERATED_DIR / f"{func_name}.c"
        if not gen_file.exists():
            missing += 1
            continue
        declarations.append(f"void {func_name}(CpuState *cpu);")
        entries.append(f"    {{UINT32_C(0x{addr:08x}), {func_name}}},\n")

    if not entries:
        print("No hay ningun generated/func_<direccion>.c todavia -- correr "
              "tools/lifter/lift_all.py primero.", file=sys.stderr)
        return 1

    GENERATED_DIR.mkdir(parents=True, exist_ok=True)
    with open(OUT_PATH, "w", encoding="utf-8") as f:
        f.write(HEADER)
        f.write("\n".join(declarations))
        f.write("\n")
        f.write(FOOTER_TEMPLATE.format(entries="".join(entries)))

    print(f"{OUT_PATH}: {len(entries)}/{len(addresses)} funciones registradas "
          f"({missing} todavia sin liftear -- correr lift_all.py para completarlas).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
