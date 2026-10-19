/* Test funcional de generated/func_08035188.c (30 bytes): igual
 * patron para PALRAM -- `REG_DMA3DAD = 0x05000000` (base real de
 * Palette RAM), `REG_DMA3CNT = 0x81000200` (enable + fuente fija +
 * 16 bits + `0x200`=512 halfwords = 1024 bytes = tamanio REAL de la
 * paleta del GBA).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08035188(CpuState *cpu);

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

    func_08035188(&cpu);

    CHECK("DMA3SAD = direccion del word local (sp-4)", mem_read32(0x040000D4u), 0x03007efcu);
    CHECK("el word fuente esta en 0", mem_read16(0x03007efcu), 0u);
    CHECK("DMA3DAD = 0x05000000 (base real de Palette RAM)", mem_read32(0x040000D8u), 0x05000000u);
    CHECK("DMA3CNT = 0x81000200 (enable+fuente fija+16bit+0x200 halfwords=1024 bytes)",
          mem_read32(0x040000DCu), 0x81000200u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08035188 arma un DMA3 que limpia toda la Palette RAM, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
