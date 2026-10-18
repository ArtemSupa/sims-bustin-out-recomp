/* Dobles de prueba de FUN_0803d850 (328 bytes) y FUN_0803a41c (82
 * bytes), las dos dependencias de FUN_0803d6c0, sin investigar
 * todavia. FUN_0803d850 necesita devolver un valor controlable (el
 * caller solo usa su byte bajo); FUN_0803a41c no deberia llamarse en
 * el camino probado (bit5 de 0x03004310 puesto + retorno de
 * FUN_0803d850 con byte bajo == 1) -- se linkea como red de
 * seguridad.
 */
#include <stdint.h>

#include "cpu.h"

int g_0803d850_call_count = 0;
uint32_t g_0803d850_return = 0;

void func_0803d850(CpuState *cpu);
void func_0803d850(CpuState *cpu) {
    g_0803d850_call_count++;
    cpu->r0 = g_0803d850_return;
}

int g_0803a41c_unexpected_calls = 0;

void func_0803a41c(CpuState *cpu);
void func_0803a41c(CpuState *cpu) { (void)cpu; g_0803a41c_unexpected_calls++; }
