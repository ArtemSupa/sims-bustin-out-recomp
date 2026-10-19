/* Test funcional de generated/func_0802725c.c: dependencia de
 * FUN_0800d4f0 y de FUN_080272bc, hasta ahora sin investigar.
 *
 * **Hallazgo real: es la tabla de COSENO en punto fijo Q16**, misma
 * convencion de angulo-byte (-128..127 = circulo completo en 256
 * pasos) que FUN_08027218 (seno). Retorna
 * `trunc(cos(angulo * 2*pi/256) * 65536)`, truncado hacia cero.
 * Confirmado empiricamente contra la formula de referencia para 26
 * angulos, incluyendo los casos exactos cos(0)=1 (65536) y
 * cos(180 grados = byte -128)=-1 (-65536), y la simetria par
 * cos(-x)=cos(x).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include "cpu.h"
#include "bus.h"

#define TEST_PI 3.14159265358979323846

extern void func_0802725c(CpuState *cpu);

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

static int32_t cos_table(int32_t angle_byte) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.r0 = (uint32_t)angle_byte;
    func_0802725c(&cpu);
    if (cpu.sp != 0x03007f00u) {
        printf("FAIL: sp no restaurado para angulo %d\n", angle_byte);
        g_failures++;
    }
    return (int32_t)cpu.r0;
}

static int32_t expected_cos_q16(int32_t angle_byte) {
    double exact = cos(angle_byte * 2.0 * TEST_PI / 256.0) * 65536.0;
    return (int32_t)exact;
}

int main(void) {
    int angles[] = {0,1,2,5,9,10,32,63,64,65,90,100,127,
                    -1,-2,-5,-9,-10,-32,-63,-64,-65,-90,-100,-127,-128};
    size_t i;
    for (i = 0; i < sizeof(angles)/sizeof(angles[0]); i++) {
        int a = angles[i];
        char desc[64];
        snprintf(desc, sizeof(desc), "cos_q16(%d)", a);
        CHECK(desc, cos_table(a), expected_cos_q16(a));
    }

    if (g_failures == 0) {
        printf("OK: func_0802725c es la tabla de coseno Q16 (truncado hacia cero) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
