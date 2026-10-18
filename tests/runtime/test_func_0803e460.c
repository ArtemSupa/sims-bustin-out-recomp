/* Test funcional de generated/func_0803e460.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia (la llama con r0=1, ver
 * test_func_08025c0c.c). Es una funcion "set/clear bit" sobre una
 * unica direccion fija de IWRAM (0x03002180, misma direccion en ambas
 * ramas -- confirmado leyendo las dos constantes del literal pool,
 * 0x803e474 y 0x803e488, dan el mismo valor):
 *   - r0 (parametro) != 0 -> limpia el bit 0 (AND con 0-2 = 0xFFFFFFFE)
 *   - r0 (parametro) == 0 -> prende el bit 0 (OR con 1)
 * Fidelidad al p-code real: el sentido es el opuesto de lo que uno
 * asumiria a primera vista (parametro "verdadero" limpia, no prende).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803e460(CpuState *cpu);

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
    const uint32_t target_addr = 0x03002180u;
    CpuState cpu;

    /* Caso 1: r0=1 (!=0) -> limpia el bit 0 */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.r0 = 1u;
    mem_write32(target_addr, 0xFFu); /* todos los bits bajos prendidos */
    func_0803e460(&cpu);
    CHECK("r0=1: bit 0 limpiado (0xFF -> 0xFE)", mem_read32(target_addr), 0xFEu);
    CHECK("r0=1: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 2: r0=0 -> prende el bit 0 */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.r0 = 0u;
    mem_write32(target_addr, 0xF0u); /* bit 0 apagado */
    func_0803e460(&cpu);
    CHECK("r0=0: bit 0 prendido (0xF0 -> 0xF1)", mem_read32(target_addr), 0xF1u);
    CHECK("r0=0: sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0803e460 limpia/prende el bit 0 segun el parametro, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
