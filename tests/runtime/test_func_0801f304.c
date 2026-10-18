/* Test funcional de generated/func_0801f304.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Es un trampolin puro de 14
 * bytes: llama a `FUN_0801f314` y despues a `FUN_0801f0e4`, sin
 * argumentos ni logica propia -- se stubean ambas dependencias (ver
 * tests/runtime/stub_func_0801f304_deps.c) para confirmar el orden
 * exacto de llamada.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f304(CpuState *cpu);
extern uint32_t g_0801f304_call_history[];
extern int g_0801f304_call_count;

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
    g_0801f304_call_count = 0;

    func_0801f304(&cpu);

    CHECK("dos llamadas exactas", (uint32_t)g_0801f304_call_count, 2u);
    CHECK("primera: FUN_0801f314", g_0801f304_call_history[0], 0x0801f314u);
    CHECK("segunda: FUN_0801f0e4", g_0801f304_call_history[1], 0x0801f0e4u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0801f304 llama a sus dos dependencias en el orden correcto\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
