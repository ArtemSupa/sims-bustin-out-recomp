/* Test funcional de generated/func_080273a0.c: la dependencia mas
 * chica y mas simple de las 4 que usan las sub-ramas de
 * FUN_0800d17c, sin investigar hasta ahora.
 *
 * **Hallazgo real: suma de vectores 2D de 32 bits.** Recibe tres
 * punteros (`r0=A`, `r1=B`, `r2=dest`), cada uno apuntando a un par
 * de words de 32 bits (x,y), y escribe `dest = A + B` componente a
 * componente. 100% auto-contenida, sin llamadas.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080273a0(CpuState *cpu);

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
    const uint32_t ptrA = 0x03003000u;
    const uint32_t ptrB = 0x03003100u;
    const uint32_t ptrDest = 0x03003200u;

    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(ptrA + 0u, (uint32_t)1000);
    mem_write32(ptrA + 4u, (uint32_t)(-500));
    mem_write32(ptrB + 0u, (uint32_t)(-250));
    mem_write32(ptrB + 4u, (uint32_t)300);
    mem_write32(ptrDest + 0u, 0xAAAAAAAAu);
    mem_write32(ptrDest + 4u, 0xAAAAAAAAu);

    cpu.r0 = ptrA;
    cpu.r1 = ptrB;
    cpu.r2 = ptrDest;
    func_080273a0(&cpu);

    CHECK("dest.x = A.x + B.x = 750", mem_read32(ptrDest + 0u), (uint32_t)750);
    CHECK("dest.y = A.y + B.y = -200", mem_read32(ptrDest + 4u), (uint32_t)(-200));
    CHECK("A no se modifica", mem_read32(ptrA + 0u), (uint32_t)1000);
    CHECK("B no se modifica", mem_read32(ptrB + 4u), (uint32_t)300);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_080273a0 suma vectores 2D de 32 bits componente a componente, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
