/* Doble de prueba de FUN_08044fc0 (42 bytes, sin investigar todavia):
 * registra la llamada y el argumento (r0), para probar la logica
 * propia de FUN_08044fa0 sin necesitar entender ese cuerpo todavia.
 */
#include <stdint.h>

#include "cpu.h"

int g_func_08044fc0_call_count = 0;
uint32_t g_func_08044fc0_arg_r0 = 0xFFFFFFFFu;

void func_08044fc0(CpuState *cpu);
void func_08044fc0(CpuState *cpu) {
    g_func_08044fc0_call_count++;
    g_func_08044fc0_arg_r0 = cpu->r0;
}
