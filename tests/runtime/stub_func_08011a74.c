/* Doble de prueba de FUN_08011a74 (114 bytes, sin investigar todavia):
 * registra cada llamada y el valor de r0 (direccion de la entrada
 * activa) para probar el loop de FUN_08011a48 sin necesitar entender
 * ese cuerpo todavia.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 16
uint32_t g_08011a74_arg_history[HISTORY_MAX];
int g_08011a74_call_count = 0;

void func_08011a74(CpuState *cpu);
void func_08011a74(CpuState *cpu) {
    if (g_08011a74_call_count < HISTORY_MAX) {
        g_08011a74_arg_history[g_08011a74_call_count] = cpu->r0;
    }
    g_08011a74_call_count++;
}
