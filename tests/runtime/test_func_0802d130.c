/* Test funcional de generated/func_0802d130.c (28 bytes): limpia un
 * byte en `*(0x03005860)` y 32 bytes (loop de 32 vueltas, indices
 * 0..31) en `0x03004D30`. Sin llamadas.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0802d130(CpuState *cpu);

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
    uint32_t i;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write8(0x03005860u, 0xAAu);
    for (i = 0; i < 32u; i++) {
        mem_write8(0x03004D30u + i, 0xBBu);
    }
    mem_write8(0x03004D30u + 32u, 0xCCu); /* guarda, no debe tocarse */

    func_0802d130(&cpu);

    CHECK("*(0x03005860) limpio", mem_read8(0x03005860u), 0u);
    for (i = 0; i < 32u; i++) {
        char desc[48];
        snprintf(desc, sizeof(desc), "byte[%u] de 0x03004D30 limpio", i);
        CHECK(desc, mem_read8(0x03004D30u + i), 0u);
    }
    CHECK("guarda en byte 32 intacta", mem_read8(0x03004D30u + 32u), 0xCCu);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0802d130 limpia 1 byte + un array de 32 bytes, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
