/* Test funcional de generated/func_0802c6b0.c (20 bytes): wrapper
 * trivial ahora que FUN_08027864 (malloc real) esta confirmada. Sin
 * parametros:
 *   *(0x03001df8) = FUN_08027864(0x1b8)   (malloc de 440 bytes, SIN
 *                                           limpiar a cero -- a
 *                                           diferencia de los otros 2
 *                                           wrappers que usan la
 *                                           variante calloc)
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0802c6b0(CpuState *cpu);

extern int g_08027b68_call_count;
extern uint32_t g_08027b68_return_value;
extern int g_08027b88_call_count;
extern uint32_t g_08027b88_arg_r1_history[];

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
    cpu.lr = 0x0802c700u | 1u;

    const uint32_t P = 0x02001010u;
    mem_write32(0x03001dd0u, 1u);
    mem_write32(0x03001dc0u + 0x4u, P);
    g_08027b68_call_count = 0;
    g_08027b88_call_count = 0;
    g_08027b68_return_value = 4096u;

    mem_write32(0x03001df8u, 0xCCCCCCCCu);

    func_0802c6b0(&cpu);

    /* 440 no es multiplo de 16 -- el allocador redondea hacia arriba a
     * 448 antes de calcular el resto (igual que en FUN_08027864). */
    CHECK("FUN_08027864 pidio 440 bytes (0xdc<<1), redondeado a 448", g_08027b88_arg_r1_history[0], P + 448u + 0x10u);
    CHECK("*(0x03001df8) = retorno del malloc (P+0x10)", mem_read32(0x03001df8u), P + 0x10u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x0802c700u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0802c6b0 reserva 440 bytes sin limpiar (malloc, no calloc) y guarda el puntero en un global, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
