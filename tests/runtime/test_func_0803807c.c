/* Test funcional de generated/func_0803807c.c (10 bytes): copia directa
 * de 16 bits -- REG_DISPSTAT (0x04000004) = *(0x03005d80). Restaura en
 * el registro de hardware un valor de DISPSTAT cacheado en RAM (tipico
 * de un "ApplySavedDispstat" al volver de una pausa/handler). Sin
 * llamadas, hoja real (retorna via `lr` directo).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803807c(CpuState *cpu);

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
    cpu.lr = 0x0803a000u | 1u;

    mem_write16(0x03005d80u, 0x1234u);
    mem_write16(0x04000004u, 0u);

    func_0803807c(&cpu);

    CHECK("REG_DISPSTAT = *(0x03005d80)", mem_read16(0x04000004u), 0x1234u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x0803a000u);

    if (g_failures == 0) {
        printf("OK: func_0803807c copia el DISPSTAT cacheado al registro real, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
