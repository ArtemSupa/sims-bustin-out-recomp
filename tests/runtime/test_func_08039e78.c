/* Test funcional de generated/func_08039e78.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Mismo patron que
 * FUN_0802ce7c/FUN_08016a48: instala dos punteros (el literal YA ES
 * el dato, no se dereferencia nada) y llama dos veces a
 * `FUN_0804c8c4` (el no-op ya confirmado, se linkea real):
 *   1) *(0x03001FC8) = 0x03007160
 *   2) *(0x03001FCC) = 0x03005E60
 * Tambien calcula `REG_BLDY` (0x04000054) y `0x04000039` como
 * posibles argumentos para el primer/segundo bloque, pero como
 * `FUN_0804c8c4` no hace nada con ningun registro, ese computo queda
 * sin efecto observable (mismo hallazgo que en FUN_08016a48).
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

    func_08039e78(&cpu);

    CHECK("instala el puntero 0x03007160 en 0x03001FC8", mem_read32(0x03001fc8u), 0x03007160u);
    CHECK("instala el puntero 0x03005E60 en 0x03001FCC", mem_read32(0x03001fccu), 0x03005e60u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08039e78 instala ambos punteros igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
