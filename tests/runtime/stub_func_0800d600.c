/* Doble de prueba de FUN_0800d600 (36 bytes, sin investigar todavia):
 * registra la llamada y el argumento (r0), para probar la logica
 * propia de FUN_0800d564 (que apaga la pantalla via REG_DISPCNT y
 * despues llama a esta con r0=0) sin necesitar entender ese cuerpo
 * todavia.
 */
#include <stdint.h>

#include "cpu.h"

int g_func_0800d600_call_count = 0;
uint32_t g_func_0800d600_arg_r0 = 0xFFFFFFFFu;

void func_0800d600(CpuState *cpu);
void func_0800d600(CpuState *cpu) {
    g_func_0800d600_call_count++;
    g_func_0800d600_arg_r0 = cpu->r0;
}
