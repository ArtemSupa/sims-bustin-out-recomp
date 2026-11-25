#include "cycle_hook.h"

#include <stddef.h>
#include <stdio.h>

uint64_t g_cpu_cycles = 0;
CycleTickHook g_cycle_tick_hook = NULL;
uint32_t g_rom_next_fetch_is_n = 0;
uint32_t g_rom_prefetch_last_pc = 0;

void cycle_set_tick_hook(CycleTickHook hook) {
    g_cycle_tick_hook = hook;
}

void cycle_reset(void) {
    g_cpu_cycles = 0;
    g_rom_next_fetch_is_n = 0;
    g_rom_prefetch_last_pc = 0;
}

/* Ver el comentario de cycle_check_stack() en cycle_hook.h. Avisa UNA
 * sola vez y nunca aborta. Fuera de linea a proposito: el camino comun
 * (pila sana) queda en una comparacion sin llamada. */
void cycle_report_bad_stack(uint32_t sp) {
    static int warned = 0;
    if (warned) {
        return;
    }
    warned = 1;
    fprintf(stderr,
            "AVISO: el stack pointer salio del rango de IWRAM: sp=0x%08X "
            "(valido 0x%08X-0x%08X). El bus ESPEJA IWRAM cada 32 KB (correcto "
            "segun GBATEK), asi que los pop siguientes van a leer del principio "
            "de IWRAM -- donde vive el codigo copiado del driver de audio -- y "
            "van a devolver instrucciones como si fueran datos. Casi seguro hay "
            "un push/pop desbalanceado antes de este punto. Solo se avisa una "
            "vez.\n",
            sp, STACK_SANE_LO, STACK_SANE_HI - 1u);
}
