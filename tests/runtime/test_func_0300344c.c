/* Test funcional de generated/func_0300344c.c -- copia en IWRAM,
 * BYTE A BYTE identica, de generated/func_080003c8.c (ver
 * test_func_080003c8.c para el detalle completo y docs/DECISIONS.md
 * 2026-10-19 para por que se liftea por rango).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0300344c(CpuState *cpu);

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
    cpu.lr = 0x08020000u | 1u;
    cpu.r9 = 4u;
    cpu.r8 = 0xF8000000u;
    cpu.r5 = 0xDEADBEEFu;
    cpu.r0 = 0x02000100u;
    func_0300344c(&cpu);

    CHECK("r5 = 0xF (sobreescrito), igual que la copia en ROM", cpu.r5, 0xFu);
    CHECK("r8 tras el shift de golpe, igual que la copia en ROM", cpu.r8, 0x80000000u);
    CHECK("r0 sin tocar (no hizo falta recargar)", cpu.r0, 0x02000100u);
    CHECK("retorna via lr", cpu.pc, 0x08020000u);

    if (g_failures == 0) {
        printf("OK: func_0300344c (copia IWRAM) se comporta identico a "
               "func_080003c8 (ROM)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
