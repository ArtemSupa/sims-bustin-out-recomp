/* Test funcional de generated/func_08047724.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia (ver docs/HARDWARE.md). Es un
 * wrapper chico: arma tres argumentos (r0, r1, r2) desde su literal
 * pool y llama a `FUN_0804c8c4`.
 *
 * Hallazgo real: `FUN_0804c8c4` (generated/func_0804c8c4.c) es
 * literalmente "bx lr" -- un no-op genuino, sin ningun acceso a memoria
 * ni I/O. Por lo tanto el UNICO comportamiento observable de
 * `FUN_08047724` es que calcula los tres argumentos correctos; la
 * llamada en si no tiene ningun efecto en este build. Se linkea la
 * implementacion REAL de `FUN_0804c8c4` (no un stub) porque ya se
 * confirmo que no hace nada -- no hay riesgo de ejercitar comportamiento
 * no controlado.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08047724(CpuState *cpu);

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
    /* Valores reales del literal pool en ROM:
     *   0x8047734 -> 0x0800B77C
     *   0x8047738 -> 0x03007390
     *   0x804773C -> 0x04000032 (REG_BG3PB) */
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;

    func_08047724(&cpu);

    /* r0 NO se verifica: el epilogo de esta funcion hace "pop {r0}; bx r0"
     * (idiom de retorno de Thumb-1) y pisa el r0 original (0x0800B77C)
     * con la direccion de retorno -- comportamiento correcto, no se
     * puede observar el r0 intermedio desde afuera sin instrumentar. */
    CHECK("r1 = 0x03007390", cpu.r1, 0x03007390u);
    CHECK("r2 = 0x04000032 (REG_BG3PB)", cpu.r2, 0x04000032u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08047724 arma los argumentos correctos para FUN_0804c8c4 (que no hace nada en este build)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
