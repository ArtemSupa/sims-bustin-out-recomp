/* Test funcional de generated/func_08039e78.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Mismo patron que
 * FUN_0802ce7c/FUN_08016a48: instala dos punteros, pero antes de cada
 * instalacion llama a `FUN_0804c8c4` -- que, corregido el bug real del
 * lifter que ignoraba CALLOTHER (ver docs/DECISIONS.md 2026-10-19),
 * resulto ser un wrapper de `svc 0x0B` (BIOS CpuSet), NO un no-op como
 * se habia documentado antes en Fase 3.
 *
 * Hallazgo real confirmado con los valores reales del literal pool:
 * - Bloque 1: CpuSet(origen=ROM 0x0800B564, destino=IWRAM 0x03007160,
 *   control=0x04000054 -- coincide numericamente con REG_BLDY, pero es
 *   un control word) = copia real de 84 words (336 bytes). Despues
 *   instala el puntero 0x03007160 en `*(0x03001FC8)`.
 * - Bloque 2: CpuSet(origen=ROM 0x0800B6A4, destino=IWRAM 0x03005E60,
 *   control=0x04000039) = copia real de 57 words (228 bytes). Despues
 *   instala el puntero 0x03005E60 en `*(0x03001FCC)`.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08039e78(CpuState *cpu);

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
    mem_write32(0x03001fc8u, 0u);
    mem_write32(0x03001fccu, 0u);
    /* Basura previa en los destinos reales de los CpuSet. */
    mem_write32(0x03007160u, 0xDEADBEEFu);
    mem_write32(0x03005e60u, 0xDEADBEEFu);

    func_08039e78(&cpu);

    CHECK("instala el puntero 0x03007160 en 0x03001FC8", mem_read32(0x03001fc8u), 0x03007160u);
    CHECK("instala el puntero 0x03005E60 en 0x03001FCC", mem_read32(0x03001fccu), 0x03005e60u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    /* CpuSet REAL: confirma primer y ultimo word de cada copia contra
     * la ROM real (no la basura que habia antes). */
    CHECK("CpuSet bloque 1: primer word copiado desde ROM 0x0800B564",
          mem_read32(0x03007160u), mem_read32(0x0800b564u));
    CHECK("CpuSet bloque 1: ultimo word (word 83) copiado",
          mem_read32(0x03007160u + 83u * 4u), mem_read32(0x0800b564u + 83u * 4u));
    CHECK("CpuSet bloque 2: primer word copiado desde ROM 0x0800B6A4",
          mem_read32(0x03005e60u), mem_read32(0x0800b6a4u));
    CHECK("CpuSet bloque 2: ultimo word (word 56) copiado",
          mem_read32(0x03005e60u + 56u * 4u), mem_read32(0x0800b6a4u + 56u * 4u));

    if (g_failures == 0) {
        printf("OK: func_08039e78 instala ambos punteros Y dispara los 2 "
               "CpuSet reales (336 + 228 bytes de ROM a IWRAM) a traves de "
               "FUN_0804c8c4\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
