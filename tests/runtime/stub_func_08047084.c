/* Doble de prueba de FUN_08047084 (50 bytes, sin investigar todavia):
 * solo registra que se llamo, para probar FUN_08046ef0 sin necesitar
 * entender este cuerpo todavia (FUN_08046ef0 no usa ningun valor de
 * retorno suyo despues de la llamada).
 */
#include <stdint.h>

#include "cpu.h"

int g_08047084_call_count = 0;

void func_08047084(CpuState *cpu);
void func_08047084(CpuState *cpu) { (void)cpu; g_08047084_call_count++; }
