/* Test funcional de generated/func_080116b4.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Toca directo PALRAM (BG en
 * 0x05000000, OBJ en 0x05000200 -- confirmado por aritmetica de shift
 * en el propio codigo, `0xA0<<19`), consistente con una inicializacion
 * de paleta. Llama a 3 funciones sin investigar todavia (se stubean,
 * ver tests/runtime/stub_func_080116b4_deps.c):
 *   1) *(0x030018E0) = 0xFFFFFEFF (truncado a 16 bits: 0xFEFF)
 *   2) llama a FUN_0801155c(r0=0x100)
 *   3) llama a FUN_080119b0(r0=0x030018D0, r1=0x05000000 -- PALRAM BG)
 *   4) llama a FUN_080119b0(r0=0x030018D8, r1=0x05000200 -- PALRAM OBJ)
 *   5) llama a FUN_080117bc
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080116b4(CpuState *cpu);
extern uint32_t g_080116b4_call_history[];
extern int g_080116b4_call_count;
extern uint32_t g_0801155c_arg_r0;
extern uint32_t g_080119b0_arg_r0_history[];
extern uint32_t g_080119b0_arg_r1_history[];
extern int g_080119b0_call_count;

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
    g_080116b4_call_count = 0;
    g_080119b0_call_count = 0;

    func_080116b4(&cpu);

    CHECK("0x030018E0 = 0xFEFF (0xFFFFFEFF truncado a 16 bits)", mem_read16(0x030018e0u), 0xfeffu);

    CHECK("cuatro llamadas exactas", (uint32_t)g_080116b4_call_count, 4u);
    CHECK("1ra: FUN_0801155c", g_080116b4_call_history[0], 0x0801155cu);
    CHECK("FUN_0801155c recibe r0=0x100", g_0801155c_arg_r0, 0x100u);
    CHECK("2da: FUN_080119b0", g_080116b4_call_history[1], 0x080119b0u);
    CHECK("3ra: FUN_080119b0", g_080116b4_call_history[2], 0x080119b0u);
    CHECK("4ta: FUN_080117bc", g_080116b4_call_history[3], 0x080117bcu);

    CHECK("FUN_080119b0 llamado 2 veces", (uint32_t)g_080119b0_call_count, 2u);
    CHECK("1ra llamada: r0=0x030018D0", g_080119b0_arg_r0_history[0], 0x030018d0u);
    CHECK("1ra llamada: r1=0x05000000 (PALRAM BG)", g_080119b0_arg_r1_history[0], 0x05000000u);
    CHECK("2da llamada: r0=0x030018D8 (+8)", g_080119b0_arg_r0_history[1], 0x030018d8u);
    CHECK("2da llamada: r1=0x05000200 (PALRAM OBJ)", g_080119b0_arg_r1_history[1], 0x05000200u);

    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_080116b4 inicializa la paleta y llama a sus dependencias con los argumentos correctos\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
