/* Test funcional de generated/func_080272d0.c: la otra dependencia
 * de las sub-ramas de FUN_0800d17c, sin investigar hasta ahora.
 *
 * **Hallazgo real: multiplicacion de punto fijo Q8 con signo.**
 * Recibe dos valores de 16 bits con signo (`r0`, `r1`), los
 * multiplica (producto de 32 bits) y divide el resultado por 256
 * CON TRUNCAMIENTO HACIA CERO (no floor) -- usa el truco clasico de
 * sumar `0xFF` al producto ANTES del shift aritmetico solo cuando el
 * producto es negativo, lo que convierte un shift aritmetico (floor)
 * en una division truncada hacia cero. Confirmado empiricamente:
 * -100*100/256 trunca a -39 (no -40, que seria floor).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080272d0(CpuState *cpu);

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

static int32_t q8_mul(int32_t a, int32_t b) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.r0 = (uint32_t)a;
    cpu.r1 = (uint32_t)b;
    func_080272d0(&cpu);
    if (cpu.sp != 0x03007f00u) {
        printf("FAIL: sp no restaurado para %d*%d\n", a, b);
        g_failures++;
    }
    return (int32_t)cpu.r0;
}

static int32_t expected_q8_mul(int16_t a, int16_t b) {
    /* la division entera de C trunca hacia cero, igual que el real */
    return ((int32_t)a * (int32_t)b) / 256;
}

int main(void) {
    CHECK("256*256 = 256 (division exacta)", q8_mul(256,256), expected_q8_mul(256,256));
    CHECK("256*128 = 128", q8_mul(256,128), expected_q8_mul(256,128));
    CHECK("-256*128 = -128", q8_mul(-256,128), expected_q8_mul(-256,128));
    CHECK("256*-128 = -128", q8_mul(256,-128), expected_q8_mul(256,-128));
    CHECK("-256*-128 = 128 (dos negativos)", q8_mul(-256,-128), expected_q8_mul(-256,-128));
    CHECK("100*100 trunca hacia cero (39, no 39.06)", q8_mul(100,100), expected_q8_mul(100,100));
    CHECK("-100*100 trunca hacia cero (-39, NO -40=floor)", q8_mul(-100,100), expected_q8_mul(-100,100));
    CHECK("100*-100 trunca hacia cero (-39)", q8_mul(100,-100), expected_q8_mul(100,-100));
    CHECK("-100*-100 trunca hacia cero (39)", q8_mul(-100,-100), expected_q8_mul(-100,-100));
    CHECK("7*9 trunca a 0 (0.246)", q8_mul(7,9), expected_q8_mul(7,9));
    CHECK("-7*9 trunca a 0, NO -1=floor", q8_mul(-7,9), expected_q8_mul(-7,9));
    CHECK("0*500 = 0", q8_mul(0,500), expected_q8_mul(0,500));

    if (g_failures == 0) {
        printf("OK: func_080272d0 es multiplicacion Q8 con signo, truncada hacia cero, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
