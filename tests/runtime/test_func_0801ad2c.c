/* Test funcional de generated/func_0801ad2c.c (90 bytes): dado
 * (r0=i, r1=j), resuelve una entrada de una tabla REAL de la ROM
 * (0x08052e08, stride 8: word0=p=puntero a datos, word1=q) hacia un
 * struct destino en RAM (0x03001980, stride 40 por `i`, 20 por `j`):
 *   DEST = 0x03001980 + i*40 + j*20
 *   DEST+0x0 (byte)  = *(p+0x4) (byte)
 *   DEST+0x2 (half)  = *(p+0x0) (half)
 *   DEST+0x4 (half)  = *(p+0x2) (half)
 *   DEST+0x6 (byte)  = byte bajo de A[i].word1 (q)
 *   DEST+0x8 (word)  = p + ((*(p+0x6)<<8) + *(p+0x7))
 *   DEST+0xC (word)  = p + ((*(p+0xa)<<8) + *(p+0xb))
 *   DEST+0x10 (word) = p + ((*(p+0xe)<<8) + *(p+0xf))
 * Los ultimos 3 campos resuelven offsets relativos de 16 bits (big
 * endian, guardados como par de bytes) a punteros absolutos -- patron
 * tipico de datos de animacion/sprite con offsets relativos al propio
 * bloque. Usa la tabla y los datos REALES de la ROM (no fixtures
 * fabricados), porque A_BASE (0x08052e08) cae en ROM de solo lectura.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801ad2c(CpuState *cpu);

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

static void run_case(const char *label, uint32_t i, uint32_t j) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x0801ae00u | 1u;

    const uint32_t a_base = 0x08052e08u;
    const uint32_t b_base = 0x03001980u;
    const uint32_t entry = a_base + i * 8u;
    const uint32_t p = mem_read32(entry);
    const uint32_t q = mem_read32(entry + 4u);
    const uint32_t dest = b_base + i * 40u + j * 20u;

    mem_write32(dest + 0x0u, 0xFFFFFFFFu);
    mem_write32(dest + 0x4u, 0xFFFFFFFFu);
    mem_write32(dest + 0x8u, 0xFFFFFFFFu);
    mem_write32(dest + 0xCu, 0xFFFFFFFFu);
    mem_write32(dest + 0x10u, 0xFFFFFFFFu);

    cpu.r0 = i;
    cpu.r1 = j;

    func_0801ad2c(&cpu);

    char desc[96];
    const uint32_t expect_8 = p + (((mem_read8(p + 6u)) << 8) + mem_read8(p + 7u));
    const uint32_t expect_c = p + (((mem_read8(p + 0xau)) << 8) + mem_read8(p + 0xbu));
    const uint32_t expect_10 = p + (((mem_read8(p + 0xeu)) << 8) + mem_read8(p + 0xfu));

    snprintf(desc, sizeof(desc), "%s: DEST+0x0 = *(p+4) byte", label);
    CHECK(desc, mem_read8(dest + 0x0u), mem_read8(p + 4u));
    snprintf(desc, sizeof(desc), "%s: DEST+0x2 = *(p+0) half", label);
    CHECK(desc, mem_read16(dest + 0x2u), mem_read16(p + 0u));
    snprintf(desc, sizeof(desc), "%s: DEST+0x4 = *(p+2) half", label);
    CHECK(desc, mem_read16(dest + 0x4u), mem_read16(p + 2u));
    snprintf(desc, sizeof(desc), "%s: DEST+0x6 = byte bajo de q", label);
    CHECK(desc, mem_read8(dest + 0x6u), (uint8_t)q);
    snprintf(desc, sizeof(desc), "%s: DEST+0x8 = p + offset(p+6,p+7)", label);
    CHECK(desc, mem_read32(dest + 0x8u), expect_8);
    snprintf(desc, sizeof(desc), "%s: DEST+0xC = p + offset(p+a,p+b)", label);
    CHECK(desc, mem_read32(dest + 0xCu), expect_c);
    snprintf(desc, sizeof(desc), "%s: DEST+0x10 = p + offset(p+e,p+f)", label);
    CHECK(desc, mem_read32(dest + 0x10u), expect_10);
    snprintf(desc, sizeof(desc), "%s: pc = lr sin bit de Thumb", label);
    CHECK(desc, cpu.pc, 0x0801ae00u);
    snprintf(desc, sizeof(desc), "%s: sp restaurado", label);
    CHECK(desc, cpu.sp, 0x03007f00u);
}

int main(void) {
    run_case("i=0,j=0", 0u, 0u);
    run_case("i=2,j=1", 2u, 1u);

    if (g_failures == 0) {
        printf("OK: func_0801ad2c resuelve offsets relativos de una entrada de tabla real de la ROM a punteros absolutos en el struct destino, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
