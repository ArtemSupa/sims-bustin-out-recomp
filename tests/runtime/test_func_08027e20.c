/* Test funcional de generated/func_08027e20.c: la función cuyo valor
 * de retorno decide la rama "pesada" de `FUN_08027cac` (ver
 * docs/HARDWARE.md) — quedaba como la última pieza sin explicar de
 * ese mecanismo. **Hallazgo real:** compara `*(0x03004350)` contra
 * `*(0x03004390)` — las MISMAS dos direcciones del "rotador" de 24
 * bytes ya documentado. Retorna `1` si son DISTINTAS, `0` si son
 * IGUALES — un clásico "dirty flag por comparación": si el word0 de
 * `0x03004350` (el "modo/índice actual", usado también por
 * `FUN_08027e7c` como índice de tabla) cambió respecto a la última
 * copia procesada en `0x03004390`, hay trabajo nuevo que hacer.
 * Sin dependencias, 100% auto-contenida.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027e20(CpuState *cpu);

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

    /* Caso 1: iguales -> retorna 0 */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(0x03004350u, 0x77u);
    mem_write32(0x03004390u, 0x77u);
    func_08027e20(&cpu);
    CHECK("iguales: retorna 0", cpu.r0, 0u);
    CHECK("iguales: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 2: distintas -> retorna 1 */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(0x03004350u, 0x3u);
    mem_write32(0x03004390u, 0x7u);
    func_08027e20(&cpu);
    CHECK("distintas: retorna 1", cpu.r0, 1u);
    CHECK("distintas: sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08027e20 compara 0x03004350 contra 0x03004390 igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
