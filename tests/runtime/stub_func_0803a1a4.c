/* Doble de prueba de FUN_0803a1a4 (128 bytes), la unica dependencia
 * de FUN_0803d850, sin investigar todavia. Solo registra que se
 * llamo -- FUN_0803d850 no usa ningun valor de retorno suyo despues
 * de la llamada.
 */
#include <stdint.h>

#include "cpu.h"

int g_0803a1a4_call_count = 0;

void func_0803a1a4(CpuState *cpu);
void func_0803a1a4(CpuState *cpu) { (void)cpu; g_0803a1a4_call_count++; }
