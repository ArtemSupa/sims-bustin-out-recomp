/* Test funcional de generated/func_080117d4.c: una de las 7+1
 * funciones sin nombrar que llama `FUN_08027cac` (ver
 * docs/HARDWARE.md). Trampolín puro de 14 bytes: llama a
 * `FUN_08011a48` y después a `FUN_08011c18`, sin argumentos ni lógica
 * propia -- se stubean ambas dependencias.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080117d4(CpuState *cpu);
extern uint32_t g_080117d4_call_history[];
extern int g_080117d4_call_count;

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
    g_080117d4_call_count = 0;

    func_080117d4(&cpu);

    CHECK("dos llamadas exactas", (uint32_t)g_080117d4_call_count, 2u);
    CHECK("primera: FUN_08011a48", g_080117d4_call_history[0], 0x08011a48u);
    CHECK("segunda: FUN_08011c18", g_080117d4_call_history[1], 0x08011c18u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_080117d4 llama a sus dos dependencias en el orden correcto\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
