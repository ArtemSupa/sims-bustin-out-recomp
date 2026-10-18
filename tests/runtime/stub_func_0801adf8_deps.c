/* Dobles de prueba de FUN_0801ad2c (90 bytes) y FUN_08027a48 (106
 * bytes), sin investigar todavia, que llama FUN_0801adf8. Registran
 * llamadas y argumentos para probar la logica propia de FUN_0801adf8
 * (el loop de 4 vueltas y los argumentos fijos) sin necesitar entender
 * esos cuerpos todavia.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 8
uint32_t g_0801ad2c_arg_r0_history[HISTORY_MAX];
uint32_t g_0801ad2c_arg_r1_history[HISTORY_MAX];
int g_0801ad2c_call_count = 0;

void func_0801ad2c(CpuState *cpu);
void func_0801ad2c(CpuState *cpu) {
    if (g_0801ad2c_call_count < HISTORY_MAX) {
        g_0801ad2c_arg_r0_history[g_0801ad2c_call_count] = cpu->r0;
        g_0801ad2c_arg_r1_history[g_0801ad2c_call_count] = cpu->r1;
    }
    g_0801ad2c_call_count++;
}

int g_08027a48_call_count = 0;
uint32_t g_08027a48_arg_r0 = 0;
uint32_t g_08027a48_arg_r1 = 0;
uint32_t g_08027a48_arg_r2 = 0;

void func_08027a48(CpuState *cpu);
void func_08027a48(CpuState *cpu) {
    g_08027a48_call_count++;
    g_08027a48_arg_r0 = cpu->r0;
    g_08027a48_arg_r1 = cpu->r1;
    g_08027a48_arg_r2 = cpu->r2;
}
