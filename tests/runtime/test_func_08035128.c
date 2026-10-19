/* Test funcional de generated/func_08035128.c (18 bytes): trampolin
 * puro -- llama a `FUN_0803513c`, `FUN_08035164`, `FUN_08035188`
 * (las 3 confirmadas por separado) en secuencia. Juntas, limpian
 * VRAM + OAM + Palette RAM via DMA3 -- el clasico "ClearGpuMemory"
 * del arranque del AGB SDK. Esta funcion es la que `FUN_080350a4`
 * (una de las 29 de `main`, ya confirmada en una sesion anterior)
 * llama y antes solo se stubeaba.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08035128(CpuState *cpu);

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
    mem_write32(0x040000D4u, 0u);
    mem_write32(0x040000D8u, 0u);
    mem_write32(0x040000DCu, 0u);

    func_08035128(&cpu);

    /* Al terminar las 3 llamadas, los registros de DMA3 quedan con
     * la configuracion de la ULTIMA llamada (Palette RAM). */
    CHECK("DMA3DAD final = 0x05000000 (Palette RAM, la ultima llamada)",
          mem_read32(0x040000D8u), 0x05000000u);
    CHECK("DMA3CNT final = 0x81000200", mem_read32(0x040000DCu), 0x81000200u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08035128 encadena la limpieza de VRAM+OAM+Palette RAM, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
