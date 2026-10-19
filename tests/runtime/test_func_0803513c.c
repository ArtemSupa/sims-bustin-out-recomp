/* Test funcional de generated/func_0803513c.c (30 bytes):
 * **Hallazgo real: limpia TODA la VRAM via DMA3** (el truco clasico
 * del AGB SDK de "fuente fija" -- copia el MISMO word cero repetido,
 * sin incrementar la fuente). Arma un word local en cero en el
 * stack, lo pasa como `REG_DMA3SAD` (`0x040000D4` = direccion del
 * local), `REG_DMA3DAD = 0x06000000` (base real de VRAM, confirmado
 * exacto -- el literal es `0xC0<<19`), `REG_DMA3CNT = 0x8100C000`
 * (enable + fuente fija + 16 bits + `0xC000`=49152 halfwords =
 * 96KB = tamanio REAL de la VRAM del GBA). No se verifica el efecto
 * de la transferencia en si (el arnes de prueba no simula DMA real,
 * solo el bus de registros) -- se verifica que los registros quedan
 * armados correctamente, que es lo que el codigo generado hace.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803513c(CpuState *cpu);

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

    func_0803513c(&cpu);

    CHECK("DMA3SAD = direccion del word local (sp-4)", mem_read32(0x040000D4u), 0x03007efcu);
    CHECK("el word fuente esta en 0", mem_read16(0x03007efcu), 0u);
    CHECK("DMA3DAD = 0x06000000 (base real de VRAM)", mem_read32(0x040000D8u), 0x06000000u);
    CHECK("DMA3CNT = 0x8100C000 (enable+fuente fija+16bit+0xC000 halfwords=96KB)",
          mem_read32(0x040000DCu), 0x8100C000u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0803513c arma un DMA3 que limpia toda la VRAM, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
