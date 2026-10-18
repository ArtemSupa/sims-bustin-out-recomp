/* Test funcional de generated/func_03000afc.c: rutina de limpieza rapida
 * (llena con ceros de a 4 palabras -- 16 bytes -- por vuelta de loop, via
 * un STM real de 4 registros, no push/pop de a uno). Tambien escribe dos
 * variables globales fijas en IWRAM a cero.
 *
 * Confirma que el mecanismo mult_addr del lifter generaliza correctamente
 * de 1 registro (push/pop, ya probado en test_func_0801fa28.c) a N
 * registros en una sola instruccion STM/LDM.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_03000afc(CpuState *cpu);

#define EWRAM_BASE 0x02000000u
#define GLOBAL1_ADDR 0x03000b30u
#define GLOBAL2_ADDR 0x03000b34u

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

static void run_clear(uint32_t dest, uint32_t word_count_arg, uint32_t words_actually_cleared) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = EWRAM_BASE + 0x3000;
    cpu.r0 = dest;
    cpu.r1 = word_count_arg;
    cpu.lr = 0x08000000; /* ARM, bit0=0 */

    for (uint32_t i = 0; i < 20; i++) {
        mem_write32(dest + i * 4, 0xDEADBEEFu);
    }
    mem_write32(GLOBAL1_ADDR, 0x11111111u);
    mem_write32(GLOBAL2_ADDR, 0x22222222u);

    func_03000afc(&cpu);

    for (uint32_t i = 0; i < words_actually_cleared; i++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "palabra limpiada [%u]", i);
        CHECK(desc, mem_read32(dest + i * 4), 0);
    }
    for (uint32_t i = words_actually_cleared; i < 20; i++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "palabra NO tocada [%u]", i);
        CHECK(desc, mem_read32(dest + i * 4), 0xDEADBEEFu);
    }
    CHECK("global1 (0x3000b30) limpiado", mem_read32(GLOBAL1_ADDR), 0);
    CHECK("global2 (0x3000b34) limpiado", mem_read32(GLOBAL2_ADDR), 0);
    CHECK("sp restaurado", cpu.sp, EWRAM_BASE + 0x3000);
}

int main(void) {
    /* Caso exacto: 16 palabras pedidas, multiplo de 4 -> se limpian las 16. */
    run_clear(EWRAM_BASE + 0x1000, 16, 16);

    /* Caso de truncamiento: 15 no es multiplo de 4. El loop hace
     * r1 = r1 >> 2 (division entera) ANTES de arrancar, asi que 15 pasa a
     * 3 grupos de 4 palabras = 12 palabras limpiadas, NO 15. Esto es
     * fidelidad al hardware real (trunca, no redondea), no un bug a
     * "corregir" -- ver CLAUDE.md principio 2. */
    run_clear(EWRAM_BASE + 0x1100, 15, 12);

    if (g_failures == 0) {
        printf("OK: func_03000afc se comporta igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
