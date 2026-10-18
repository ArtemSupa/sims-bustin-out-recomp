/* Test funcional de generated/func_08046eb0.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Llama a 5 funciones en
 * secuencia, todas sin investigar todavia -- se stubean (ver
 * tests/runtime/stub_func_08046eb0_deps.c):
 *   1) *(0x03007388) = 0; llama a FUN_08047084 (sin args relevantes)
 *   2) llama a FUN_08046ef0(r0=0x0807FC1C, r1=1)
 *   3) llama a FUN_08027ab4(r0=0x03002254, r1=0x03002254+0xB0, r2=0xB0)
 *   4) llama a FUN_0801f944(r0=0x08046E51 -- puntero a funcion Thumb,
 *      bit0 puesto, probablemente otro "RegisterCallback")
 *   5) llama a FUN_08046fb0 (sin args relevantes)
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08046eb0(CpuState *cpu);
extern uint32_t g_08046eb0_call_history[];
extern int g_08046eb0_call_count;
extern uint32_t g_08046ef0_arg_r0;
extern uint32_t g_08046ef0_arg_r1;
extern uint32_t g_08027ab4_arg_r0;
extern uint32_t g_08027ab4_arg_r1;
extern uint32_t g_08027ab4_arg_r2;
extern uint32_t g_0801f944_arg_r0;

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
    const uint32_t zeroed_addr = 0x03007388u;

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_08046eb0_call_count = 0;
    mem_write32(zeroed_addr, 0xFFFFFFFFu);

    func_08046eb0(&cpu);

    CHECK("0x03007388 = 0 antes de la primera llamada", mem_read32(zeroed_addr), 0u);

    CHECK("cinco llamadas exactas", (uint32_t)g_08046eb0_call_count, 5u);
    CHECK("1ra: FUN_08047084", g_08046eb0_call_history[0], 0x08047084u);
    CHECK("2da: FUN_08046ef0", g_08046eb0_call_history[1], 0x08046ef0u);
    CHECK("3ra: FUN_08027ab4", g_08046eb0_call_history[2], 0x08027ab4u);
    CHECK("4ta: FUN_0801f944", g_08046eb0_call_history[3], 0x0801f944u);
    CHECK("5ta: FUN_08046fb0", g_08046eb0_call_history[4], 0x08046fb0u);

    CHECK("FUN_08046ef0 recibe r0=0x0807FC1C", g_08046ef0_arg_r0, 0x0807fc1cu);
    CHECK("FUN_08046ef0 recibe r1=1", g_08046ef0_arg_r1, 1u);

    CHECK("FUN_08027ab4 recibe r0=0x03002254", g_08027ab4_arg_r0, 0x03002254u);
    CHECK("FUN_08027ab4 recibe r1=0x03002254+0xB0", g_08027ab4_arg_r1, 0x03002254u + 0xb0u);
    CHECK("FUN_08027ab4 recibe r2=0xB0", g_08027ab4_arg_r2, 0xb0u);

    CHECK("FUN_0801f944 recibe r0=0x08046E51 (puntero a funcion)", g_0801f944_arg_r0, 0x08046e51u);

    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08046eb0 llama a sus 5 dependencias con los argumentos correctos\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
