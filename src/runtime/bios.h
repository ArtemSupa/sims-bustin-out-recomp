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

/* swi 0x05 (VBlankIntrWait) necesita avanzar hardware real (PPU/timers/
 * IRQ) por ciclos reales -- algo que src/runtime/bios.c NO puede hacer
 * directo sin forzar esa dependencia (y la de generated/func_03001ba0.c
 * que arrastra irq_service()) sobre los ~90 tests de funciones lifteadas
 * que linkean bios.c hoy sin necesitarla (usan tests/runtime/
 * mem_test_double.c, no el bus real). Por eso el hook: quien SI quiere
 * el comportamiento real (src/runtime/scheduler.c, o cualquier test que
 * lo registre explicito) lo registra una vez; si nadie lo hizo y el
 * codigo lifteado llama swi 0x05 de verdad, bios_swi() aborta con un
 * mensaje claro en vez de fallar en link o comportarse como no-op
 * silencioso (mismo criterio que el resto de bios.c: nunca adivinar).
 */
typedef void (*BiosVBlankWaitHook)(CpuState *cpu);
void bios_set_vblank_wait_hook(BiosVBlankWaitHook hook);

#endif /* RECOMP_BIOS_H */
