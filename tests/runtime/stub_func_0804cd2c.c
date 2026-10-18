/* Doble de prueba de FUN_0804cd2c (sin investigar todavia), la unica
 * dependencia que ejercita el camino de "tween" (interpolar hacia un
 * objetivo en N frames) de FUN_0800d17c -- se llama una vez por eje
 * (X e Y), con (r0=delta, r1=contador de frames restantes) y devuelve
 * el "paso" a sumar. Registra ambas llamadas con retornos
 * distinguibles.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 4
uint32_t g_0804cd2c_arg_r0_history[HISTORY_MAX];
uint32_t g_0804cd2c_arg_r1_history[HISTORY_MAX];
uint32_t g_0804cd2c_return_history[HISTORY_MAX];
int g_0804cd2c_call_count = 0;

void func_0804cd2c(CpuState *cpu);
void func_0804cd2c(CpuState *cpu) {
    if (g_0804cd2c_call_count < HISTORY_MAX) {
        g_0804cd2c_arg_r0_history[g_0804cd2c_call_count] = cpu->r0;
        g_0804cd2c_arg_r1_history[g_0804cd2c_call_count] = cpu->r1;
        cpu->r0 = g_0804cd2c_return_history[g_0804cd2c_call_count];
    }
    g_0804cd2c_call_count++;
}
