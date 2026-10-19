/* Test funcional de generated/func_0803c58c.c (8 bytes): escribe 0 en
 * *(0x03002170). Funcion trivial, sin llamadas, no guarda `lr` (hoja
 * real, retorna via `lr` directo).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803c58c(CpuState *cpu);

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
    cpu.lr = 0x08099999u | 1u;
    mem_write32(0x03002170u, 0xDEADBEEFu);

    func_0803c58c(&cpu);

    CHECK("*(0x03002170) = 0", mem_read32(0x03002170u), 0u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x08099998u);

    if (g_failures == 0) {
        printf("OK: func_0803c58c limpia 0x03002170, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
