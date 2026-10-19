/* Test funcional de generated/func_08026908.c (24 bytes): wrapper
 * trivial ahora que FUN_080278e4 (calloc real) esta confirmada. Sin
 * parametros:
 *   *(0x03004320 + 0xc) = FUN_080278e4(0x200)  (calloc de 512 bytes)
 *   *(0x03004334)       = 50                    (constante fija)
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08026908(CpuState *cpu);

extern int g_08027b68_call_count;
extern uint32_t g_08027b68_return_value;
extern int g_08027b88_call_count;
extern uint32_t g_08027b88_arg_r1_history[];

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
    cpu.lr = 0x08026a00u | 1u;

    const uint32_t P = 0x02001010u;
    mem_write32(0x03001dd0u, 1u);
    mem_write32(0x03001dc0u + 0x4u, P);
    g_08027b68_call_count = 0;
    g_08027b88_call_count = 0;
    g_08027b68_return_value = 4096u;

    mem_write32(0x03004320u + 0xCu, 0xCCCCCCCCu);
    mem_write32(0x03004334u, 0xCCCCCCCCu);

    func_08026908(&cpu);

    CHECK("FUN_080278e4 pidio 512 bytes (0x80<<2)", g_08027b88_arg_r1_history[0], P + 512u + 0x10u);
    CHECK("*(0x03004320+0xc) = retorno del calloc", mem_read32(0x03004320u + 0xCu), P + 0x10u);
    CHECK("*(0x03004334) = 50 (0x32)", mem_read32(0x03004334u), 50u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x08026a00u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08026908 calloc-ea 512 bytes y fija una constante en otro global, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
