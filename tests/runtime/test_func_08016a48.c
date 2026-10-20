/* Test funcional de generated/func_08016a48.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Instala dos punteros (mismo
 * patron que FUN_0802ce7c) PERO, antes de cada instalacion, llama a
 * `FUN_0804c8c4` -- que, corregido el bug real del lifter que ignoraba
 * CALLOTHER (ver docs/DECISIONS.md 2026-10-19), resulto ser un wrapper
 * de 4 bytes para `svc 0x0B` (BIOS CpuSet), NO un no-op como se habia
 * documentado antes en Fase 3 (bajo el lifter viejo, la SWI ignorada
 * hacia que la funcion se COMPORTARA como un no-op, pero no lo era).
 *
 * Hallazgo real confirmado con los valores reales del literal pool:
 * - Bloque 1: CpuSet(origen=ROM 0x0800B36C, destino=IWRAM 0x030036D0,
 *   control=0x04000084 -- el mismo valor numerico que REG_SOUNDCNT_X,
 *   coincidencia de bits, NO una escritura a ese registro) = copia
 *   REAL de 132 words (528 bytes) de ROM a IWRAM. Despues instala el
 *   puntero 0x030036D0 (el destino que ACABA de llenarse) en
 *   `*(0x03003360)`.
 * - Bloque 2: CpuSet(origen=ROM 0x080002EC, destino=IWRAM 0x03003370,
 *   control=0x040000D4 -- igual, coincide con REG_DMA3SAD pero es un
 *   control word) = copia real de 212 words (848 bytes). Despues
 *   instala el puntero 0x03003370 en `*(0x030036C0)`.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08016a48(CpuState *cpu);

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
    mem_write32(0x03003360u, 0u);
    mem_write32(0x030036c0u, 0u);
    /* Deja basura previa en los destinos reales de los CpuSet para
     * confirmar que la copia SI los sobreescribe. */
    mem_write32(0x030036d0u, 0xDEADBEEFu);
    mem_write32(0x03003370u, 0xDEADBEEFu);

    func_08016a48(&cpu);

    CHECK("instala el puntero 0x030036D0 en 0x03003360", mem_read32(0x03003360u), 0x030036d0u);
    CHECK("instala el puntero 0x03003370 en 0x030036C0", mem_read32(0x030036c0u), 0x03003370u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    /* CpuSet REAL: el primer word copiado a cada destino debe coincidir
     * con el primer word real de la ROM en el origen correspondiente
     * (no la basura que habia antes). */
    CHECK("CpuSet bloque 1: primer word copiado desde ROM 0x0800B36C",
          mem_read32(0x030036d0u), mem_read32(0x0800b36cu));
    CHECK("CpuSet bloque 2: primer word copiado desde ROM 0x080002EC",
          mem_read32(0x03003370u), mem_read32(0x080002ecu));
    /* Y el ULTIMO word de cada copia (132 y 212 words respectivamente)
     * -- confirma la cantidad real, no solo que algo se copio. */
    CHECK("CpuSet bloque 1: ultimo word (word 131) copiado",
          mem_read32(0x030036d0u + 131u * 4u), mem_read32(0x0800b36cu + 131u * 4u));
    CHECK("CpuSet bloque 2: ultimo word (word 211) copiado",
          mem_read32(0x03003370u + 211u * 4u), mem_read32(0x080002ecu + 211u * 4u));

    if (g_failures == 0) {
        printf("OK: func_08016a48 instala ambos punteros Y dispara los 2 "
               "CpuSet reales (528 + 848 bytes de ROM a IWRAM) a traves de "
               "FUN_0804c8c4\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
