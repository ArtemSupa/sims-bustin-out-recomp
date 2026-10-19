/* Test funcional de generated/func_0802d0b8.c (98 bytes): sin
 * parametros, 100% guiada por literales. Arma un buffer sombra de OAM
 * DOBLE y lo transfiere a OAM real via DMA3:
 *   Y = *(0x03004d20)           (puntero al buffer, asignado afuera)
 *   plantilla = *(0x080616c4) (8 bytes REALES de la ROM: word0=0x200,
 *     word1=0 -- el patron de "sprite deshabilitado" de cada entrada)
 *   para indice 0..127 (gotcha "LS", limite 0x7f -> 128 iteraciones,
 *   EXACTO el numero de sprites de hardware):
 *     Y[indice]         (8 bytes) = plantilla
 *     Y[indice]+0x400   (8 bytes) = plantilla   (segundo buffer,
 *                                                  double-buffer)
 *   Dispara un DMA3 REAL: DMA3SAD=Y, DMA3DAD=0x07000000 (OAM real),
 *   DMA3CNT=0x84000100 (enable + transferencia de 32 bits + 0x100
 *   words = 1024 bytes = EXACTO el tamanio real de OAM, SIN fuente
 *   fija -- a diferencia del "ClearGpuMemory" ya confirmado, este DMA
 *   SI incrementa la fuente porque copia datos reales, no limpia).
 *   *(0x03004400) = 0 (byte)     (probable flag "copia OAM pendiente")
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0802d0b8(CpuState *cpu);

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
    cpu.lr = 0x0802d200u | 1u;
    cpu.r4 = 0x44444444u;
    cpu.r5 = 0x55555555u;
    cpu.r6 = 0x66666666u;
    cpu.r7 = 0x77777777u;
    cpu.r8 = 0x88888888u;
    cpu.r9 = 0x99999999u;

    const uint32_t y_loc = 0x03004d20u;
    const uint32_t z_loc = 0x03004400u;
    const uint32_t y = 0x02010000u;
    const uint32_t tmpl0 = mem_read32(0x080616c4u);
    const uint32_t tmpl1 = mem_read32(0x080616c8u);

    mem_write32(y_loc, y);
    mem_write8(z_loc, 0xFFu);
    for (uint32_t i = 0; i < 0x800u; i++) {
        mem_write8(y + i, 0xAAu);
    }
    mem_write32(0x040000D4u, 0u);
    mem_write32(0x040000D8u, 0u);
    mem_write32(0x040000DCu, 0u);

    func_0802d0b8(&cpu);

    uint32_t indices[] = {0u, 1u, 63u, 127u};
    for (size_t k = 0; k < sizeof(indices) / sizeof(indices[0]); k++) {
        uint32_t i = indices[k];
        char desc[64];
        snprintf(desc, sizeof(desc), "Y[%u] word0 = plantilla.word0", i);
        CHECK(desc, mem_read32(y + i * 8u + 0u), tmpl0);
        snprintf(desc, sizeof(desc), "Y[%u] word1 = plantilla.word1", i);
        CHECK(desc, mem_read32(y + i * 8u + 4u), tmpl1);
        snprintf(desc, sizeof(desc), "Y+0x400[%u] word0 = plantilla.word0", i);
        CHECK(desc, mem_read32(y + 0x400u + i * 8u + 0u), tmpl0);
        snprintf(desc, sizeof(desc), "Y+0x400[%u] word1 = plantilla.word1", i);
        CHECK(desc, mem_read32(y + 0x400u + i * 8u + 4u), tmpl1);
    }

    CHECK("DMA3SAD = Y", mem_read32(0x040000D4u), y);
    CHECK("DMA3DAD = 0x07000000 (OAM real)", mem_read32(0x040000D8u), 0x07000000u);
    CHECK("DMA3CNT = 0x84000100 (enable+32bit+0x100 words=1024 bytes)",
          mem_read32(0x040000DCu), 0x84000100u);
    CHECK("*(0x03004400) = 0", mem_read8(z_loc), 0u);
    CHECK("r4 restaurado (callee-saved)", cpu.r4, 0x44444444u);
    CHECK("r5 restaurado (callee-saved)", cpu.r5, 0x55555555u);
    CHECK("r6 restaurado (callee-saved)", cpu.r6, 0x66666666u);
    CHECK("r7 restaurado (callee-saved)", cpu.r7, 0x77777777u);
    CHECK("r8 restaurado (callee-saved)", cpu.r8, 0x88888888u);
    CHECK("r9 restaurado (callee-saved)", cpu.r9, 0x99999999u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x0802d200u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0802d0b8 arma el doble buffer sombra de OAM y dispara el DMA3 real hacia OAM, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
