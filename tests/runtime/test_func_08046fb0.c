/* Test funcional de generated/func_08046fb0.c (20 bytes): limpia
 * `0x03007388` (el MISMO campo que `FUN_08046eb0` ya confirmada
 * escribe en 0), y llama a `FUN_08027dc0`... -- en realidad a
 * `FUN_0801f998` (`SetVCountIRQ`, confirmada por separado) con la
 * linea leida de `*(*(0x08046FC8))+4` (un word de 16 bits).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08046fb0(CpuState *cpu);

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
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(0x03007388u, 0xDEADBEEFu);
    mem_write16(0x03002250u + 4u, 0x60u); /* linea = 0x60 */
    mem_write16(0x04000200u, 0u);
    mem_write16(0x04000004u, 0u);

    func_08046fb0(&cpu);

    CHECK("0x03007388 limpiado", mem_read32(0x03007388u), 0u);
    CHECK("REG_IE |= 0x4 (via SetVCountIRQ)", mem_read16(0x04000200u), 0x4u);
    CHECK("REG_DISPSTAT = 0x20 | (0x60<<8) (via SetVCountIRQ)",
          mem_read16(0x04000004u), 0x20u | (0x60u << 8));
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08046fb0 limpia 0x03007388 y llama a SetVCountIRQ, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
