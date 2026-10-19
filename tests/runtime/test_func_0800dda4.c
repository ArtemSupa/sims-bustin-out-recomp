/* Test funcional de generated/func_0800dda4.c (34 bytes): llama a
 * FUN_0800ddcc 4 veces (r0=0,1,2,3 -- patron "LS" de loop, limite 3
 * compila a 4 iteraciones) ignorando su propio parametro r0 de entrada,
 * y despues inicializa la cabecera de una estructura en 0x03002ef0:
 *   *(0x03002ef0)       (word) = 2
 *   *(0x03002ef0 + 0x4) (halfword) = 0
 * r4 es callee-saved. Esta misma direccion (0x03002ef0) es la que
 * FUN_0800d600 vuelve a tocar con operaciones OR despues de llamar a
 * esta funcion -- confirma que ambas comparten la misma cabecera de
 * estructura.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0800dda4(CpuState *cpu);

extern int g_0800ddcc_call_count;
extern uint32_t g_0800ddcc_arg_history[];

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
    cpu.lr = 0x0800d700u | 1u;
    cpu.r4 = 0x55555555u;
    cpu.r0 = 0xDEADBEEFu; /* ignorado por la funcion */

    g_0800ddcc_call_count = 0;

    mem_write32(0x03002ef0u, 0xFFFFFFFFu);

    func_0800dda4(&cpu);

    CHECK("FUN_0800ddcc se llamo 4 veces", g_0800ddcc_call_count, 4);
    CHECK("1ra llamada r0=0", g_0800ddcc_arg_history[0], 0u);
    CHECK("2da llamada r0=1", g_0800ddcc_arg_history[1], 1u);
    CHECK("3ra llamada r0=2", g_0800ddcc_arg_history[2], 2u);
    CHECK("4ta llamada r0=3", g_0800ddcc_arg_history[3], 3u);
    CHECK("*(0x03002ef0) = 2", mem_read32(0x03002ef0u), 2u);
    CHECK("*(0x03002ef0+4) halfword = 0", mem_read16(0x03002ef4u), 0u);
    CHECK("r4 restaurado (callee-saved)", cpu.r4, 0x55555555u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x0800d700u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0800dda4 llama 4x a FUN_0800ddcc e inicializa la cabecera en 0x03002ef0, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
