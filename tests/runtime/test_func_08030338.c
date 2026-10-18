/* Test funcional de generated/func_08030338.c: la más grande de las 29
 * funciones que llama `main` sin nombrar todavía (112 bytes),
 * originalmente deferida por tamaño -- retomada con stubs para sus 2
 * dependencias sin investigar (ver tests/runtime/
 * stub_func_08030338_deps.c; `FUN_080278e4` es la misma dependencia ya
 * vista en `FUN_08037c0c`).
 *
 * Estructura confirmada leyendo el p-code completo:
 *   1) `FUN_080278e4(0x1500)` -> `*(0x03001ED0)`
 *   2) `FUN_080278e4(0x438)` -> `*(0x03001ED4)`
 *   3) `FUN_08024d18(*(0x03001ED0), 0x40, 0x54)` -> `*(0x03001ED8)`
 *      (lee de vuelta el resultado del paso 1)
 *   4) `FUN_08024d18(*(0x03001ED4), 0xF, 0x48)` -> `*(0x03001EDC)`
 *      (lee de vuelta el resultado del paso 2)
 *   5) loop de **4 vueltas** (mismo gotcha "LS" de ARM): llama a
 *      `FUN_080278e4(0x100)` cada vez (argumento fijo) y llena un
 *      array de 4 words en `0x03001EF0..0x03001EFC`
 *   6) escrituras fijas de cero: `0x030059E4`=0 (32 bits),
 *      `0x030059E0`=0 (32 bits), `0x03001EE2/E4/E6/E8`=0 (16 bits cada
 *      una), `0x03001EE0`=0 (8 bits)
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08030338(CpuState *cpu);
extern uint32_t g_080278e4_arg_history[];
extern uint32_t g_080278e4_return_history[];
extern int g_080278e4_call_count;
extern uint32_t g_08024d18_arg_r0_history[];
extern uint32_t g_08024d18_arg_r1_history[];
extern uint32_t g_08024d18_arg_r2_history[];
extern uint32_t g_08024d18_return_history[];
extern int g_08024d18_call_count;

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        uint32_t a_ = (uint32_t)(actual);                                    \
        uint32_t e_ = (uint32_t)(expected);                                  \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=0x%08X, esperado=0x%08X)\n", desc, a_, e_); \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

int main(void) {
    const uint32_t dest1 = 0x03001ed0u;
    const uint32_t dest2 = 0x03001ed4u;
    const uint32_t dest3 = 0x03001ed8u;
    const uint32_t dest4 = 0x03001edcu;
    const uint32_t array_base = 0x03001ef0u;

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_080278e4_call_count = 0;
    g_08024d18_call_count = 0;
    g_080278e4_return_history[0] = 0x11111111u; /* dest1 */
    g_080278e4_return_history[1] = 0x22222222u; /* dest2 */
    g_080278e4_return_history[2] = 0x44444444u; /* array[0] */
    g_080278e4_return_history[3] = 0x55555555u; /* array[1] */
    g_080278e4_return_history[4] = 0x66666666u; /* array[2] */
    g_080278e4_return_history[5] = 0x77777777u; /* array[3] */
    g_08024d18_return_history[0] = 0x33333333u; /* dest3 */
    g_08024d18_return_history[1] = 0x99999999u; /* dest4 */

    /* "basura" previa para confirmar que las escrituras de cero realmente pisan algo */
    mem_write32(0x030059e4u, 0xFFFFFFFFu);
    mem_write32(0x030059e0u, 0xFFFFFFFFu);
    mem_write16(0x03001ee2u, 0xFFFFu);
    mem_write16(0x03001ee4u, 0xFFFFu);
    mem_write16(0x03001ee6u, 0xFFFFu);
    mem_write16(0x03001ee8u, 0xFFFFu);
    mem_write8(0x03001ee0u, 0xFFu);

    func_08030338(&cpu);

    CHECK("FUN_080278e4 llamado 6 veces", (uint32_t)g_080278e4_call_count, 6u);
    CHECK("llamada 1: arg=0x1500", g_080278e4_arg_history[0], 0x1500u);
    CHECK("llamada 2: arg=0x438", g_080278e4_arg_history[1], 0x438u);
    for (int i = 2; i < 6; i++) {
        CHECK("llamadas del loop: arg=0x100 (fijo)", g_080278e4_arg_history[i], 0x100u);
    }

    CHECK("*(0x03001ED0) = retorno de la llamada 1", mem_read32(dest1), 0x11111111u);
    CHECK("*(0x03001ED4) = retorno de la llamada 2", mem_read32(dest2), 0x22222222u);

    CHECK("FUN_08024d18 llamado 2 veces", (uint32_t)g_08024d18_call_count, 2u);
    CHECK("llamada 1: r0=*(0x03001ED0)", g_08024d18_arg_r0_history[0], 0x11111111u);
    CHECK("llamada 1: r1=0x40", g_08024d18_arg_r1_history[0], 0x40u);
    CHECK("llamada 1: r2=0x54", g_08024d18_arg_r2_history[0], 0x54u);
    CHECK("llamada 2: r0=*(0x03001ED4)", g_08024d18_arg_r0_history[1], 0x22222222u);
    CHECK("llamada 2: r1=0xF", g_08024d18_arg_r1_history[1], 0xfu);
    CHECK("llamada 2: r2=0x48", g_08024d18_arg_r2_history[1], 0x48u);

    CHECK("*(0x03001ED8) = retorno de FUN_08024d18 #1", mem_read32(dest3), 0x33333333u);
    CHECK("*(0x03001EDC) = retorno de FUN_08024d18 #2", mem_read32(dest4), 0x99999999u);

    CHECK("array[0] (0x03001EF0)", mem_read32(array_base + 0u), 0x44444444u);
    CHECK("array[1] (0x03001EF4)", mem_read32(array_base + 4u), 0x55555555u);
    CHECK("array[2] (0x03001EF8)", mem_read32(array_base + 8u), 0x66666666u);
    CHECK("array[3] (0x03001EFC)", mem_read32(array_base + 12u), 0x77777777u);

    CHECK("0x030059E4 = 0 (32 bits)", mem_read32(0x030059e4u), 0u);
    CHECK("0x030059E0 = 0 (32 bits)", mem_read32(0x030059e0u), 0u);
    CHECK("0x03001EE2 = 0 (16 bits)", mem_read16(0x03001ee2u), 0u);
    CHECK("0x03001EE4 = 0 (16 bits)", mem_read16(0x03001ee4u), 0u);
    CHECK("0x03001EE6 = 0 (16 bits)", mem_read16(0x03001ee6u), 0u);
    CHECK("0x03001EE8 = 0 (16 bits)", mem_read16(0x03001ee8u), 0u);
    CHECK("0x03001EE0 = 0 (8 bits)", mem_read8(0x03001ee0u), 0u);

    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08030338 (la mas grande de las 29) hace todo su setup igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
