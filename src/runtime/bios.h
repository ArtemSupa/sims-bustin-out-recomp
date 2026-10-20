#ifndef RECOMP_BIOS_H
#define RECOMP_BIOS_H

#include "cpu.h"

/* HLE (alto nivel) de las SWI de la BIOS del GBA (quinto subsistema de
 * la Fase 4). Llamada por el codigo generado por el lifter cada vez que
 * traduce una instruccion `swi` real (userop "software_interrupt",
 * confirmado con tools/lifter/ghidra_scripts/ListUserops.java -- ver
 * docs/DECISIONS.md 2026-10-19 para el detalle completo, incluido por
 * que solo se vio UNA SWI real en toda la ROM hasta ahora, swi 0x06
 * Div, dentro del mixer Sappy/M4A todavia sin liftear).
 */
void bios_swi(CpuState *cpu, uint32_t number);

#endif /* RECOMP_BIOS_H */
