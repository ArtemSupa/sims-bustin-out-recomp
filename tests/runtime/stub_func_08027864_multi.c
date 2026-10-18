/* Variante del doble de prueba de FUN_08027864 (120 bytes, sin
 * investigar todavia) para tests que necesitan un valor de retorno
 * DISTINTO por cada llamada (a diferencia de stub_func_08027864.c,
 * que usa un solo valor fijo) -- ej. FUN_0802b11c, que llama a
 * FUN_08027864 tres veces y despues lee de vuelta el resultado de la
 * SEGUNDA llamada.
 */
#include <stdint.h>

#include "cpu.h"

#define RETURN_HISTORY_MAX 8
int g_func_08027864_call_count = 0;
uint32_t g_func_08027864_arg_history[RETURN_HISTORY_MAX];
uint32_t g_func_08027864_return_history[RETURN_HISTORY_MAX];

void func_08027864(CpuState *cpu);
void func_08027864(CpuState *cpu) {
    if (g_func_08027864_call_count < RETURN_HISTORY_MAX) {
        g_func_08027864_arg_history[g_func_08027864_call_count] = cpu->r0;
        cpu->r0 = g_func_08027864_return_history[g_func_08027864_call_count];
    }
    g_func_08027864_call_count++;
}
