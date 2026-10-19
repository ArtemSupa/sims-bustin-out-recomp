/* Test funcional de generated/func_080272ec.c (22 bytes): calcula
 * ((int16_t)r0 * 256) / (int16_t)r1 usando la FUN_0804cd2c real
 * (division entera con signo, ya confirmada) -- escala una distancia
 * entera a punto fijo Q8 antes de dividirla por un numero de frames,
 * el mismo "paso de tween" ya visto en FUN_0800d17c pero con
 * precision sub-pixel. Retorna el resultado sign-extendido a 16 bits.
 *
 * NOTA: el pcode hace esto con "r0<<16" seguido de "r0>>8"
 * (aritmetico) -- el shift neto es de 16-8=8 bits a la IZQUIERDA del
 * valor sign-extendido a 16 bits, no una division por 256 como
 * parecia a primera vista (bug propio de lectura, corregido antes de
 * escribir el test: el primer intento asumio ">>8" neto y dio 0 en
 * ambos casos).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080272ec(CpuState *cpu);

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

static uint32_t run(uint32_t r0, uint32_t r1) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08027300u | 1u;
    cpu.r0 = r0;
    cpu.r1 = r1;
    func_080272ec(&cpu);
    return cpu.r0;
}

int main(void) {
    CHECK("(100*256)/5 = 5120 (positivo)", run(100u, 5u), 5120u);
    CHECK("(-100*256)/5 = -5120 (negativo, trunca hacia cero)",
          run(0xFF9Cu /* -100 */, 5u), (uint32_t)(int32_t)-5120);
    CHECK("(10*256)/3 = 853 (trunca hacia cero, no redondea)", run(10u, 3u), 853u);
    CHECK("(0*256)/7 = 0", run(0u, 7u), 0u);

    if (g_failures == 0) {
        printf("OK: func_080272ec es division Q8 con signo via FUN_0804cd2c real, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
