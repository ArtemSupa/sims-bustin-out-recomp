#ifndef RECOMP_SCHEDULER_H
#define RECOMP_SCHEDULER_H

#include "cpu.h"

/* Primera pieza de la Fase 5 (primer frame y jugabilidad). Decision de
 * arquitectura (ver docs/DECISIONS.md 2026-10-20): el codigo lifteado
 * ejecuta como llamadas a C normales, sin costo de ciclos de CPU
 * modelado instruccion por instruccion (el lifter nunca emite esa
 * informacion, ver tools/lifter/). El hardware real (PPU/timers/DMA)
 * solo puede avanzar en los puntos donde el juego real le cede el
 * control a la BIOS para esperar algo -- y el UNICO de esos puntos con
 * un llamador real confirmado en esta ROM es `VBlankIntrWait` (swi
 * 0x05, ver src/runtime/bios.c). Por eso ESTE es el punto de
 * sincronizacion real entre "logica de juego instantanea" y "tiempo de
 * hardware real": cada llamada avanza el hardware linea por linea
 * hasta el proximo VBlank real, atendiendo cualquier IRQ real que quede
 * pendiente en el camino (no solo VBlank) via el controlador real de
 * IRQ ya implementado en la Fase 4.
 */
void scheduler_wait_vblank(CpuState *cpu);

#endif /* RECOMP_SCHEDULER_H */
