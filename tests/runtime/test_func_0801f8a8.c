/* Test funcional de generated/func_0801f8a8.c: identificada por
 * tools/analysis/scan_io_register_hits.py como "habilitar la
 * interrupción de VBlank" (ver docs/HARDWARE.md) por tocar `IME` y
 * `DISPSTAT`. Leyendo el p-code completo se confirma la secuencia
 * exacta -- tres escrituras de 16 bits, en este orden (fidelidad al
 * hardware real, no el orden "canónico" del AGB SDK que uno
 * esperaría -- DISPSTAT/IE antes de IME):
 *   1) IME    (0x04000208) = 1
 *   2) IE     (0x04000200) = 0x11 (bit0 VBlank + bit4 Timer1 -- las
 *      dos fuentes de interrupción que el juego realmente usa para
 *      disparar el pipeline de audio, ver "Motor de sonido" en
 *      docs/HARDWARE.md)
 *   3) DISPSTAT (0x04000004) = 0x08 (bit3, VBlank-IRQ-enable del PPU)
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f8a8(CpuState *cpu);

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
    cpu.lr = 0x0801f300u | 1u;

    func_0801f8a8(&cpu);

    CHECK("IME (0x04000208) = 1", mem_read16(0x04000208u), 1u);
    CHECK("IE (0x04000200) = 0x11 (VBlank + Timer1)", mem_read16(0x04000200u), 0x11u);
    CHECK("DISPSTAT (0x04000004) = 0x08 (VBlank-IRQ-enable)", mem_read16(0x04000004u), 0x08u);
    CHECK("pc = lr con bit de Thumb limpio", cpu.pc, 0x0801f300u);
    CHECK("TB = modo Thumb", cpu.TB, 1u);

    if (g_failures == 0) {
        printf("OK: func_0801f8a8 habilita VBlank+Timer1 en IE y DISPSTAT, despues IME, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
