/* Doble de prueba de FUN_08048a58 (148 bytes, sin investigar
 * todavia), que llama FUN_080489c4 dos veces (loop de r0=0,1). Solo
 * registra argumentos recibidos.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 4
uint32_t g_08048a58_arg_history[HISTORY_MAX];
int g_08048a58_call_count = 0;

void func_08048a58(CpuState *cpu);
void func_08048a58(CpuState *cpu) {
    if (g_08048a58_call_count < HISTORY_MAX) {
        g_08048a58_arg_history[g_08048a58_call_count] = cpu->r0;
    }
    g_08048a58_call_count++;
}
