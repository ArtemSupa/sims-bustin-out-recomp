/* Test funcional de generated/func_08027830.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Hallazgo real (confirmado con
 * los valores reales de la ROM, no inventados): calcula el tamaño de
 * la sección de datos inicializados en EWRAM, redondea hacia arriba a
 * múltiplo de 16, y llama a `FUN_08027b20` (64 bytes, sin investigar
 * -- se stubea) con `(flag=0, inicio_heap, fin_heap)`. Esto tiene toda
 * la forma de un `InitHeap` clasico del AGB SDK:
 *
 *   - lee dos punteros del literal pool, 0x0807FA80 y 0x0807FA7C, que
 *     en la ROM real valen 0x020027F8 y 0x02000000 respectivamente --
 *     EXACTAMENTE el final y el inicio de la copia ROM->EWRAM que ya
 *     se verifico en FUN_080000ec (10232 bytes, ver docs/HARDWARE.md)
 *   - delta = 0x020027F8 - 0x02000000 = 0x27F8 (10232)
 *   - 0x27F8 & 0xF = 8 (no esta alineado a 16) -> redondea hacia
 *     arriba: delta_redondeado = 0x27F8 + 0x10 - 8 = 0x2800 (10240)
 *   - inicio_heap = 0x02000000 + 0x2800 = 0x02002800
 *   - fin_heap = 0x80<<18 ya no, es 0x81<<18 = 0x02040000 (EWRAM_BASE
 *     + 0x40000, el final real de los 256KB de EWRAM)
 *   - llama a FUN_08027b20(r0=0, r1=0x02002800, r2=0x02040000)
 *
 * Confirma que el area de datos inicializados de EWRAM (la que copia
 * FUN_080000ec) y el heap dinamico del juego son contiguos.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027830(CpuState *cpu);
extern int g_func_08027b20_call_count;
extern uint32_t g_func_08027b20_arg_r0;
extern uint32_t g_func_08027b20_arg_r1;
extern uint32_t g_func_08027b20_arg_r2;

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
    g_func_08027b20_call_count = 0;
    g_func_08027b20_arg_r0 = 0;
    g_func_08027b20_arg_r1 = 0;
    g_func_08027b20_arg_r2 = 0;

    func_08027830(&cpu);

    CHECK("FUN_08027b20 llamado exactamente una vez", (uint32_t)g_func_08027b20_call_count, 1u);
    CHECK("r0 = 0 (flag)", g_func_08027b20_arg_r0, 0u);
    CHECK("r1 = 0x02002800 (inicio del heap, redondeado a 16)", g_func_08027b20_arg_r1, 0x02002800u);
    CHECK("r2 = 0x02040000 (fin de EWRAM)", g_func_08027b20_arg_r2, 0x02040000u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08027830 calcula el inicio del heap igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
