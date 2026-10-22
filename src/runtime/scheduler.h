#ifndef RECOMP_SCHEDULER_H
#define RECOMP_SCHEDULER_H

#include "cpu.h"

/* Primera pieza de la Fase 5 (primer frame y jugabilidad). El codigo
 * lifteado SI tiene ahora un costo de ciclos de CPU modelado
 * instruccion por instruccion (ver docs/DECISIONS.md 2026-10-21,
 * "modelar ciclos de CPU", y src/runtime/cycle_hook.h) -- pero esta
 * funcion sigue siendo el punto de sincronizacion EXPLICITO que el
 * propio juego usa para esperar un VBlank real: `VBlankIntrWait` (swi
 * 0x05, ver src/runtime/bios.c) es el UNICO llamador real confirmado en
 * esta ROM. Cada llamada avanza el hardware linea por linea hasta el
 * proximo VBlank real, atendiendo cualquier IRQ real que quede
 * pendiente en el camino (no solo VBlank) via el controlador real de
 * IRQ ya implementado en la Fase 4, y al final sincroniza el contador
 * de ciclos de CPU con el de hardware ya simulado (ver scheduler.c)
 * para no acumular un "credito" de ciclos sin respaldo real.
 */
void scheduler_wait_vblank(CpuState *cpu);

/* Tercer punto de sincronizacion (ver docs/DECISIONS.md 2026-10-21):
 * a diferencia de scheduler_wait_vblank() (que el juego llama
 * explicitamente), esta la llama cycle_hook.h desde CUALQUIER label de
 * CUALQUIER funcion lifteada cuando el costo de ciclos acumulado
 * (g_cpu_cycles) se adelanta al hardware ya simulado -- aproximacion
 * deliberada a que un IRQ real puede llegar en cualquier instruccion,
 * no solo en las direcciones de polling manual ya conocidas. */
void scheduler_tick(CpuState *cpu);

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

/* Hook de "frame NATURAL de hardware" (ver docs/DECISIONS.md 2026-10-22,
 * comparación contra la traza golden de la Fase 2): se llama una vez
 * por cada cruce real de línea 160 (entrada a VBlank) dentro de
 * `advance_one_line()`, sin importar si lo disparó `scheduler_wait_vblank()`
 * (el juego llamando a `VBlankIntrWait`) o `scheduler_tick()` (hardware
 * avanzando "de fondo" mientras el CPU todavía no cedió el control --
 * el caso real durante una inicialización pesada como la de `main()`,
 * que puede tardar muchos VBlanks reales de hardware antes de su primer
 * `VBlankIntrWait`). Esto es DISTINTO de contar llamadas reales a
 * `VBlankIntrWait` (lo que hace `test_boot.c` hoy): el "frame N" de una
 * traza de BizHawk es el N-ésimo VBlank NATURAL de hardware desde el
 * reset, no la N-ésima vez que el juego decide esperar uno. */
typedef void (*SchedulerFrameHook)(CpuState *cpu);
void scheduler_set_frame_hook(SchedulerFrameHook hook);

#endif /* RECOMP_SCHEDULER_H */
