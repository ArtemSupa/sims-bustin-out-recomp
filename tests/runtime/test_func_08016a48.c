/* Test funcional de generated/func_08016a48.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Instala dos PUNTEROS (mismo
 * patron que FUN_0802ce7c: el literal YA ES el dato, no se
 * dereferencia nada):
 *   1) *(0x03003360) = 0x030036D0
 *   2) *(0x030036C0) = 0x03003370
 * Entre cada instalacion llama a `FUN_0804c8c4` -- la misma funcion
 * que ya se confirmo no-op real en test_func_08047724.c (`bx lr`, 4
 * bytes) -- se linkea la implementacion REAL (no un stub), sin riesgo.
 *
 * Hallazgo real: tambien calcula r0=puntero a ROM y r2=REG_SOUNDCNT_X
 * (primer bloque) / REG_DMA3SAD (segundo bloque), pero como
 * FUN_0804c8c4 no hace nada con ningun registro, ese computo queda sin
 * efecto observable en este build -- el trabajo real que probablemente
 * se pensaba hacer (algo con sonido/DMA3) esta deshabilitado.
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

    func_08016a48(&cpu);

    CHECK("instala el puntero 0x030036D0 en 0x03003360", mem_read32(0x03003360u), 0x030036d0u);
    CHECK("instala el puntero 0x03003370 en 0x030036C0", mem_read32(0x030036c0u), 0x03003370u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08016a48 instala ambos punteros igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
