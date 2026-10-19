/* Test funcional de generated/func_08027dc0.c (14 bytes): wrapper
 * que llama a `FUN_08027dd0` (confirmada por separado) con
 * `(r0=passthrough, r1=0, r2=0)` -- "encola un nuevo pedido de
 * dispatch con indice=r0" en el buffer rotativo `0x03004390`.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027dc0(CpuState *cpu);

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
    cpu.r0 = 0xCu; /* indice de pedido, igual al que main() pasaba segun docs previos */

    func_08027dc0(&cpu);

    CHECK("word0 = 0x80|0xC = 0x8C", mem_read32(0x03004390u), 0x8Cu);
    CHECK("word1 = 0 (forwarded)", mem_read32(0x03004394u), 0u);
    CHECK("word2 = 0 (forwarded)", mem_read32(0x03004398u), 0u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08027dc0 reenvia a func_08027dd0 con r1=r2=0, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
