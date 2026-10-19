/* Test funcional de generated/func_0804ccf0.c (2 bytes): "bx r0" puro --
 * el trampolin generico de despacho indirecto que aparece como destino
 * por defecto en varios handlers (VCount/HBlank, etc.) cuando todavia
 * no se identifica el callback real. Pone TB segun el bit0 de r0 y
 * salta via dispatch_call(cpu, r0 & ~1).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "dispatch.h"

extern void func_0804ccf0(CpuState *cpu);

extern uint32_t g_last_dispatch_target;
extern int g_dispatch_call_count;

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
    cpu.r0 = 0x0801fab1u; /* con bit de Thumb puesto */

    g_dispatch_call_count = 0;
    g_last_dispatch_target = 0;

    func_0804ccf0(&cpu);

    CHECK("dispatch_call() se llamo exactamente 1 vez", g_dispatch_call_count, 1);
    CHECK("destino = r0 sin bit de Thumb", g_last_dispatch_target, 0x0801fab0u);
    CHECK("TB = 1 (bit0 de r0 estaba puesto)", cpu.TB, 1u);
    CHECK("pc = r0 sin bit de Thumb", cpu.pc, 0x0801fab0u);

    if (g_failures == 0) {
        printf("OK: func_0804ccf0 es un trampolin bx-r0 puro que despacha via dispatch_call, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
