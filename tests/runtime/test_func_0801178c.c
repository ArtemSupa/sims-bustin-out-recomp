/* Test funcional de generated/func_0801178c.c (14 bytes): wrapper
 * trivial -- `memset(r0, 0, 8)` via `FUN_08027a48` (confirmada).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801178c(CpuState *cpu);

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
    const uint32_t dest = 0x03003000u;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(dest + 0u, 0xAAAAAAAAu);
    mem_write32(dest + 4u, 0xAAAAAAAAu);
    mem_write32(dest + 8u, 0xBBBBBBBBu); /* guarda, no debe tocarse */
    cpu.r0 = dest;

    func_0801178c(&cpu);

    CHECK("[dest+0..7] limpios", mem_read32(dest + 0u), 0u);
    CHECK("[dest+4..7] limpios", mem_read32(dest + 4u), 0u);
    CHECK("guarda en dest+8 intacta", mem_read32(dest + 8u), 0xBBBBBBBBu);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0801178c hace memset(dest,0,8) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
