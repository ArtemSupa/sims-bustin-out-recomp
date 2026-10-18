/* Dobles de prueba de las 6 funciones (ademas del ya conocido
 * FUN_08044fc0) que llama FUN_08037c0c, todas sin investigar todavia:
 * FUN_080278e4 (154 bytes), FUN_08037f94 (74 bytes, su retorno decide
 * la rama), FUN_08037f54 (54 bytes), FUN_08037c74 (20 bytes),
 * FUN_0803801c (46 bytes, llamada 4 veces dentro del loop) y
 * FUN_08037b90 (114 bytes).
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 16
uint32_t g_08037c0c_call_history[HISTORY_MAX];
int g_08037c0c_call_count = 0;

static void record(uint32_t id) {
    if (g_08037c0c_call_count < HISTORY_MAX) {
        g_08037c0c_call_history[g_08037c0c_call_count] = id;
    }
    g_08037c0c_call_count++;
}

uint32_t g_080278e4_arg_r0 = 0;
uint32_t g_080278e4_return = 0;
void func_080278e4(CpuState *cpu);
void func_080278e4(CpuState *cpu) {
    record(0x080278e4u);
    g_080278e4_arg_r0 = cpu->r0;
    cpu->r0 = g_080278e4_return;
}

uint32_t g_08037f94_return = 0;
void func_08037f94(CpuState *cpu);
void func_08037f94(CpuState *cpu) {
    record(0x08037f94u);
    cpu->r0 = g_08037f94_return;
}

void func_08037f54(CpuState *cpu);
void func_08037f54(CpuState *cpu) { (void)cpu; record(0x08037f54u); }

void func_08037c74(CpuState *cpu);
void func_08037c74(CpuState *cpu) { (void)cpu; record(0x08037c74u); }

#define LOOP_HISTORY_MAX 8
uint32_t g_0803801c_arg_r0_history[LOOP_HISTORY_MAX];
uint32_t g_0803801c_arg_r1_history[LOOP_HISTORY_MAX];
uint32_t g_0803801c_arg_r2_history[LOOP_HISTORY_MAX];
int g_0803801c_call_count = 0;
void func_0803801c(CpuState *cpu);
void func_0803801c(CpuState *cpu) {
    record(0x0803801cu);
    if (g_0803801c_call_count < LOOP_HISTORY_MAX) {
        g_0803801c_arg_r0_history[g_0803801c_call_count] = cpu->r0;
        g_0803801c_arg_r1_history[g_0803801c_call_count] = cpu->r1;
        g_0803801c_arg_r2_history[g_0803801c_call_count] = cpu->r2;
    }
    g_0803801c_call_count++;
}

void func_08037b90(CpuState *cpu);
void func_08037b90(CpuState *cpu) { (void)cpu; record(0x08037b90u); }
