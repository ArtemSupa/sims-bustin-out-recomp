#ifndef RECOMP_DISPATCH_HOOK_H
#define RECOMP_DISPATCH_HOOK_H

#include "cpu.h"

/* Hook opcional, liviano (sin depender de scheduler.c/ppu.c/irq.c/etc.),
 * que generated/dispatch_table.c llama ANTES de ejecutar el cuerpo real
 * de cualquier direccion conocida (ver tools/lifter/gen_dispatch_table.py
 * y docs/DECISIONS.md 2026-10-21). Por defecto no hace nada (NULL) --
 * mismo patron que bios_set_vblank_wait_hook (src/runtime/bios.h): evita
 * forzar los subsistemas pesados sobre tests (ej. test_dispatch_table)
 * que nunca llegan a invocar dispatch_call() de verdad. Solo test_boot.c
 * lo registra, apuntando a scheduler_presync_if_wait_primitive(). */
typedef void (*DispatchPresyncHook)(CpuState *cpu, uint32_t target);

void dispatch_set_presync_hook(DispatchPresyncHook hook);
void dispatch_run_presync_hook(CpuState *cpu, uint32_t target);

#endif /* RECOMP_DISPATCH_HOOK_H */
