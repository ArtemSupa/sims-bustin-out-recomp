/* Test funcional de generated/func_0802ead8.c (42 bytes): combina dos
 * dependencias sin investigar (stubeadas) y limpia una tercera area:
 *   *(0x03001e30) = FUN_080278e4(0x8000)
 *   *(0x03001e34) = FUN_08024d18(r1=0x80, r2=0x100)   -- r0 NO se
 *     reasigna antes de esta llamada, asi que al llamador le queda el
 *     valor de retorno de la llamada anterior a FUN_080278e4 (no es un
 *     argumento real, es una reutilizacion de registro del pcode).
 *   *(0x03005868)     = 0
 *   *(0x03005868+0x4) = 0
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0802ead8(CpuState *cpu);

extern int g_080278e4_call_count;
extern uint32_t g_080278e4_arg_r0;
extern uint32_t g_080278e4_return_value;
extern int g_08024d18_call_count;
extern uint32_t g_08024d18_arg_r1;
extern uint32_t g_08024d18_arg_r2;
extern uint32_t g_08024d18_return_value;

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
    cpu.lr = 0x0802eb10u | 1u;
    cpu.r4 = 0x66666666u;

    g_080278e4_call_count = 0;
    g_08024d18_call_count = 0;
    g_080278e4_return_value = 0x11223344u;
    g_08024d18_return_value = 0x55667788u;

    mem_write32(0x03005868u, 0xFFFFFFFFu);
    mem_write32(0x0300586Cu, 0xFFFFFFFFu);

    func_0802ead8(&cpu);

    CHECK("FUN_080278e4 se llamo 1 vez", g_080278e4_call_count, 1);
    CHECK("FUN_080278e4 recibio r0=0x8000", g_080278e4_arg_r0, 0x8000u);
    CHECK("*(0x03001e30) = retorno de FUN_080278e4", mem_read32(0x03001e30u), 0x11223344u);

    CHECK("FUN_08024d18 se llamo 1 vez", g_08024d18_call_count, 1);
    CHECK("FUN_08024d18 recibio r1=0x80", g_08024d18_arg_r1, 0x80u);
    CHECK("FUN_08024d18 recibio r2=0x100", g_08024d18_arg_r2, 0x100u);
    CHECK("*(0x03001e34) = retorno de FUN_08024d18", mem_read32(0x03001e34u), 0x55667788u);

    CHECK("*(0x03005868) = 0", mem_read32(0x03005868u), 0u);
    CHECK("*(0x03005868+4) = 0", mem_read32(0x0300586Cu), 0u);
    CHECK("r4 restaurado", cpu.r4, 0x66666666u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x0802eb10u);

    if (g_failures == 0) {
        printf("OK: func_0802ead8 guarda los retornos de sus 2 dependencias y limpia 0x03005868, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
