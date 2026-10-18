/* Doble de prueba de FUN_080458d0 (40 bytes, sin investigar todavia):
 * registra cada llamada y el valor de r0 (indice de vuelta) recibido,
 * para probar el loop de FUN_080458b8 (4 vueltas, r0=0..3) sin
 * necesitar entender ese cuerpo todavia.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 8
uint32_t g_080458d0_arg_history[HISTORY_MAX];
int g_080458d0_call_count = 0;

void func_080458d0(CpuState *cpu);
void func_080458d0(CpuState *cpu) {
    if (g_080458d0_call_count < HISTORY_MAX) {
        g_080458d0_arg_history[g_080458d0_call_count] = cpu->r0;
    }
    g_080458d0_call_count++;
}
