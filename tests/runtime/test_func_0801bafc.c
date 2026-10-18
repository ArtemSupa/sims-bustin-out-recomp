/* Test funcional de generated/func_0801bafc.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Trampolin puro de 22 bytes:
 * llama a 4 funciones en secuencia fija, sin argumentos ni logica
 * propia -- se stubean las 4 (ver tests/runtime/
 * stub_func_0801bafc_deps.c) para confirmar el orden exacto.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801bafc(CpuState *cpu);
extern uint32_t g_0801bafc_call_history[];
extern int g_0801bafc_call_count;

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
    g_0801bafc_call_count = 0;

    func_0801bafc(&cpu);

    CHECK("cuatro llamadas exactas", (uint32_t)g_0801bafc_call_count, 4u);
    CHECK("1ra: FUN_0802c6b0", g_0801bafc_call_history[0], 0x0802c6b0u);
    CHECK("2da: FUN_0802ead8", g_0801bafc_call_history[1], 0x0802ead8u);
    CHECK("3ra: FUN_0803c58c", g_0801bafc_call_history[2], 0x0803c58cu);
    CHECK("4ta: FUN_0803bfc4", g_0801bafc_call_history[3], 0x0803bfc4u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0801bafc llama a sus 4 dependencias en el orden correcto\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
