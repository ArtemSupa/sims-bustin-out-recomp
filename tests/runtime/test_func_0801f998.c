/* Test funcional de generated/func_0801f998.c (26 bytes):
 * **Hallazgo real: es `SetVCountIRQ(linea)` del SDK de AGB.**
 * `REG_IE |= 0x4` (habilita la IRQ de VCount -- bit2 de IE, GBATEK);
 * `REG_DISPSTAT = (REG_DISPSTAT | 0x20) | (linea << 8)` (bit0x20 =
 * habilita VCount-match IRQ; el byte alto de DISPSTAT fija la linea
 * de disparo). Esta era la candidata que una sesion anterior
 * "descarto" para la tabla de 13 slots de IRQ (no calzaba ahi) --
 * ahora se confirma que es el SETTER de la linea de disparo, no un
 * handler. Sin llamadas.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f998(CpuState *cpu);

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
    mem_write16(0x04000200u, 0x11u); /* REG_IE: VBlank+Timer1 ya habilitados */
    mem_write16(0x04000004u, 0x08u); /* REG_DISPSTAT: bit de IRQ de VBlank ya puesto */
    cpu.r0 = 0x50u; /* linea de disparo = 0x50 (80) */

    func_0801f998(&cpu);

    CHECK("REG_IE |= 0x4 (VCount)", mem_read16(0x04000200u), 0x15u);
    CHECK("REG_DISPSTAT = bits previos | 0x20 | (0x50<<8)",
          mem_read16(0x04000004u), 0x08u | 0x20u | (0x50u << 8));
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0801f998 es SetVCountIRQ(linea), igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
