/* Test funcional de generated/func_08027ea4.c: otra de las funciones
 * sin nombrar que llama `FUN_08027cac`. **Hallazgo real:** es un
 * TERCER dispatcher hacia la MISMA tabla de punteros en ROM
 * (`0x08057980`, ver `FUN_08027e7c`/`FUN_08027e44`), con el MISMO
 * índice (`*(0x03004350)`), pero lee el TERCER word de cada entrada
 * (offset `+8` del stride de 12 bytes, no el primero) y usa una
 * condición de guarda distinta sobre un flag en `0x03004390`
 * ("src_c" del rotador de 24 bytes, también usado por
 * `FUN_08027e20`):
 *   - si `tabla[índice].word2 == 0`: no hace nada.
 *   - si no, enmascara el flag de `0x03004390` con `AND (0-0x81)`
 *     (limpia SOLO el bit `0x80`, mismo gotcha de negación aritmética
 *     que `FUN_08027cac`) y, si el resultado es EXACTAMENTE `2`, no
 *     hace nada; en cualquier otro caso llama a `FUN_0804ccf8(cpu)`
 *     -- OTRO trampolín genérico real (`bx r2`, vía `dispatch_call`,
 *     limpia el bit de Thumb antes) con el puntero de la entrada en
 *     `r2`.
 *
 * Se prueban ambos casos con el valor real de la tabla para índice 0
 * (`0x08027EE1`, no inventado).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027ea4(CpuState *cpu);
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

    /* Caso 1: indice=0, flag=0 -> enmascarado sigue en 0, != 2 -> despacha */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_dispatch_call_count = 0;
    mem_write32(0x03004350u, 0u);
    mem_write32(0x03004390u, 0u);
    func_08027ea4(&cpu);
    CHECK("caso 1: dispatch_call llamado una vez", (uint32_t)g_dispatch_call_count, 1u);
    CHECK("caso 1: destino = 0x08027EE0 (word2 real de la tabla, bit Thumb limpio)",
          g_last_dispatch_target, 0x08027ee0u);
    CHECK("caso 1: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 2: indice=0, flag=2 -> enmascarado sigue en 2 (bit0x80 no estaba puesto) -> NO despacha */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_dispatch_call_count = 0;
    mem_write32(0x03004350u, 0u);
    mem_write32(0x03004390u, 2u);
    func_08027ea4(&cpu);
    CHECK("caso 2: dispatch_call NO llamado (flag enmascarado == 2)",
          (uint32_t)g_dispatch_call_count, 0u);
    CHECK("caso 2: sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08027ea4 despacha al tercer word de la tabla con la condicion correcta igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
