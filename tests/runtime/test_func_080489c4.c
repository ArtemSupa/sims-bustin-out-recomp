/* Test funcional de generated/func_080489c4.c: una de las 7+1
 * funciones sin nombrar que llama `FUN_08027cac`. Loop que llama a
 * `FUN_08048a58` (148 bytes, sin investigar -- se stubea) con
 * `r0=0` y despues `r0=1` -- 2 vueltas (limite de comparación `1`
 * da `limite+1` iteraciones, mismo patrón "LS" de ARM visto varias
 * veces en esta sesión).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080489c4(CpuState *cpu);
extern uint32_t g_08048a58_arg_history[];
extern int g_08048a58_call_count;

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
    g_08048a58_call_count = 0;

    func_080489c4(&cpu);

    CHECK("dos vueltas exactas", (uint32_t)g_08048a58_call_count, 2u);
    CHECK("vuelta 1: r0=0", g_08048a58_arg_history[0], 0u);
    CHECK("vuelta 2: r0=1", g_08048a58_arg_history[1], 1u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_080489c4 llama a FUN_08048a58 con los 2 indices correctos\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
