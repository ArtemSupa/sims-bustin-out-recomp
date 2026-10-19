/* Test funcional de generated/func_0804cd2c.c: hasta ahora solo
 * stubeada (como "paso del tween") para probar `FUN_0800d17c`, sin
 * leer su cuerpo. Investigada aqui de punta a punta.
 *
 * **Hallazgo real: es la rutina de DIVISION ENTERA CON SIGNO del
 * runtime del compilador (`r0=dividendo`, `r1=divisor`, retorna el
 * cociente) -- el ARM7TDMI de la GBA no tiene instruccion de
 * division en hardware, asi que el compilador linkea esta rutina de
 * software (division binaria larga, clasica: alinea el divisor
 * desplazandolo a la izquierda, resta-y-desplaza, acumula el
 * cociente bit a bit).**
 *
 *   - Si `divisor == 0`: llama a `FUN_0804cdc0` -- que resulto ser
 *     un no-op REAL de 2 bytes (`bx lr`, igual que `FUN_0804c8c4`/
 *     `FUN_0804c8ec` ya confirmados esta sesion) -- y retorna `0`
 *     (no hay crash/trap real en este build, solo un cociente de
 *     "seguridad" de 0).
 *   - Si no: calcula el signo del resultado con el XOR de los dos
 *     signos ANTES de tomar valores absolutos (idiom clasico de
 *     division con signo), divide los valores absolutos con el
 *     algoritmo de division larga, y aplica el signo al final
 *     (truncamiento hacia CERO, no hacia -infinito -- igual que la
 *     division con signo de C).
 *
 * Esto confirma que es la funcion real detras del "paso del tween"
 * de `FUN_0800d17c`: `distancia_restante / frames_restantes`, un uso
 * tipico de division entera.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0804cd2c(CpuState *cpu);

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

static int32_t run_div(int32_t dividend, int32_t divisor) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.r0 = (uint32_t)dividend;
    cpu.r1 = (uint32_t)divisor;
    func_0804cd2c(&cpu);
    if (cpu.sp != 0x03007f00u) {
        printf("FAIL: sp no quedo restaurado tras dividir %d/%d (sp=0x%08X)\n",
               dividend, divisor, cpu.sp);
        g_failures++;
    }
    return (int32_t)cpu.r0;
}

int main(void) {
    CHECK("17 / 5 = 3 (pos/pos)", run_div(17, 5), 3);
    CHECK("-17 / 5 = -3 (trunca hacia cero, no floor)", run_div(-17, 5), -3);
    CHECK("17 / -5 = -3", run_div(17, -5), -3);
    CHECK("-17 / -5 = 3 (dos negativos se cancelan)", run_div(-17, -5), 3);
    CHECK("20 / 5 = 4 (division exacta)", run_div(20, 5), 4);
    CHECK("3 / 5 = 0 (divisor > dividendo, camino rapido)", run_div(3, 5), 0);
    CHECK("-3 / 5 = 0 (idem, con signo)", run_div(-3, 5), 0);
    CHECK("0 / 5 = 0", run_div(0, 5), 0);
    CHECK("123456 / 17 = 7262 (numeros grandes)", run_div(123456, 17), 7262);
    CHECK("-123456 / 17 = -7262", run_div(-123456, 17), -7262);

    /* Division por cero: llama al no-op FUN_0804cdc0 y retorna 0. */
    CHECK("5 / 0 = 0 (division por cero, no crashea)", run_div(5, 0), 0);
    CHECK("-5 / 0 = 0", run_div(-5, 0), 0);

    if (g_failures == 0) {
        printf("OK: func_0804cd2c es la rutina de division entera con signo del runtime, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
