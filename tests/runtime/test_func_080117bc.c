/* Test funcional de generated/func_080117bc.c (20 bytes): trampolin
 * puro -- llama a `FUN_08011a20` y `FUN_08011bd0` (ambas
 * confirmadas) en secuencia, y despues limpia `0x03003160`. Probado
 * con las REALES (no stubs), confirmando el efecto combinado.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080117bc(CpuState *cpu);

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
    mem_write32(0x03003160u, 0xDEADBEEFu);
    mem_write32(0x03003164u, 0xDEADBEEFu);
    mem_write32(0x03003350u, 0xDEADBEEFu);
    mem_write32(0x030032F0u, 0xAAAAAAAAu);
    mem_write32(0x03003170u, 0xAAAAAAAAu);

    func_080117bc(&cpu);

    CHECK("0x03003160 limpiado (el propio)", mem_read32(0x03003160u), 0u);
    CHECK("0x03003164 limpiado (via func_08011a20)", mem_read32(0x03003164u), 0u);
    CHECK("0x03003350 limpiado (via func_08011bd0)", mem_read32(0x03003350u), 0u);
    CHECK("entrada[0] de 0x030032F0 limpia (via func_08011a20)", mem_read32(0x030032F0u), 0u);
    CHECK("entrada[0] de 0x03003170 limpia (via func_08011bd0)", mem_read32(0x03003170u), 0u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_080117bc encadena func_08011a20+func_08011bd0 y limpia su propio slot, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
