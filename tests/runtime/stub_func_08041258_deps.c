/* Dobles de prueba de las 7 dependencias sin investigar de
 * FUN_08041258 (62 bytes): FUN_080496f8, FUN_08049968, FUN_080498e0,
 * FUN_080412e0, FUN_080412ec, FUN_08041308, FUN_080412c8. Se stubean
 * para probar solo la secuencia de llamadas + argumentos propia de
 * FUN_08041258, sin necesitar entender esos 7 cuerpos todavia.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 8
uint32_t g_08041258_deps_call_history[HISTORY_MAX];
uint32_t g_08041258_deps_arg_history[HISTORY_MAX];
int g_08041258_deps_call_count = 0;

static void record(uint32_t id, uint32_t arg) {
    if (g_08041258_deps_call_count < HISTORY_MAX) {
        g_08041258_deps_call_history[g_08041258_deps_call_count] = id;
        g_08041258_deps_arg_history[g_08041258_deps_call_count] = arg;
    }
    g_08041258_deps_call_count++;
}

void func_080496f8(CpuState *cpu);
void func_080496f8(CpuState *cpu) { record(0x080496f8u, cpu->r0); }

void func_08049968(CpuState *cpu);
void func_08049968(CpuState *cpu) { record(0x08049968u, cpu->r0); }

void func_080498e0(CpuState *cpu);
void func_080498e0(CpuState *cpu) { record(0x080498e0u, cpu->r0); }

void func_080412e0(CpuState *cpu);
void func_080412e0(CpuState *cpu) { record(0x080412e0u, cpu->r0); }

void func_080412ec(CpuState *cpu);
void func_080412ec(CpuState *cpu) { record(0x080412ecu, cpu->r0); }

void func_08041308(CpuState *cpu);
void func_08041308(CpuState *cpu) { record(0x08041308u, cpu->r0); }

void func_080412c8(CpuState *cpu);
void func_080412c8(CpuState *cpu) { record(0x080412c8u, cpu->r0); }
