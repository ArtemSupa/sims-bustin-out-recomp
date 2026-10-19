/* Test funcional de generated/func_0803801c.c (46 bytes): dado
 * (r0=startVal, r1=count, r2=ptr):
 *   FUN_0803804c(startVal, count, ptr)        (sin investigar, stub)
 *   si count==0: salta directo al paso final
 *   si no, repite `count` veces:
 *     FUN_0804ccb0((uint16_t)startVal_i, ptr_i)  (sin investigar, stub)
 *     ptr_i  += 8
 *     startVal_i += 1
 *   al final, siempre: FUN_0803807c()           (REAL, restaura DISPSTAT)
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803801c(CpuState *cpu);

extern int g_0803804c_call_count;
extern uint32_t g_0803804c_arg_r0;
extern uint32_t g_0803804c_arg_r1;
extern uint32_t g_0803804c_arg_r2;
extern int g_0804ccb0_call_count;
extern uint32_t g_0804ccb0_arg_r0_history[];
extern uint32_t g_0804ccb0_arg_r1_history[];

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
    /* Caso 1: count > 0 -- recorre y llama a FUN_0804ccb0 por cada uno */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08038100u | 1u;
        cpu.r4 = 0x44444444u;
        cpu.r5 = 0x55555555u;
        cpu.r6 = 0x66666666u;
        cpu.r0 = 5u;            /* startVal */
        cpu.r1 = 3u;            /* count */
        cpu.r2 = 0x03001000u;   /* ptr */

        g_0803804c_call_count = 0;
        g_0804ccb0_call_count = 0;
        mem_write16(0x03005d80u, 0x2222u);
        mem_write16(0x04000004u, 0u);

        func_0803801c(&cpu);

        CHECK("caso1: FUN_0803804c se llamo 1 vez", g_0803804c_call_count, 1);
        CHECK("caso1: FUN_0803804c recibio (startVal,count,ptr)", g_0803804c_arg_r0, 5u);
        CHECK("caso1: FUN_0803804c arg r1=count", g_0803804c_arg_r1, 3u);
        CHECK("caso1: FUN_0803804c arg r2=ptr", g_0803804c_arg_r2, 0x03001000u);

        CHECK("caso1: FUN_0804ccb0 se llamo 3 veces", g_0804ccb0_call_count, 3);
        CHECK("caso1: 1ra vuelta startVal", g_0804ccb0_arg_r0_history[0], 5u);
        CHECK("caso1: 1ra vuelta ptr", g_0804ccb0_arg_r1_history[0], 0x03001000u);
        CHECK("caso1: 2da vuelta startVal", g_0804ccb0_arg_r0_history[1], 6u);
        CHECK("caso1: 2da vuelta ptr", g_0804ccb0_arg_r1_history[1], 0x03001008u);
        CHECK("caso1: 3ra vuelta startVal", g_0804ccb0_arg_r0_history[2], 7u);
        CHECK("caso1: 3ra vuelta ptr", g_0804ccb0_arg_r1_history[2], 0x03001010u);

        CHECK("caso1: FUN_0803807c real restauro DISPSTAT", mem_read16(0x04000004u), 0x2222u);
        CHECK("caso1: r4 restaurado", cpu.r4, 0x44444444u);
        CHECK("caso1: r5 restaurado", cpu.r5, 0x55555555u);
        CHECK("caso1: r6 restaurado", cpu.r6, 0x66666666u);
        CHECK("caso1: pc = lr sin bit de Thumb", cpu.pc, 0x08038100u);
        CHECK("caso1: sp restaurado", cpu.sp, 0x03007f00u);
    }

    /* Caso 2: count == 0 -- no debe llamar a FUN_0804ccb0 */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08038100u | 1u;
        cpu.r0 = 9u;
        cpu.r1 = 0u; /* count = 0 */
        cpu.r2 = 0x03001000u;

        g_0803804c_call_count = 0;
        g_0804ccb0_call_count = 0;
        mem_write16(0x03005d80u, 0x3333u);
        mem_write16(0x04000004u, 0u);

        func_0803801c(&cpu);

        CHECK("caso2: FUN_0803804c se llamo 1 vez igual", g_0803804c_call_count, 1);
        CHECK("caso2: FUN_0804ccb0 NO se llamo (count=0)", g_0804ccb0_call_count, 0);
        CHECK("caso2: FUN_0803807c real restauro DISPSTAT", mem_read16(0x04000004u), 0x3333u);
    }

    if (g_failures == 0) {
        printf("OK: func_0803801c itera count veces llamando a FUN_0804ccb0 y siempre cierra con FUN_0803807c real, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
