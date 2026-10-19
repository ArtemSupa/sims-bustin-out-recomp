/* Doble de prueba de FUN_0804ccb0 (62 bytes, sin investigar todavia):
 * registra cada llamada y sus argumentos r0/r1 para probar el loop de
 * FUN_0803801c sin necesitar entender este cuerpo todavia.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 16
uint32_t g_0804ccb0_arg_r0_history[HISTORY_MAX];
uint32_t g_0804ccb0_arg_r1_history[HISTORY_MAX];
int g_0804ccb0_call_count = 0;

void func_0804ccb0(CpuState *cpu);
void func_0804ccb0(CpuState *cpu) {
    if (g_0804ccb0_call_count < HISTORY_MAX) {
        g_0804ccb0_arg_r0_history[g_0804ccb0_call_count] = cpu->r0;
        g_0804ccb0_arg_r1_history[g_0804ccb0_call_count] = cpu->r1;
    }
    g_0804ccb0_call_count++;
}
