/* Test funcional de generated/func_0800d564.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Apaga la pantalla escribiendo
 * 0 en `REG_DISPCNT` (0x80<<19 = 0x04000000, confirmado por aritmetica
 * del shift, no por literal pool -- es una constante calculada en el
 * propio codigo, no leida de ROM) y despues llama a `FUN_0800d600`
 * (36 bytes, sin investigar -- se stubea) con `r0=0`.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0800d564(CpuState *cpu);
extern int g_func_0800d600_call_count;
extern uint32_t g_func_0800d600_arg_r0;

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
    g_func_0800d600_call_count = 0;
    g_func_0800d600_arg_r0 = 0xFFFFFFFFu;
    mem_write16(0x04000000u, 0x9999u); /* valor inicial arbitrario, para confirmar que lo pisa */

    func_0800d564(&cpu);

    CHECK("REG_DISPCNT (0x04000000) = 0", mem_read16(0x04000000u), 0u);
    CHECK("FUN_0800d600 llamado exactamente una vez", (uint32_t)g_func_0800d600_call_count, 1u);
    CHECK("FUN_0800d600 recibe r0=0", g_func_0800d600_arg_r0, 0u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0800d564 apaga la pantalla y llama a FUN_0800d600 igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
