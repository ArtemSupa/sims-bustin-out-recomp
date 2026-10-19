/* Test funcional de generated/func_0801f314.c (20 bytes): limpia 4
 * words de 16 bits (8 bytes) empezando en `0x03004258` -- la MISMA
 * direccion del flag "pad deshabilitado" ya confirmado en
 * `FUN_0801f168` -- hasta `0x0300425E` inclusive. Sin llamadas.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f314(CpuState *cpu);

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
    mem_write16(0x03004256u, 0xAAAAu); /* guarda ANTES, no debe tocarse */
    mem_write16(0x03004258u, 0x1111u);
    mem_write16(0x0300425Au, 0x2222u);
    mem_write16(0x0300425Cu, 0x3333u);
    mem_write16(0x0300425Eu, 0x4444u);
    mem_write16(0x03004260u, 0xBBBBu); /* guarda DESPUES, no debe tocarse */

    func_0801f314(&cpu);

    CHECK("0x03004258 limpio", mem_read16(0x03004258u), 0u);
    CHECK("0x0300425A limpio", mem_read16(0x0300425Au), 0u);
    CHECK("0x0300425C limpio", mem_read16(0x0300425Cu), 0u);
    CHECK("0x0300425E limpio", mem_read16(0x0300425Eu), 0u);
    CHECK("guarda antes intacta", mem_read16(0x03004256u), 0xAAAAu);
    CHECK("guarda despues intacta", mem_read16(0x03004260u), 0xBBBBu);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0801f314 limpia 4 words desde 0x03004258, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
