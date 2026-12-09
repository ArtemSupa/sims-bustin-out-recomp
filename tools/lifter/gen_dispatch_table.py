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
#include "mod.h"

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


# ------------------------------------------------------------------
# CODIGO AUTOMODIFICANTE: direcciones que se interpretan A PROPOSITO
# ------------------------------------------------------------------
# Una recompilacion estatica congela el codigo tal como estaba cuando se
# analizo. Eso falla, por definicion, cuando el juego REESCRIBE sus
# propias instrucciones en runtime: la funcion C generada conserva para
# siempre una sola de las dos versiones del codigo.
#
# El interprete de respaldo (src/runtime/interp.c) no tiene ese problema:
# lee cada instruccion de la memoria VIVA a traves del bus, igual que el
# hardware. Asi que para estas direcciones se omite la entrada de la
# tabla de despacho a proposito, y dispatch_call cae al interprete. No es
# una limitacion que se tolera, es el mecanismo correcto -- y es justo
# para esto que CLAUDE.md pedia un interprete de respaldo desde la Fase 3.
#
# El costo es despreciable: son rutinas chicas y de baja frecuencia. Lo
# que se gana es fidelidad exacta sin un solo caso especial por
# direccion dentro del runtime.
SELF_MODIFYING: dict[int, str] = {
    # Handler del IRQ de Timer1 del motor de sonido (Krawall). Su cuerpo
    # real en la ROM NO termina en el `bx lr` de 0x0300004c: ahi hay un
    # `ldr r0,[pc,#0x34]` (ROM 0x08fda4c4 = e59f0034) y la ejecucion SIGUE
    # hasta 0x03000078, programando TM1 con su periodo definitivo
    # (CNT_L = 0xFBB0 = 1104 muestras, el largo exacto del buffer de
    # mezcla) y, al final, ESCRIBIENDO UN `bx lr` ENCIMA DE 0x0300004c
    # para desactivarse: es un one-shot que se apaga solo.
    #
    # Nuestro proyecto de Ghidra se sembro desde un volcado de IWRAM
    # tomado DESPUES de ese auto-parche, asi que la funcion lifteada
    # tenia el `return` en 0x0300004c y el 0xFBB0 nunca se escribia. El
    # periodo quedaba en el valor provisorio de kraInit (0xFBCD = 1075
    # muestras), 29 menos que el buffer real: medido, entre rebobinados
    # se consumian 1074-1076 muestras en vez de 1104, o sea que la COLA
    # de cada buffer no se llegaba a leer nunca. Un salto en la onda 15
    # veces por segundo -- el usuario lo describio como "retrasos o
    # saltos, como artefactos, no suena limpio" (2026-12-08).
    0x03000004: "handler de Timer1 de Krawall: se auto-parchea el `bx lr` de 0x0300004c",
}


SMC_TEMPLATE = """

/* Direcciones OMITIDAS de la tabla a proposito porque el juego reescribe
 * sus propias instrucciones ahi: corren interpretadas, que es la unica
 * forma de que una recompilacion estatica les sea fiel (el interprete lee
 * cada instruccion de la memoria viva, igual que el hardware). Se expone
 * la lista para que tests/runtime/test_dispatch_table.c pueda verificar el
 * invariante de verdad -- toda direccion de symbols/functions.csv esta en
 * la tabla O declarada aca -- en vez de limitarse a no mirar. */
static const uint32_t DISPATCH_SELF_MODIFYING[] = {{
{entries}}};

int dispatch_is_self_modifying(uint32_t addr) {{
    uint32_t masked = addr & ~UINT32_C(1);
    for (int i = 0; i < (int)(sizeof(DISPATCH_SELF_MODIFYING) / sizeof(DISPATCH_SELF_MODIFYING[0])); i++) {{
        if (DISPATCH_SELF_MODIFYING[i] == masked) {{
            return 1;
        }}
    }}
    return 0;
}}
"""


