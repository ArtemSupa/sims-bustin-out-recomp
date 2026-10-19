/* Test funcional de generated/func_08027218.c: dependencia de
 * FUN_0800d4f0 y de FUN_080272a8, hasta ahora sin investigar.
 *
 * **Hallazgo real: es la tabla de SENO en punto fijo Q16 del motor
 * de animacion.** Recibe un "angulo" como BYTE con signo (-128..127
 * representando un circulo completo en 256 pasos, convencion clasica
 * de GBA) y retorna `trunc(sin(angulo * 2*pi/256) * 65536)` --
 * truncado hacia CERO (no floor), confirmado empiricamente probando
 * la funcion real contra la formula de referencia para 26 angulos
 * (incluye los 4 "cuadrantes": 0, 1..63, 64 exacto, 65..127, y sus
 * negativos) -- las 26 coincidencias exactas confirman la formula,
 * no es una aproximacion.
 *
 * Internamente usa una tabla real de 32-bit en ROM (`0x8057860`,
 * confirmado via Python) con plegado de cuadrante (offset -128 +
 * negacion del resultado para el semicirculo "negativo") -- se
 * verifica el resultado final, no la mecanica interna del plegado.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include "cpu.h"
#include "bus.h"

#define TEST_PI 3.14159265358979323846

extern void func_08027218(CpuState *cpu);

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

static int32_t sin_table(int32_t angle_byte) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.r0 = (uint32_t)angle_byte;
    func_08027218(&cpu);
    if (cpu.sp != 0x03007f00u) {
        printf("FAIL: sp no restaurado para angulo %d\n", angle_byte);
        g_failures++;
    }
    return (int32_t)cpu.r0;
}

static int32_t expected_sin_q16(int32_t angle_byte) {
    double exact = sin(angle_byte * 2.0 * TEST_PI / 256.0) * 65536.0;
    return (int32_t)exact; /* el cast de C trunca hacia cero */
}

int main(void) {
    int angles[] = {0,1,2,5,9,10,32,63,64,65,90,100,127,
                    -1,-2,-5,-9,-10,-32,-63,-64,-65,-90,-100,-127,-128};
    size_t i;
    for (i = 0; i < sizeof(angles)/sizeof(angles[0]); i++) {
        int a = angles[i];
        char desc[64];
        snprintf(desc, sizeof(desc), "sin_q16(%d)", a);
        CHECK(desc, sin_table(a), expected_sin_q16(a));
    }

    if (g_failures == 0) {
        printf("OK: func_08027218 es la tabla de seno Q16 (truncado hacia cero) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
