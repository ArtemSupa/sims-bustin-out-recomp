/* Doble de prueba de FUN_0801f0e4 (100 bytes, sin investigar
 * todavia), llamada por FUN_0801f168 cuando el pad esta "deshabilitado"
 * (flag en 0x03004258 != 0). Solo registra la llamada.
 */
#include <stdint.h>

#include "cpu.h"

int g_func_0801f0e4_call_count = 0;

void func_0801f0e4(CpuState *cpu);
void func_0801f0e4(CpuState *cpu) {
    (void)cpu;
    g_func_0801f0e4_call_count++;
}
