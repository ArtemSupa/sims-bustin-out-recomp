/* Test funcional de generated/func_080458b8.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Bucle que llama a
 * `FUN_080458d0` (40 bytes, sin investigar -- se stubea) con un indice
 * `r0` que va de 0 a 3 -- OJO: son 4 vueltas, no 3 (la condicion del
 * p-code es "r4 <= 3" vía el patron unsigned-less-or-equal, LS en ARM,
 * no "r4 < 3"; se verifico leyendo el p-code exacto en vez de asumir
 * la cuenta mas obvia).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080458b8(CpuState *cpu);
extern uint32_t g_080458d0_arg_history[];
extern int g_080458d0_call_count;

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
    g_080458d0_call_count = 0;

    func_080458b8(&cpu);

    CHECK("cuatro vueltas exactas (r4 <= 3, no r4 < 3)", (uint32_t)g_080458d0_call_count, 4u);
    CHECK("vuelta 1: r0=0", g_080458d0_arg_history[0], 0u);
    CHECK("vuelta 2: r0=1", g_080458d0_arg_history[1], 1u);
    CHECK("vuelta 3: r0=2", g_080458d0_arg_history[2], 2u);
    CHECK("vuelta 4: r0=3", g_080458d0_arg_history[3], 3u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_080458b8 llama a FUN_080458d0 con los 4 indices correctos\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
