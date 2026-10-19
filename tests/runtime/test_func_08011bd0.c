/* Test funcional de generated/func_08011bd0.c (32 bytes): limpia el
 * "contador" compartido en `0x03003350` (el MISMO que
 * `FUN_08011bf8` lee/decrementa), y despues recorre un array de 12
 * entradas de 20 bytes (base `0x03003170`) llamando a
 * `FUN_08011bf8` sobre cada una -- 12 vueltas (mismo gotcha "LS").
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08011bd0(CpuState *cpu);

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
    CpuState cpu;
    uint32_t i, j;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(0x03003350u, 0xDEADBEEFu); /* contador, debe quedar en 0 */
    for (i = 0; i < 12u; i++) {
        for (j = 0; j < 0x14u; j += 4u) {
            mem_write32(0x03003170u + i * 0x14u + j, 0xAAAAAAAAu);
        }
    }

    func_08011bd0(&cpu);

    CHECK("contador 0x03003350 limpiado a 0", mem_read32(0x03003350u), 0u);
    for (i = 0; i < 12u; i++) {
        for (j = 0; j < 0x14u; j += 4u) {
            char desc[64];
            snprintf(desc, sizeof(desc), "entrada[%u]+0x%X limpia", i, j);
            CHECK(desc, mem_read32(0x03003170u + i * 0x14u + j), 0u);
        }
    }
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08011bd0 limpia 12 entradas de 20 bytes (y el contador compartido), igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
