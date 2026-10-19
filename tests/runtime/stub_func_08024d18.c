/* Doble de prueba de FUN_08024d18 (56 bytes, sin investigar todavia):
 * registra la llamada y sus argumentos r1/r2 (los que el llamador
 * arma explicitamente -- r0 queda con el valor de retorno que dejo la
 * llamada anterior a FUN_080278e4 dentro de FUN_0802ead8, sin
 * reasignar, asi que no se lo trata como argumento real), y devuelve
 * un valor fijo en r0 para probar FUN_0802ead8 sin necesitar entender
 * este cuerpo todavia.
 */
#include <stdint.h>

#include "cpu.h"

int g_08024d18_call_count = 0;
uint32_t g_08024d18_arg_r1 = 0;
uint32_t g_08024d18_arg_r2 = 0;
uint32_t g_08024d18_return_value = 0x55667788u;

void func_08024d18(CpuState *cpu);
void func_08024d18(CpuState *cpu) {
    g_08024d18_call_count++;
    g_08024d18_arg_r1 = cpu->r1;
    g_08024d18_arg_r2 = cpu->r2;
    cpu->r0 = g_08024d18_return_value;
}
