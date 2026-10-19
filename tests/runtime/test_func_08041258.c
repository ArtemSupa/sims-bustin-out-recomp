/* Test funcional de generated/func_08041258.c (62 bytes): secuencia
 * fija de 7 llamadas a dependencias sin investigar (stubeadas) con
 * argumentos derivados de memoria real, mas 2 escrituras directas:
 *   FUN_080496f8(1)
 *   FUN_08049968(0x00040080)              (valor literal, no se
 *                                          dereferencia memoria ahi)
 *   FUN_080498e0(2)
 *   FUN_080412e0(*(0x03007360+4))
 *   FUN_080412ec(*(0x03005d90+8))
 *   FUN_08041308(*(0x03005d90+9))
 *   *(0x03007360+5) = 0xff
 *   *(0x03007360+6) = 0
 *   FUN_080412c8(0)
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08041258(CpuState *cpu);

extern int g_08041258_deps_call_count;
extern uint32_t g_08041258_deps_call_history[];
extern uint32_t g_08041258_deps_arg_history[];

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
    cpu.lr = 0x08041300u | 1u;
    cpu.r4 = 0x44444444u;
    cpu.r5 = 0x55555555u;

    mem_write8(0x03007364u, 0xABu);
    mem_write8(0x03005d98u, 0xCDu);
    mem_write8(0x03005d99u, 0xEFu);
    mem_write8(0x03007365u, 0x00u);
    mem_write8(0x03007366u, 0xFFu);

    g_08041258_deps_call_count = 0;

    func_08041258(&cpu);

    CHECK("se llamo a las 7 dependencias", g_08041258_deps_call_count, 7);
    CHECK("1: FUN_080496f8(1)", g_08041258_deps_call_history[0], 0x080496f8u);
    CHECK("1: arg=1", g_08041258_deps_arg_history[0], 1u);
    CHECK("2: FUN_08049968(0x40080)", g_08041258_deps_call_history[1], 0x08049968u);
    CHECK("2: arg=0x40080", g_08041258_deps_arg_history[1], 0x40080u);
    CHECK("3: FUN_080498e0(2)", g_08041258_deps_call_history[2], 0x080498e0u);
    CHECK("3: arg=2", g_08041258_deps_arg_history[2], 2u);
    CHECK("4: FUN_080412e0(*(0x03007364))", g_08041258_deps_call_history[3], 0x080412e0u);
    CHECK("4: arg=0xAB", g_08041258_deps_arg_history[3], 0xABu);
    CHECK("5: FUN_080412ec(*(0x03005d98))", g_08041258_deps_call_history[4], 0x080412ecu);
    CHECK("5: arg=0xCD", g_08041258_deps_arg_history[4], 0xCDu);
    CHECK("6: FUN_08041308(*(0x03005d99))", g_08041258_deps_call_history[5], 0x08041308u);
    CHECK("6: arg=0xEF", g_08041258_deps_arg_history[5], 0xEFu);
    CHECK("7: FUN_080412c8(0)", g_08041258_deps_call_history[6], 0x080412c8u);
    CHECK("7: arg=0", g_08041258_deps_arg_history[6], 0u);

    CHECK("*(0x03007365) = 0xff", mem_read8(0x03007365u), 0xFFu);
    CHECK("*(0x03007366) = 0", mem_read8(0x03007366u), 0u);
    CHECK("r4 restaurado (callee-saved)", cpu.r4, 0x44444444u);
    CHECK("r5 restaurado (callee-saved)", cpu.r5, 0x55555555u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x08041300u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08041258 encadena las 7 llamadas en orden con los argumentos correctos y hace las 2 escrituras directas, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
