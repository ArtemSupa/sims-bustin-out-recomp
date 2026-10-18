/* Test funcional de generated/func_080393d4.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia, identificada por
 * scan_io_register_hits.py (toca `BLDCNT`/`BLDY`). Confirmado:
 * "SetFade(bldcnt_bits, bldy_value)" -- ambos parametros se extraen a
 * 16 bits (via `<<16` seguido de `>>16`, zero-extend desde la parte
 * baja del registro, los bits altos del argumento se descartan):
 *   - `REG_BLDCNT` (0x04000050) = `(r0 & 0xFFFF) | 0x80`
 *   - `REG_BLDY` (0x04000054) = `r1 & 0xFFFF`, con un CLAMP a maximo
 *     16 (el coeficiente de brillo real del GBA va de 0 a 16) -- si el
 *     valor pasa de 16, se fuerza a 16; si es <= 16, se usa tal cual.
 * Sin dependencias, 100% auto-contenida.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080393d4(CpuState *cpu);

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

    /* Caso 1: bldy=10 (<=16, no se clampea) */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.r0 = 0x9999ED00u; /* low16 = 0xED00 */
    cpu.r1 = 0x7777000au; /* low16 = 10 */
    func_080393d4(&cpu);
    CHECK("BLDCNT = (0xED00 & 0xFFFF) | 0x80 = 0xED80", mem_read16(0x04000050u), 0xed80u);
    CHECK("BLDY = 10 (<=16, sin clamp)", mem_read16(0x04000054u), 10u);
    CHECK("sp restaurado (caso 1)", cpu.sp, 0x03007f00u);

    /* Caso 2: bldy=30 (>16, se clampea a 16) */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.r0 = 0x9999ED00u;
    cpu.r1 = 0x5555001eu; /* low16 = 30 */
    func_080393d4(&cpu);
    CHECK("BLDY = 16 (30 clampeado al maximo)", mem_read16(0x04000054u), 16u);
    CHECK("sp restaurado (caso 2)", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_080393d4 (SetFade) escribe BLDCNT/BLDY y clampea BLDY igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
