/* Test funcional de generated/func_08011bf8.c (26 bytes):
 * `memset(r0, 0, 0x14)` via `FUN_08027a48`, y despues, si el
 * "contador" compartido en `0x03003350` es distinto de cero, lo
 * decrementa en 1 (si ya es 0, lo deja en 0 -- no hace wraparound).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08011bf8(CpuState *cpu);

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

static void run(uint32_t dest, uint32_t counter_inicial) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(0x03003350u, counter_inicial);
    for (uint32_t i = 0; i < 0x14u; i += 4u) {
        mem_write32(dest + i, 0xAAAAAAAAu);
    }
    cpu.r0 = dest;
    func_08011bf8(&cpu);
    for (uint32_t i = 0; i < 0x14u; i += 4u) {
        char desc[48];
        snprintf(desc, sizeof(desc), "[dest+0x%X] limpio", i);
        CHECK(desc, mem_read32(dest + i), 0u);
    }
    if (cpu.sp != 0x03007f00u) { printf("FAIL: sp no restaurado\n"); g_failures++; }
}

int main(void) {
    run(0x03003000u, 5u);
    CHECK("contador!=0: decrementa (5->4)", mem_read32(0x03003350u), 4u);

    run(0x03003100u, 0u);
    CHECK("contador==0: se queda en 0 (sin wraparound)", mem_read32(0x03003350u), 0u);

    if (g_failures == 0) {
        printf("OK: func_08011bf8 hace memset+decrementa el contador compartido, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
