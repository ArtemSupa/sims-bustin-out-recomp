/* Doble de prueba de FUN_08027b20 (64 bytes, sin investigar todavia):
 * registra la llamada y sus 3 argumentos (r0, r1, r2), para probar la
 * aritmetica propia de FUN_08027830 sin necesitar entender ese cuerpo
 * todavia.
 */
#include <stdint.h>

#include "cpu.h"

int g_func_08027b20_call_count = 0;
uint32_t g_func_08027b20_arg_r0 = 0;
uint32_t g_func_08027b20_arg_r1 = 0;
uint32_t g_func_08027b20_arg_r2 = 0;

void func_08027b20(CpuState *cpu);
void func_08027b20(CpuState *cpu) {
    g_func_08027b20_call_count++;
    g_func_08027b20_arg_r0 = cpu->r0;
    g_func_08027b20_arg_r1 = cpu->r1;
    g_func_08027b20_arg_r2 = cpu->r2;
}
