#include "cycle_hook.h"

#include <stddef.h>

uint64_t g_cpu_cycles = 0;
CycleTickHook g_cycle_tick_hook = NULL;

void cycle_set_tick_hook(CycleTickHook hook) {
    g_cycle_tick_hook = hook;
}

void cycle_reset(void) {
    g_cpu_cycles = 0;
}
