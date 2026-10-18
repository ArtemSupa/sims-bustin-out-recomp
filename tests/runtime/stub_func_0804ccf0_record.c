/* Doble de prueba de FUN_0804ccf0 (el trampolin generico "bx r0" que
 * ya aparece en los handlers de VCount/HBlank, siempre sin
 * investigar el destino real): solo registra que lo llamaron y con
 * que valor de r0, sin saltar a ningun lado.
 */
#include <stdint.h>

#include "cpu.h"

int g_func_0804ccf0_call_count = 0;
uint32_t g_func_0804ccf0_arg_r0 = 0;

void func_0804ccf0(CpuState *cpu);
void func_0804ccf0(CpuState *cpu) {
    g_func_0804ccf0_call_count++;
    g_func_0804ccf0_arg_r0 = cpu->r0;
}
