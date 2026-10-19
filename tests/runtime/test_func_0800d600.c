/* Test funcional de generated/func_0800d600.c (36 bytes): trunca su
 * parametro r0 a 16 bits (idiom LSL#16+LSR#16 para zero-extend), llama
 * a la FUN_0800dda4 real (que a su vez llama 4x a FUN_0800ddcc, aqui
 * stubeada), y despues completa la cabecera de estructura en
 * 0x03002ef0 que esa funcion ya inicializo:
 *   *(0x03002ef0)       (word)     |= 2   (sigue siendo 2)
 *   *(0x03002ef0 + 0x4) (halfword) |= (param & 0xFFFF) | 0x40
 * r4 es callee-saved.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0800d600(CpuState *cpu);

extern int g_0800ddcc_call_count;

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
    cpu.lr = 0x0800d564u | 1u;
    cpu.r4 = 0x33333333u;
    cpu.r0 = 0xABCD1234u; /* lower16 = 0x1234, bit0x40 NO esta puesto */

    g_0800ddcc_call_count = 0;
    mem_write32(0x03002ef0u, 0xFFFFFFFFu);

    func_0800d600(&cpu);

    CHECK("FUN_0800dda4 (real) llamo 4x a FUN_0800ddcc", g_0800ddcc_call_count, 4);
    CHECK("*(0x03002ef0) = 2", mem_read32(0x03002ef0u), 2u);
    CHECK("*(0x03002ef0+4) halfword = (0x1234 | 0x40) = 0x1274",
          mem_read16(0x03002ef4u), 0x1274u);
    CHECK("r4 restaurado (callee-saved)", cpu.r4, 0x33333333u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x0800d564u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0800d600 completa la cabecera 0x03002ef0 tras llamar a la FUN_0800dda4 real, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
