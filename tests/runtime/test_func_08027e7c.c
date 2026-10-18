/* Test funcional de generated/func_08027e7c.c: una de las 7+1
 * funciones sin nombrar que llama `FUN_08027cac`. **Hallazgo real:**
 * es un dispatcher de tabla de punteros a función. Lee un índice de
 * `*(0x03004350)` -- la MISMA dirección "fuente" del bloque de
 * buffers de 24 bytes ya documentado para `FUN_08027cac`/
 * `FUN_08027d54` (el word0 de ese buffer sirve de índice/modo
 * seleccionador) -- calcula `índice*12` (tamaño de cada entrada de la
 * tabla) y lo suma a una tabla real en ROM (`0x08057980`, justo
 * después del header en `0x0805797C`). Si el primer word de esa
 * entrada (un puntero a función) es distinto de cero, llama a
 * `FUN_0804ccf0` (el trampolín genérico `bx r0` ya visto en
 * VCount/HBlank) con ese puntero en `r0`.
 *
 * Se prueba con índice `0`, usando el contenido REAL de la ROM (el
 * valor en esa entrada es `0x08027EE1`, confirmado leyendo
 * `rom/baserom.gba` con Python) -- la rama "no llama" (entrada en
 * cero) no se prueba por separado, igual que en VCount/HBlank.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027e7c(CpuState *cpu);
extern int g_func_0804ccf0_call_count;
extern uint32_t g_func_0804ccf0_arg_r0;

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
    g_func_0804ccf0_call_count = 0;
    g_func_0804ccf0_arg_r0 = 0;
    mem_write32(0x03004350u, 0u); /* indice 0 */

    func_08027e7c(&cpu);

    CHECK("llama a FUN_0804ccf0 exactamente una vez (entrada[0] != 0)",
          (uint32_t)g_func_0804ccf0_call_count, 1u);
    CHECK("r0 = 0x08027EE1 (word0 real de la entrada 0 de la tabla en ROM)",
          g_func_0804ccf0_arg_r0, 0x08027ee1u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08027e7c calcula la entrada de tabla y dispara el dispatch igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
