#include "dispatch_hook.h"

#include <stddef.h>

static DispatchPresyncHook g_presync_hook = NULL;

void dispatch_set_presync_hook(DispatchPresyncHook hook) {
    g_presync_hook = hook;
}

void dispatch_run_presync_hook(CpuState *cpu, uint32_t target) {
    if (g_presync_hook) {
        g_presync_hook(cpu, target);
    }
}
