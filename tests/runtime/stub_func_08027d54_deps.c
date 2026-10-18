/* Dobles de prueba de FUN_08026908 (24 bytes) y FUN_08027dc0 (14
 * bytes), sin investigar todavia, que llama FUN_08027d54. Registran
 * llamadas y el argumento (r0) de FUN_08027dc0 (que cambia segun una
 * condicion) para probar la logica propia de FUN_08027d54 sin
 * necesitar entender esos cuerpos todavia.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 4
uint32_t g_08027d54_call_history[HISTORY_MAX];
int g_08027d54_call_count = 0;
uint32_t g_08027dc0_arg_r0 = 0xFFFFFFFFu;

static void record(uint32_t id) {
    if (g_08027d54_call_count < HISTORY_MAX) {
        g_08027d54_call_history[g_08027d54_call_count] = id;
    }
    g_08027d54_call_count++;
}

void func_08026908(CpuState *cpu);
void func_08026908(CpuState *cpu) { (void)cpu; record(0x08026908u); }

void func_08027dc0(CpuState *cpu);
void func_08027dc0(CpuState *cpu) {
    record(0x08027dc0u);
    g_08027dc0_arg_r0 = cpu->r0;
}
