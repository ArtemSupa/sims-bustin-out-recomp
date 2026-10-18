/* Test funcional de generated/func_08044fa0.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Llama a `FUN_08044fc0` (42
 * bytes, sin investigar -- se stubea) con `r0=0`, despues pasa
 * `0x400` (`0x80<<3`) a `FUN_08027864` (reusa el stub ya existente de
 * tests/runtime/stub_func_08027864.c) y guarda el retorno en
 * 0x030021F4.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08044fa0(CpuState *cpu);
extern int g_func_08044fc0_call_count;
extern uint32_t g_func_08044fc0_arg_r0;
extern int g_func_08027864_call_count;
extern uint32_t g_func_08027864_arg_r0;
extern uint32_t g_func_08027864_return;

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
    const uint32_t target_addr = 0x030021f4u; /* 0x8044fbc -> 0x030021F4 */

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_func_08044fc0_call_count = 0;
    g_func_08044fc0_arg_r0 = 0xFFFFFFFFu;
    g_func_08027864_call_count = 0;
    g_func_08027864_arg_r0 = 0;
    g_func_08027864_return = 0x55667788u;

    func_08044fa0(&cpu);

    CHECK("FUN_08044fc0 llamado exactamente una vez", (uint32_t)g_func_08044fc0_call_count, 1u);
    CHECK("FUN_08044fc0 recibe r0=0", g_func_08044fc0_arg_r0, 0u);
    CHECK("FUN_08027864 llamado exactamente una vez", (uint32_t)g_func_08027864_call_count, 1u);
    CHECK("FUN_08027864 recibe 0x400 (0x80<<3)", g_func_08027864_arg_r0, 0x400u);
    CHECK("valor de retorno guardado en 0x030021F4", mem_read32(target_addr), 0x55667788u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08044fa0 llama a ambas dependencias con los argumentos correctos\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
