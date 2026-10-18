/* Dobles de prueba de FUN_080278e4 (154 bytes, la misma dependencia
 * sin investigar que ya aparecio en FUN_08037c0c) y FUN_08024d18 (56
 * bytes), que llama FUN_08030338. FUN_080278e4 se llama 6 veces con
 * argumentos distintos (las primeras dos se leen de vuelta despues,
 * asi que necesitan devolver valores DISTINGUIBLES) -- mismo motivo
 * que stub_func_08027864_multi.c, pero para esta otra funcion sin
 * investigar.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 8
uint32_t g_080278e4_arg_history[HISTORY_MAX];
uint32_t g_080278e4_return_history[HISTORY_MAX];
int g_080278e4_call_count = 0;

void func_080278e4(CpuState *cpu);
void func_080278e4(CpuState *cpu) {
    if (g_080278e4_call_count < HISTORY_MAX) {
        g_080278e4_arg_history[g_080278e4_call_count] = cpu->r0;
        cpu->r0 = g_080278e4_return_history[g_080278e4_call_count];
    }
    g_080278e4_call_count++;
}

#define FD18_HISTORY_MAX 4
uint32_t g_08024d18_arg_r0_history[FD18_HISTORY_MAX];
uint32_t g_08024d18_arg_r1_history[FD18_HISTORY_MAX];
uint32_t g_08024d18_arg_r2_history[FD18_HISTORY_MAX];
uint32_t g_08024d18_return_history[FD18_HISTORY_MAX];
int g_08024d18_call_count = 0;

void func_08024d18(CpuState *cpu);
void func_08024d18(CpuState *cpu) {
    if (g_08024d18_call_count < FD18_HISTORY_MAX) {
        g_08024d18_arg_r0_history[g_08024d18_call_count] = cpu->r0;
        g_08024d18_arg_r1_history[g_08024d18_call_count] = cpu->r1;
        g_08024d18_arg_r2_history[g_08024d18_call_count] = cpu->r2;
        cpu->r0 = g_08024d18_return_history[g_08024d18_call_count];
    }
    g_08024d18_call_count++;
}
