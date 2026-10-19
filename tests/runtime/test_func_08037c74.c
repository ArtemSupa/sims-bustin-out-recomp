/* Test funcional de generated/func_08037c74.c (20 bytes):
 * `memset(*(0x03005D90+0x10), 0, 0x7F8)` via `FUN_08027a48`
 * (confirmada) -- limpia un buffer de 2040 bytes cuya direccion se
 * lee de un puntero ya conocido de sesiones anteriores
 * (`0x03005D90`, usado por `FUN_08037c0c`/`FUN_08037b90`).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08037c74(CpuState *cpu);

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
    const uint32_t buf = 0x03005000u;
    uint32_t i;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(0x03005D90u + 0x10u, buf); /* *(0x03005D90+0x10) = puntero al buffer */
    for (i = 0; i < 0x7F8u; i++) {
        mem_write8(buf + i, 0xAAu);
    }
    mem_write8(buf - 1u, 0xBBu);     /* guarda antes */
    mem_write8(buf + 0x7F8u, 0xCCu); /* guarda despues */

    func_08037c74(&cpu);

    CHECK("primer byte limpio", mem_read8(buf), 0u);
    CHECK("ultimo byte (buf+0x7F7) limpio", mem_read8(buf + 0x7F7u), 0u);
    CHECK("guarda antes intacta", mem_read8(buf - 1u), 0xBBu);
    CHECK("guarda despues intacta", mem_read8(buf + 0x7F8u), 0xCCu);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08037c74 limpia el buffer de 2040 bytes en *(0x03005D90+0x10), igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
