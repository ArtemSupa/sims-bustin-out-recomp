/* Test funcional de generated/func_080119b0.c (24 bytes): wrapper
 * trivial ahora que FUN_080278e4 (calloc real) esta confirmada.
 * `FUN_080119b0(ptr, valor)`:
 *   *(ptr)   = FUN_080278e4(0x200)   (calloc de 512 bytes)
 *   *(ptr+4) = valor                 (pasa el segundo parametro tal cual)
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080119b0(CpuState *cpu);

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
    cpu.lr = 0x08011a00u | 1u;

    const uint32_t P = 0x02001010u;
    mem_write32(0x03001dd0u, 1u); /* contador de pools */
    mem_write32(0x03001dc0u + 0x4u, P); /* entry[0].word1 */
    g_08027b68_call_count = 0;
    g_08027b88_call_count = 0;
    g_08027b68_return_value = 4096u; /* mucho espacio libre, fuerza split */

    const uint32_t dest = 0x02003000u;
    mem_write32(dest + 0x0u, 0xCCCCCCCCu);
    mem_write32(dest + 0x4u, 0xCCCCCCCCu);

    cpu.r0 = dest;
    cpu.r1 = 0xDEADBEEFu;
    func_080119b0(&cpu);

    /* confirma que se pidieron 512 bytes: el "resto" tras el split
     * queda en P + 512 + 0x10 */
    CHECK("FUN_080278e4 pidio 512 bytes (0x80<<2)", g_08027b88_arg_r1_history[0], P + 512u + 0x10u);
    CHECK("*(dest) = retorno del calloc (P+0x10)", mem_read32(dest + 0x0u), P + 0x10u);
    CHECK("*(dest+4) = valor pasado tal cual", mem_read32(dest + 0x4u), 0xDEADBEEFu);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x08011a00u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_080119b0 calloc-ea 512 bytes y guarda (puntero, valor) en el struct destino, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
