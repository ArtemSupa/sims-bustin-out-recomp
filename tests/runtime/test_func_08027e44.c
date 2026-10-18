/* Test funcional de generated/func_08027e44.c: otra de las funciones
 * sin nombrar que llama `FUN_08027cac`. **Hallazgo real:** es OTRO
 * dispatcher hacia la MISMA tabla de punteros a función en ROM
 * (`0x08057980`, ver `FUN_08027e7c` en docs/HARDWARE.md) y usa el
 * MISMO índice (`*(0x03004350)`, word0 del buffer "fuente" ya
 * documentado), pero con una condición de guarda adicional sobre un
 * contador en `0x03004370` ("dest_b" del rotador de 24 bytes):
 *   - si `tabla[índice].word0 == 0`: no hace nada.
 *   - si no, y `*(0x03004370) != 2`: llama a `FUN_0804ccf4(cpu)`, que
 *     resultó ser OTRO trampolín genérico real (`bx r1`, pero vía
 *     `dispatch_call` -- limpia el bit de Thumb antes, igual que los
 *     demás) con el puntero de la entrada en `r1`.
 *   - si `*(0x03004370) == 2` Y el índice es exactamente `1`: tampoco
 *     hace nada (caso especial excluido).
 *
 * Se prueban dos casos reales con datos de la ROM (no inventados):
 * índice `0` (despacha, el valor real de la tabla es `0x08027EE1`) y
 * el caso especial de exclusión con índice `1` + contador `2`.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027e44(CpuState *cpu);
extern uint32_t g_last_dispatch_target;
extern int g_dispatch_call_count;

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

    /* Caso 1: indice=0, contador != 2 -> despacha con el valor real de la ROM */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_dispatch_call_count = 0;
    mem_write32(0x03004350u, 0u); /* indice 0 */
    mem_write32(0x03004370u, 5u); /* contador != 2 */
    func_08027e44(&cpu);
    CHECK("caso 1: dispatch_call llamado una vez", (uint32_t)g_dispatch_call_count, 1u);
    CHECK("caso 1: destino = 0x08027EE0 (entrada real de la tabla, bit Thumb limpio)",
          g_last_dispatch_target, 0x08027ee0u);
    CHECK("caso 1: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 2: indice=1, contador == 2 -> caso especial, NO despacha */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_dispatch_call_count = 0;
    mem_write32(0x03004350u, 1u); /* indice 1 */
    mem_write32(0x03004370u, 2u); /* contador == 2 */
    func_08027e44(&cpu);
    CHECK("caso 2: dispatch_call NO llamado (caso especial de exclusion)",
          (uint32_t)g_dispatch_call_count, 0u);
    CHECK("caso 2: sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08027e44 despacha a la tabla con la condicion de guarda correcta igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
