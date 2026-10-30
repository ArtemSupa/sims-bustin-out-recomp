#include "cycle_hook.h"

#include <stddef.h>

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
