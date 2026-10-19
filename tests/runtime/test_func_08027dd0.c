/* Test funcional de generated/func_08027dd0.c (28 bytes): inicializa
 * un struct de 24 bytes (6 words) en `0x03004390` -- UNO de los 3
 * buffers rotativos ya confirmados (FUN_08027cac/FUN_08027d54):
 * `word0 = 0x80 | r0`, `word1 = r1`, `word2 = r2`, `word3..5 = 0`.
 * Sin llamadas.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027dd0(CpuState *cpu);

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
    cpu.r0 = 0x5u;
    cpu.r1 = 0x1111u;
    cpu.r2 = 0x2222u;

    func_08027dd0(&cpu);

    CHECK("word0 = 0x80|0x5 = 0x85", mem_read32(0x03004390u), 0x85u);
    CHECK("word1 = r1", mem_read32(0x03004394u), 0x1111u);
    CHECK("word2 = r2", mem_read32(0x03004398u), 0x2222u);
    CHECK("word3 = 0", mem_read32(0x0300439Cu), 0u);
    CHECK("word4 = 0", mem_read32(0x030043A0u), 0u);
    CHECK("word5 = 0", mem_read32(0x030043A4u), 0u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08027dd0 inicializa el buffer rotativo en 0x03004390, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
