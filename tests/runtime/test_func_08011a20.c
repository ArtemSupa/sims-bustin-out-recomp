/* Test funcional de generated/func_08011a20.c (32 bytes): limpia un
 * word suelto en `0x03003164`, y despues recorre un array de 12
 * entradas de 8 bytes cada una (base `0x030032F0`) llamando a
 * `FUN_0801178c` (memset de 8 bytes, confirmada) sobre cada una --
 * 12 vueltas (mismo gotcha "LS" de ARM: limite `0xb`=11, pero
 * "menor-o-igual" -> 12 iteraciones, indices 0..11).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08011a20(CpuState *cpu);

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
    uint32_t i;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(0x03003164u, 0xDEADBEEFu);
    for (i = 0; i < 12u; i++) {
        mem_write32(0x030032F0u + i * 8u + 0u, 0xAAAAAAAAu);
        mem_write32(0x030032F0u + i * 8u + 4u, 0xAAAAAAAAu);
    }
    mem_write32(0x030032F0u + 12u * 8u, 0xBBBBBBBBu); /* guarda, no debe tocarse */

    func_08011a20(&cpu);

    CHECK("0x03003164 limpiado", mem_read32(0x03003164u), 0u);
    for (i = 0; i < 12u; i++) {
        char desc[48];
        snprintf(desc, sizeof(desc), "entrada[%u] limpia", i);
        CHECK(desc, mem_read32(0x030032F0u + i * 8u + 0u), 0u);
        CHECK(desc, mem_read32(0x030032F0u + i * 8u + 4u), 0u);
    }
    CHECK("guarda despues de la entrada 11 intacta", mem_read32(0x030032F0u + 12u * 8u), 0xBBBBBBBBu);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08011a20 limpia 12 entradas de 8 bytes (y un word suelto), igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
