/* Doble de prueba de FUN_08041258 (62 bytes, sin investigar todavia):
 * solo registra que lo llamaron, para poder probar la logica PROPIA de
 * FUN_08041244 (que arma un argumento y lo escribe en memoria antes de
 * llamarlo) sin necesitar entender ese cuerpo todavia.
 */
#include <stdint.h>

#include "cpu.h"

int g_func_08041258_call_count = 0;

void func_08041258(CpuState *cpu);
void func_08041258(CpuState *cpu) {
    (void)cpu;
    g_func_08041258_call_count++;
}
