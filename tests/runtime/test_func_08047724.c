/* Test funcional de generated/func_08047724.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Es un wrapper chico: arma tres
 * argumentos (r0, r1, r2) desde su literal pool y llama a
 * `FUN_0804c8c4`.
 *
 * Hallazgo real (corrigiendo Fase 3, ver docs/DECISIONS.md 2026-10-19):
 * `FUN_0804c8c4` NO es un no-op -- es un wrapper de 4 bytes para
 * `svc 0x0B` (BIOS CpuSet). El bug real estaba en el lifter viejo, que
 * ignoraba CALLOTHER sin distinguir cuales eran reales (la SWI) de
 * cuales eran solo informativos (el cambio de modo ARM/Thumb) -- bajo
 * ese lifter, la funcion SE COMPORTABA como no-op (la SWI se descartaba
 * en silencio), pero el hardware real SI hace el CpuSet.
 *
 * Argumentos reales: r0=origen ROM 0x0800B77C, r1=destino IWRAM
 * 0x03007390, r2=control 0x04000032 (coincide numericamente con
 * REG_BG3PB -- pura coincidencia de bits, NO una escritura a ese
 * registro: es el control word de CpuSet, 32 bits + 50 words = copia
 * real de 200 bytes).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08047724(CpuState *cpu);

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
    /* Valores reales del literal pool en ROM:
     *   0x8047734 -> 0x0800B77C (origen)
     *   0x8047738 -> 0x03007390 (destino)
     *   0x804773C -> 0x04000032 (control: 32 bits, 50 words) */
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    /* Basura previa en el destino real del CpuSet. */
    mem_write32(0x03007390u, 0xDEADBEEFu);

    func_08047724(&cpu);

    /* r0 NO se verifica: el epilogo de esta funcion hace "pop {r0}; bx r0"
     * (idiom de retorno de Thumb-1) y pisa el r0 original (0x0800B77C)
     * con la direccion de retorno -- comportamiento correcto, no se
     * puede observar el r0 intermedio desde afuera sin instrumentar. */
    CHECK("r1 = 0x03007390", cpu.r1, 0x03007390u);
    CHECK("r2 = 0x04000032 (control de CpuSet, no un registro real)", cpu.r2, 0x04000032u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    /* CpuSet REAL: 50 words (200 bytes) copiados de ROM 0x0800B77C a
     * IWRAM 0x03007390. */
    CHECK("CpuSet: primer word copiado desde ROM 0x0800B77C",
          mem_read32(0x03007390u), mem_read32(0x0800b77cu));
    CHECK("CpuSet: ultimo word (word 49) copiado",
          mem_read32(0x03007390u + 49u * 4u), mem_read32(0x0800b77cu + 49u * 4u));

    if (g_failures == 0) {
        printf("OK: func_08047724 arma los argumentos correctos y dispara "
               "el CpuSet real (200 bytes de ROM a IWRAM) via FUN_0804c8c4\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
