/* Test funcional de generated/func_0801f944.c (28 bytes):
 * **Hallazgo real: `SetCallback2(puntero)`**, EXACTAMENTE la misma
 * idiom que la ya confirmada `FUN_0801f8ec` ("SetCallback" sobre
 * `struct+0x00`), pero sobre `struct+0x08` del bloque de estado
 * global (`*(0x03004280)`): si `r0` (el puntero) es DISTINTO de
 * cero, lo instala tal cual; si `r0==0`, instala el handler por
 * defecto `FUN_0801fab0` (con el bit de Thumb puesto, `0x0801FAB1`).
 * Sin llamadas.
 *
 * **Bug real de TEST encontrado y corregido:** el primer intento
 * tenia la polaridad invertida (asumi que `r0` era un flag booleano
 * "activar/desactivar", no un puntero de callback) -- el test fallo
 * con los dos resultados exactamente intercambiados, se releyo el
 * p-code con cuidado y se confirmo la semantica real (idéntica a
 * `FUN_0801f8ec`: puntero no-nulo se instala tal cual, cero instala
 * el default).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f944(CpuState *cpu);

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

static uint32_t run(uint32_t pointer) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(0x03004280u, 0x030042D0u);
    mem_write32(0x030042D0u + 8u, 0x12345678u);
    cpu.r0 = pointer;
    func_0801f944(&cpu);
    if (cpu.sp != 0x03007f00u) { printf("FAIL: sp no restaurado\n"); g_failures++; }
    return mem_read32(0x030042D0u + 8u);
}

int main(void) {
    CHECK("puntero!=0: se instala tal cual (0x08012345)", run(0x08012345u), 0x08012345u);
    CHECK("puntero==0: instala el default FUN_0801fab0 (0x0801FAB1, bit Thumb puesto)",
          run(0u), 0x0801FAB1u);

    if (g_failures == 0) {
        printf("OK: func_0801f944 es SetCallback2 sobre struct+0x08, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
