/* Test funcional de la primera funcion lifteada completa:
 * generated/func_08000288.c (rutina tipo memcpy de palabras de 32 bits,
 * ver docs/HARDWARE.md). No se puede incluir directo porque generated/ no
 * se commitea (principio 5 del CLAUDE.md) -- este archivo se usa solo
 * cuando generated/func_08000288.c existe localmente (ver
 * tests/runtime/README.md).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08000288(CpuState *cpu);

#define EWRAM_BASE 0x02000000u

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

static void run_copy(uint32_t src, uint32_t dst, uint32_t end, uint32_t words_written_pattern_base) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.r1 = src;
    cpu.r2 = dst;
    cpu.r4 = end;
    cpu.lr = 0x08000000; /* ARM, bit0=0 */

    for (uint32_t i = 0; i < 16; i++) {
        mem_write32(src + i * 4, words_written_pattern_base + i);
        mem_write32(dst + i * 4, 0xDEADBEEFu);
    }

    func_08000288(&cpu);

    uint32_t byte_count = end - dst;
    uint32_t word_count = (byte_count + 3) / 4; /* redondea hacia arriba, igual que el pcode real */

    for (uint32_t i = 0; i < word_count; i++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "palabra copiada [%u]", i);
        CHECK(desc, mem_read32(dst + i * 4), words_written_pattern_base + i);
    }
    for (uint32_t i = word_count; i < 16; i++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "palabra NO tocada [%u]", i);
        CHECK(desc, mem_read32(dst + i * 4), 0xDEADBEEFu);
    }
}

int main(void) {
    /* Caso simple: copia exacta de 4 palabras (16 bytes). */
    run_copy(EWRAM_BASE + 0x1000, EWRAM_BASE + 0x2000, EWRAM_BASE + 0x2000 + 16, 0x1111);

    /* Caso de redondeo: 10 bytes no es multiplo de 4 -> el pcode real
     * redondea hacia arriba a 12 bytes (3 palabras). Esto es fidelidad al
     * hardware real, no un bug a "corregir". */
    run_copy(EWRAM_BASE + 0x3000, EWRAM_BASE + 0x4000, EWRAM_BASE + 0x4000 + 10, 0x2222);

    /* Caso largo: 10 palabras. */
    run_copy(EWRAM_BASE + 0x5000, EWRAM_BASE + 0x6000, EWRAM_BASE + 0x6000 + 40, 0x3333);

    /* Caso vacio: src==dst (diferencia 0) -> no copia nada (retorno temprano). */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.r1 = EWRAM_BASE + 0x7000;
        cpu.r2 = EWRAM_BASE + 0x8000;
        cpu.r4 = cpu.r2; /* r4 - r2 == 0 */
        cpu.lr = 0x08000000;
        mem_write32(cpu.r2, 0xCAFEBABEu);
        func_08000288(&cpu);
        CHECK("caso vacio no toca memoria", mem_read32(EWRAM_BASE + 0x8000), 0xCAFEBABEu);
    }

    if (g_failures == 0) {
        printf("OK: func_08000288 se comporta igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
