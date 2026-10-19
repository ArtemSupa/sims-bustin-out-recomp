/* Test funcional de generated/func_080272a8.c: una de las 4
 * dependencias de las sub-ramas de FUN_0800d17c (bits 1/2/3), hasta
 * ahora sin investigar.
 *
 * **Hallazgo real: es un wrapper de FUN_08027218 (seno Q16) que
 * reduce la precision a Q8.** Llama a FUN_08027218(angulo) y
 * despues hace un shift aritmetico (con signo) de 8 bits a la
 * derecha sobre el resultado -- `sin_q16(angulo) >> 8` -- dando
 * `sin(angulo) * 256` en vez de `* 65536`. El shift es ARITMETICO
 * (floor, no truncamiento hacia cero): confirmado empiricamente que
 * para valores negativos el resultado es 1 menos que la division
 * truncada cuando hay resto (ej. sin_q16(-1)=-1608, -1608>>8=-7, NO
 * -6 que daria el truncamiento hacia cero de -1608/256=-6.28).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include "cpu.h"
#include "bus.h"

#define TEST_PI 3.14159265358979323846

extern void func_080272a8(CpuState *cpu);

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        int32_t a_ = (int32_t)(actual);                                      \
        int32_t e_ = (int32_t)(expected);                                    \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=%d, esperado=%d)\n", desc, a_, e_);   \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static int32_t sin_q8(int32_t angle_byte) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.r0 = (uint32_t)angle_byte;
    func_080272a8(&cpu);
    if (cpu.sp != 0x03007f00u) {
        printf("FAIL: sp no restaurado para angulo %d\n", angle_byte);
        g_failures++;
    }
    return (int32_t)cpu.r0;
}

static int32_t expected_sin_q8(int32_t angle_byte) {
    int32_t q16 = (int32_t)(sin(angle_byte * 2.0 * TEST_PI / 256.0) * 65536.0);
    return q16 >> 8; /* shift aritmetico con signo, igual al real */
}

int main(void) {
    int angles[] = {0,1,2,5,9,10,32,63,64,65,90,100,127,
                    -1,-2,-5,-9,-10,-32,-63,-64,-65,-90,-100,-127,-128};
    size_t i;
    for (i = 0; i < sizeof(angles)/sizeof(angles[0]); i++) {
        int a = angles[i];
        char desc[64];
        snprintf(desc, sizeof(desc), "sin_q8(%d)", a);
        CHECK(desc, sin_q8(a), expected_sin_q8(a));
    }

    if (g_failures == 0) {
        printf("OK: func_080272a8 es seno Q16>>8 (Q8) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