RANGES_TEMPLATE = """

/* Limites de las funciones de la ROM que el lifter tradujo a C, como
 * OFFSETS dentro del archivo de ROM.
 *
 * Para que sirve: el motor de mods (src/runtime/mod.c) parcha los datos
 * de la ROM en memoria, y eso funciona para datos pero NO para codigo --
 * el codigo ya se compilo dentro del ejecutable y en runtime nadie vuelve
 * a leer esos bytes. Un parche sobre codigo se aplica sin dar ningun
 * error y no hace absolutamente nada, que es el peor modo de fallar
 * posible. Con estos limites, mod_apply_all() lo AVISA al arrancar.
 *
 * Son los limites de symbols/functions.csv, los MISMOS con los que se
 * tradujo cada funcion: no es una heuristica de "esto parece codigo".
 *
 * Solo las funciones que viven en la ROM (0x08000000+). Las que corren en
 * IWRAM se copian desde la ROM al arrancar, asi que sus bytes de origen
 * tambien estan en el archivo, pero esa correspondencia no esta en el CSV
 * y adivinarla seria exactamente la clase de suposicion que en este
 * proyecto ya costo varios bugs. Quedan sin cubrir, y por eso el aviso es
 * un aviso y no un rechazo. */
static const ModCodeRange DISPATCH_ROM_CODE_RANGES[] = {{
{entries}}};

const ModCodeRange *mod_lifted_code_ranges(int *count) {{
    if (count) {{
        *count = (int)(sizeof(DISPATCH_ROM_CODE_RANGES) /
                       sizeof(DISPATCH_ROM_CODE_RANGES[0]));
    }}
    return DISPATCH_ROM_CODE_RANGES;
}}
"""


ROM_BASE = 0x08000000


def load_known_functions() -> list[int]:
    with open(FUNCTIONS_CSV, newline="") as f:
        return sorted(int(row["address"], 16) for row in csv.DictReader(f))


def load_rom_code_ranges() -> list[tuple[int, int]]:
    """Rangos (offset_inicio, offset_fin) de las funciones de la ROM.

    Se funden los solapados: symbols/functions.csv tiene solapes conocidos
    (puntos de entrada secundarios que comparten cuerpo), y un rango
    duplicado solo hace mas lenta la consulta.
    """
    spans: list[tuple[int, int]] = []
    with open(FUNCTIONS_CSV, newline="") as f:
        for row in csv.DictReader(f):
            addr = int(row["address"], 16)
            if addr < ROM_BASE:
                continue  # vive en IWRAM, ver el comentario del template
            size = int(row["size_bytes"])
            if size <= 0:
                continue
            start = addr - ROM_BASE
            spans.append((start, start + size))
    spans.sort()
    merged: list[tuple[int, int]] = []
    for start, end in spans:
        if merged and start <= merged[-1][1]:
            merged[-1] = (merged[-1][0], max(merged[-1][1], end))
        else:
            merged.append((start, end))
    return merged


def main() -> int:
    addresses = load_known_functions()
    ranges = load_rom_code_ranges()

    declarations = []
    entries = []
    missing = 0
    smc = 0
    for addr in addresses:
        if addr in SELF_MODIFYING:
            smc += 1
            continue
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
        smc_rows = [f"    UINT32_C(0x{a:08x})," for a in sorted(SELF_MODIFYING)]
        f.write(SMC_TEMPLATE.format(entries="\n".join(smc_rows) + "\n",
                                    count=len(SELF_MODIFYING)))
        range_rows = [
            f"    {{UINT32_C(0x{start:08x}), UINT32_C(0x{end:08x})}},"
            for start, end in ranges
        ]
        f.write(RANGES_TEMPLATE.format(entries="\n".join(range_rows) + "\n"))

    cubierto = sum(end - start for start, end in ranges)
    print(f"{OUT_PATH}: {len(ranges)} rango(s) de codigo de ROM "
          f"({cubierto} bytes) para el aviso del motor de mods.")
    print(f"{OUT_PATH}: {len(entries)}/{len(addresses)} funciones registradas "
          f"({missing} todavia sin liftear -- correr lift_all.py para completarlas).")
    for addr, motivo in sorted(SELF_MODIFYING.items()):
        print(f"  0x{addr:08x} se OMITE a proposito y corre interpretada: {motivo}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
