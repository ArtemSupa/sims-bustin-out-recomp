/* Test funcional de generated/func_030033b8.c -- copia en IWRAM,
 * BYTE A BYTE identica, de generated/func_08000334.c (ver
 * test_func_08000334.c para el detalle completo del algoritmo y
 * docs/DECISIONS.md 2026-10-19 para por que se liftea por rango). Solo
 * se reusa UNO de los 3 escenarios ya verificados a mano para
 * confirmar que la copia en IWRAM se comporta identico -- no hace
 * falta re-derivar el algoritmo, es la misma rutina ROM copiada en
 * runtime (hallazgo ya confirmado en Fase 1/3).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_030033b8(CpuState *cpu);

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
    /* Mismo escenario B de test_func_08000334.c: prefijo de un "1"
     * seguido de un "0", mas 1 bit extra de valor "1" -- r5 = 3. */
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08020000u | 1u;
    cpu.r8 = 0xBFFFFFFFu;
    cpu.r0 = 0x02000100u;
    func_030033b8(&cpu);

    CHECK("r5 = 3 (prefijo=1, extra=1), igual que la copia en ROM", cpu.r5, 3u);
    CHECK("r8 tras 3 shifts, igual que la copia en ROM", cpu.r8, 0xFFFFFFF8u);
    CHECK("r0 sin tocar (no hubo recarga)", cpu.r0, 0x02000100u);
    CHECK("retorna via lr", cpu.pc, 0x08020000u);

    if (g_failures == 0) {
        printf("OK: func_030033b8 (copia IWRAM) se comporta identico a "
               "func_08000334 (ROM)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
