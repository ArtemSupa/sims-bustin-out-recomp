/* Test funcional de generated/func_0801fab0.c: el handler "generico"
 * compartido por los 7 slots de la tabla de IRQ (0x03004290) que
 * corresponden a tipos de interrupcion sin uso en este juego (Timer2,
 * DMA0-3, Keypad + 1) -- ver docs/HARDWARE.md. Es literalmente
 * "bx lr" (2 bytes, sin cuerpo): no reconoce ni acusa la interrupcion,
 * solo vuelve. Trivial, pero cierra formalmente la identificacion de
 * los 13 slots con un test real, no solo lectura de memoria.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801fab0(CpuState *cpu);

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
    cpu.lr = 0x0801fa29u; /* direccion de retorno Thumb arbitraria, bit0=1 */

    func_0801fab0(&cpu);

    CHECK("no toca REG_IF (sigue en 0, nunca acusa la interrupcion)",
          mem_read16(0x04000202u), 0u);
    CHECK("pc = lr con el bit de Thumb limpio (bx lr real)",
          cpu.pc, 0x0801fa28u);
    CHECK("TB sigue en modo Thumb", cpu.TB, 1u);

    if (g_failures == 0) {
        printf("OK: func_0801fab0 (handler generico de IRQ sin uso) es exactamente 'bx lr'\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
