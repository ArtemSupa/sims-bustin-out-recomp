#ifndef RECOMP_CYCLE_HOOK_H
#define RECOMP_CYCLE_HOOK_H

#include <stdint.h>

#include "cpu.h"

/* Reloj de CPU: ciclos acumulados por el codigo lifteado (ver
 * tools/lifter/codegen.py, estimate_cycles()). Nunca se resetea durante
 * una corrida -- a 16.78 MHz un uint64_t desborda recien en ~35.000
 * anios, asi que no hace falta.
 *
 * NO vive en CpuState a proposito (ver docs/DECISIONS.md 2026-10-21):
 *   - cpu.h documenta que sus campos calzan 1:1 con los registros
 *     reales de Ghidra (ARM:LE:32:v4t); `cycles` no es un registro ARM,
 *     seria el primer campo que rompe esa regla.
 *   - scheduler_presync_if_wait_primitive() y scheduler_tick() guardan
 *     y restauran TODO el CpuState para simular el banking automatico
 *     de una interrupcion asincrona real -- eso REVERTIRIA el reloj si
 *     viviera ahi, que es contabilidad de software y debe seguir
 *     avanzando porque el tiempo si paso de verdad. Como global
 *     separado, el problema no existe: ningun save/restore lo toca. */
extern uint64_t g_cpu_cycles;

/* Hook opcional, liviano (sin depender de scheduler.c/ppu.c/timer.c/
 * irq.c), que el codigo generado llama en CADA branch_target de CADA
 * funcion lifteada (ver tools/lifter/codegen.py) -- por eso es inline y
 * se expone el puntero directo, a diferencia de dispatch_hook.c (que
 * se llama con mucha menos frecuencia, solo en saltos/llamadas
 * indirectas). Por defecto NULL = no hace nada: mismo criterio que
 * dispatch_set_presync_hook/bios_set_vblank_wait_hook -- los ~120
 * tests de funcion individual (que linkean tests/runtime/
 * mem_test_double.c, sin los subsistemas pesados) no registran nada y
 * mantienen su comportamiento EXACTO de antes de este archivo existir.
 * Solo test_boot.c lo registra, apuntando a scheduler_tick(). */
typedef void (*CycleTickHook)(CpuState *cpu);
extern CycleTickHook g_cycle_tick_hook;

static inline void cycle_tick(CpuState *cpu) {
    if (g_cycle_tick_hook) {
        g_cycle_tick_hook(cpu);
    }
}

void cycle_set_tick_hook(CycleTickHook hook);

/* Pone g_cpu_cycles en 0 -- solo para un test que corra mas de un
 * "boot" en el mismo proceso (hoy nadie lo necesita, cada test es su
 * propio proceso y los estaticos arrancan en 0 solos). Existe como UNA
 * funcion para que nunca se desincronice de scheduler_reset(), que
 * tiene que resetear el reloj de hardware (g_hw_cycles, src/runtime/
 * scheduler.c) junto con este en el mismo paso. */
void cycle_reset(void);

#endif /* RECOMP_CYCLE_HOOK_H */
