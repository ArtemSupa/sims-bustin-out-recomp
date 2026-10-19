/* Test funcional de generated/func_080458d0.c (40 bytes): inicializa/limpia
 * una entrada (indice r0) de un arreglo de stride 16 bytes en 0x03002200:
 *   entry = 0x03002200 + r0*16
 *   entry+0x0  (word0) = r0           (guarda el indice propio)
 *   entry+0x4  (word1) = 0
 *   entry+0x8  (byte0) = entry[+0x8] & 0xFE   (preserva el byte, limpia bit0x1)
 *   entry+0xC  (word3) = 0
 * r4/r5 son callee-saved (push/pop), no se alteran. Sin llamadas.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080458d0(CpuState *cpu);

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
    cpu.lr = 0x08045900u | 1u;
    cpu.r4 = 0x11111111u;
    cpu.r5 = 0x22222222u;
    cpu.r0 = 3u; /* indice */

    const uint32_t base = 0x03002200u;
    const uint32_t entry = base + 3u * 16u;
    mem_write32(entry + 0x0u, 0xAAAAAAAAu);
    mem_write32(entry + 0x4u, 0xBBBBBBBBu);
    mem_write32(entry + 0x8u, 0xCCCCCCDDu); /* byte0 de esta word = 0xDD */
    mem_write32(entry + 0xCu, 0xEEEEEEEEu);

    func_080458d0(&cpu);

    CHECK("entry.word0 = indice (r0)", mem_read32(entry + 0x0u), 3u);
    CHECK("entry.word1 = 0", mem_read32(entry + 0x4u), 0u);
    CHECK("entry+0x8 byte0 = 0xDD & 0xFE = 0xDC (bit0x1 limpio)",
          mem_read8(entry + 0x8u), 0xDCu);
    CHECK("el resto de la word en +0x8 no se toca (bytes 1-3)",
          mem_read32(entry + 0x8u) & 0xFFFFFF00u, 0xCCCCCC00u);
    CHECK("entry.word3 (+0xC) = 0", mem_read32(entry + 0xCu), 0u);
    CHECK("r4 restaurado (callee-saved)", cpu.r4, 0x11111111u);
    CHECK("r5 restaurado (callee-saved)", cpu.r5, 0x22222222u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x08045900u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_080458d0 inicializa la entrada[indice] del arreglo 0x03002200, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
