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

/* Segundo punto de sincronizacion (ver docs/DECISIONS.md 2026-10-21):
 * ademas de swi 0x05, esta ROM tiene rutinas reales (ej. FUN_0801f970)
 * que esperan una interrupcion real sin pasar por la BIOS -- limpian un
 * bit de la palabra de flags de software en IWRAM 0x03001da0 y hacen
 * polling de ese mismo bit, bit que el handler real de la interrupcion
 * correspondiente (confirmado para VBlank: FUN_0801f680) de verdad
 * escribe. dispatch_call() llama a esto ANTES de ejecutar el cuerpo
 * lifteado real de una de estas direcciones conocidas -- asi el bit que
 * termina leyendo esa rutina es el que de verdad puso el IRQ real (via
 * scheduler_wait_vblank), nunca un valor inventado por direccion. */
int scheduler_is_wait_primitive(uint32_t addr);
void scheduler_presync_if_wait_primitive(CpuState *cpu, uint32_t target);

#endif /* RECOMP_SCHEDULER_H */
