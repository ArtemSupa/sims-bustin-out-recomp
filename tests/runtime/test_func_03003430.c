/* Test funcional de generated/func_03003430.c -- copia en IWRAM,
 * BYTE A BYTE identica, de generated/func_080003ac.c (ver
 * test_func_080003ac.c para el detalle completo y docs/DECISIONS.md
 * 2026-10-19 para por que se liftea por rango). Reusa el escenario 1
 * (camino directo, sin recarga) ya verificado a mano.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_03003430(CpuState *cpu);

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
    cpu.r5 = 0x5u;
    cpu.r0 = 0x02000100u;
    func_03003430(&cpu);

    CHECK("r5 = (r5<<4)|0xF = 0x5F, igual que la copia en ROM", cpu.r5, 0x5Fu);
    CHECK("r8 tras el shift de golpe, igual que la copia en ROM", cpu.r8, 0x80000000u);
    CHECK("r0 sin tocar (no hizo falta recargar)", cpu.r0, 0x02000100u);
    CHECK("retorna via lr", cpu.pc, 0x08020000u);

    if (g_failures == 0) {
        printf("OK: func_03003430 (copia IWRAM) se comporta identico a "
               "func_080003ac (ROM)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
