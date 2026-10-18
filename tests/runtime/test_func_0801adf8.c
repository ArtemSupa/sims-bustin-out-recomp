/* Test funcional de generated/func_0801adf8.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Tres partes:
 *   1) Loop que llama a `FUN_0801ad2c` (90 bytes, sin investigar --
 *      se stubea) con `(r0=indice, r1=0)` -- OJO: 4 vueltas (indice
 *      0..3), no 3, mismo gotcha de "unsigned menor-o-igual" que
 *      FUN_080458b8 (ver docs/HARDWARE.md).
 *   2) Llama a `FUN_08027a48` (106 bytes, sin investigar -- se
 *      stubea) con `(r0=0x03001A20, r1=0, r2=0x3C)`.
 *   3) Pasa `0x800` (`0x80<<4`) a `FUN_08027864` (reusa el stub
 *      existente) y guarda el retorno en `0x03001A20+0x30`.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801adf8(CpuState *cpu);
extern uint32_t g_0801ad2c_arg_r0_history[];
extern uint32_t g_0801ad2c_arg_r1_history[];
extern int g_0801ad2c_call_count;
extern int g_08027a48_call_count;
extern uint32_t g_08027a48_arg_r0;
extern uint32_t g_08027a48_arg_r1;
extern uint32_t g_08027a48_arg_r2;
extern int g_func_08027864_call_count;
extern uint32_t g_func_08027864_arg_r0;
extern uint32_t g_func_08027864_return;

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
    const uint32_t base_addr = 0x03001a20u; /* 0x801ae28 -> 0x03001A20 */

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_0801ad2c_call_count = 0;
    g_08027a48_call_count = 0;
    g_func_08027864_call_count = 0;
    g_func_08027864_arg_r0 = 0;
    g_func_08027864_return = 0x90807060u;

    func_0801adf8(&cpu);

    CHECK("FUN_0801ad2c llamado 4 veces (indice 0..3, no 3)", (uint32_t)g_0801ad2c_call_count, 4u);
    for (uint32_t i = 0; i < 4; i++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "vuelta %u: r0=%u", i, i);
        CHECK(desc, g_0801ad2c_arg_r0_history[i], i);
        CHECK("r1=0 en cada vuelta", g_0801ad2c_arg_r1_history[i], 0u);
    }

    CHECK("FUN_08027a48 llamado exactamente una vez", (uint32_t)g_08027a48_call_count, 1u);
    CHECK("FUN_08027a48 recibe r0=0x03001A20", g_08027a48_arg_r0, base_addr);
    CHECK("FUN_08027a48 recibe r1=0", g_08027a48_arg_r1, 0u);
    CHECK("FUN_08027a48 recibe r2=0x3C", g_08027a48_arg_r2, 0x3cu);

    CHECK("FUN_08027864 llamado exactamente una vez", (uint32_t)g_func_08027864_call_count, 1u);
    CHECK("FUN_08027864 recibe 0x800 (0x80<<4)", g_func_08027864_arg_r0, 0x800u);
    CHECK("retorno guardado en 0x03001A20+0x30", mem_read32(base_addr + 0x30u), 0x90807060u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0801adf8 ejecuta el loop y llama a sus dependencias con los argumentos correctos\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
