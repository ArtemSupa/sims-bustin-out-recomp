/* Test funcional de generated/func_080003c8.c (56 bytes reales,
 * 0x080003c8-0x080003fc -- lifteado por RANGO, ver
 * test_func_08000334.c y docs/DECISIONS.md 2026-10-19).
 *
 * Casi identica a func_080003ac (misma cola compartida, mismo chequeo
 * de buffer agotado), pero SIN combinar con el r5 anterior -- escribe
 * directo el valor de los r9 bits leidos ("variante de lectura cruda",
 * sin acumular sobre una lectura previa). Ensamblador real:
 *   movs r5,r8, lsl r9
 *   beq 0x080003e4
 *   rsb r5,r9,#0x20
 *   mov r5,r8, lsr r5
 *   mov r8,r8, lsl r9
 *   bx lr
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080003c8(CpuState *cpu);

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

static CpuState run(uint32_t r9, uint32_t r8, uint32_t r5, uint32_t r0) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08020000u | 1u;
    cpu.r9 = r9;
    cpu.r8 = r8;
    cpu.r5 = r5;
    cpu.r0 = r0;
    func_080003c8(&cpu);
    return cpu;
}

int main(void) {
    /* Mismo buffer que el escenario 1 de func_080003ac (r9=4,
     * r8=0xF8000000 -> bits extraidos 0xF), pero con r5 inicial
     * "basura" (0xDEADBEEF) para probar que el valor se SOBREESCRIBE
     * en vez de combinarse con OR como hace FUN_080003ac. */
    {
        CpuState c = run(4u, 0xF8000000u, 0xDEADBEEFu, 0x02000100u);
        CHECK("r5 = 0xF (sobreescrito, no OR con la basura anterior)",
              c.r5, 0xFu);
        CHECK("r8 tras el shift de golpe", c.r8, 0x80000000u);
        CHECK("r9 sin tocar (es parametro, no se escribe)", c.r9, 4u);
        CHECK("r0 sin tocar (no hizo falta recargar)", c.r0, 0x02000100u);
        CHECK("retorna via lr", c.pc, 0x08020000u);
    }

    if (g_failures == 0) {
        printf("OK: func_080003c8 extrae N bits de golpe del buffer y "
               "SOBREESCRIBE r5 (a diferencia de FUN_080003ac, que lo "
               "combina con OR)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
