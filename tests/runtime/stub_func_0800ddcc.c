/* Doble de prueba de FUN_0800ddcc (56 bytes, sin investigar todavia):
 * registra cada llamada y el valor de r0 (indice de vuelta 0..3) para
 * probar el loop de FUN_0800dda4 sin necesitar entender ese cuerpo
 * todavia.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 8
uint32_t g_0800ddcc_arg_history[HISTORY_MAX];
int g_0800ddcc_call_count = 0;

void func_0800ddcc(CpuState *cpu);
void func_0800ddcc(CpuState *cpu) {
    if (g_0800ddcc_call_count < HISTORY_MAX) {
        g_0800ddcc_arg_history[g_0800ddcc_call_count] = cpu->r0;
    }
    g_0800ddcc_call_count++;
}
