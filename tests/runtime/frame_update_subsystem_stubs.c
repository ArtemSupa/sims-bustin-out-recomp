/* Dobles de prueba para las 11 funciones que FUN_08027cac llama DIRECTO
 * (no via dispatch_call). Mismo criterio que tests/runtime/
 * main_subsystem_stubs.c: aislar la logica PROPIA de FUN_08027cac
 * (contadores, flags, rotacion de buffers en el bloque de estado global
 * de IWRAM 0x03004280.. -- ver docs/HARDWARE.md) sin necesitar entender
 * o probar los 11 subsistemas que llama.
 *
 * func_08027e20 es la unica cuyo valor de retorno (r0) importa: decide
 * la rama condicional dentro de FUN_08027cac (el bit bajo de r0 != 0).
 * g_ret_08027e20 lo controla desde el test.
 */
#include <stdint.h>

#include "cpu.h"

#define FRAME_CALL_HISTORY_MAX 16

uint32_t g_frame_call_history[FRAME_CALL_HISTORY_MAX];
int g_frame_call_count = 0;
uint32_t g_ret_08027e20 = 1;

static void record_call(uint32_t id) {
    if (g_frame_call_count < FRAME_CALL_HISTORY_MAX) {
        g_frame_call_history[g_frame_call_count] = id;
    }
    g_frame_call_count++;
}

#define DEFINE_STUB(name, id)                       \
    void name(CpuState *cpu);                        \
    void name(CpuState *cpu) {                        \
        (void)cpu;                                     \
        record_call((id));                              \
    }

DEFINE_STUB(func_0803d6c0, 0x0803d6c0u)
DEFINE_STUB(func_08027ea4, 0x08027ea4u)
DEFINE_STUB(func_08027e44, 0x08027e44u)
DEFINE_STUB(func_0801f168, 0x0801f168u)
DEFINE_STUB(func_08027e7c, 0x08027e7cu)
DEFINE_STUB(func_08001168, 0x08001168u)
DEFINE_STUB(func_0800d17c, 0x0800d17cu)
DEFINE_STUB(func_080489c4, 0x080489c4u)
DEFINE_STUB(func_080117d4, 0x080117d4u)
DEFINE_STUB(func_0802d054, 0x0802d054u)

void func_08027e20(CpuState *cpu);
void func_08027e20(CpuState *cpu) {
    record_call(0x08027e20u);
    cpu->r0 = g_ret_08027e20;
}
