/* Doble de prueba de FUN_080278e4 (154 bytes, sin investigar todavia):
 * registra la llamada y su argumento r0, y devuelve un valor fijo en
 * r0 para probar FUN_0802ead8 (que guarda ese retorno en memoria) sin
 * necesitar entender este cuerpo todavia.
 */
#include <stdint.h>

#include "cpu.h"

int g_080278e4_call_count = 0;
uint32_t g_080278e4_arg_r0 = 0;
uint32_t g_080278e4_return_value = 0x11223344u;

void func_080278e4(CpuState *cpu);
void func_080278e4(CpuState *cpu) {
    g_080278e4_call_count++;
    g_080278e4_arg_r0 = cpu->r0;
    cpu->r0 = g_080278e4_return_value;
}
