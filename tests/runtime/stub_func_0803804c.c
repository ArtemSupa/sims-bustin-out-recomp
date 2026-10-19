/* Doble de prueba de FUN_0803804c (32 bytes, sin investigar todavia):
 * registra la llamada y sus argumentos r0/r1/r2 para probar
 * FUN_0803801c sin necesitar entender este cuerpo todavia.
 */
#include <stdint.h>

#include "cpu.h"

int g_0803804c_call_count = 0;
uint32_t g_0803804c_arg_r0 = 0;
uint32_t g_0803804c_arg_r1 = 0;
uint32_t g_0803804c_arg_r2 = 0;

void func_0803804c(CpuState *cpu);
void func_0803804c(CpuState *cpu) {
    g_0803804c_call_count++;
    g_0803804c_arg_r0 = cpu->r0;
    g_0803804c_arg_r1 = cpu->r1;
    g_0803804c_arg_r2 = cpu->r2;
}
