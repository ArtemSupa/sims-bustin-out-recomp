/* Test funcional de generated/func_0803e448.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia (la llama con r0=5, ver
 * test_func_08025c0c.c). Es trivial: escribe el argumento r0 directo
 * en una direccion fija de IWRAM (0x0300217C, leida del literal pool).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803e448(CpuState *cpu);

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
    const uint32_t target_addr = 0x0300217cu; /* 0x803e450 -> 0x0300217C */

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.r0 = 5u;
    cpu.lr = 0x08010000u;

    func_0803e448(&cpu);

    CHECK("0x0300217C = 5 (el argumento r0)", mem_read32(target_addr), 5u);

    if (g_failures == 0) {
        printf("OK: func_0803e448 escribe el argumento igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
