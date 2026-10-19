/* Test funcional de generated/func_080278e4.c (154 bytes): la version
 * "calloc" del allocador -- identica a la FUN_08027864 ya confirmada
 * (mismo arreglo 0x03001dc0/contador 0x03001dd0, misma logica de
 * busqueda+split), pero si la allocacion tuvo exito, ADEMAS limpia a
 * cero el bloque entero via la FUN_08027a48 real (memset ya
 * confirmada): memset(puntero_retornado, 0, tamanio_redondeado).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080278e4(CpuState *cpu);

extern int g_08027b68_call_count;
extern uint32_t g_08027b68_return_value;
extern int g_08027c00_call_count;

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
    const uint32_t pool_base = 0x03001dc0u;
    const uint32_t counter = 0x03001dd0u;
    const uint32_t P = 0x02001010u;

    /* Caso 1: allocacion exitosa -> retorna P+0x10 y lo deja en 0. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08027c60u | 1u;

        mem_write32(counter, 1u);
        mem_write32(pool_base + 0x4u, P);
        for (uint32_t i = 0; i < 128u; i++) {
            mem_write8(P + 0x10u + i, 0xAAu);
        }

        g_08027b68_call_count = 0;
        g_08027c00_call_count = 0;
        g_08027b68_return_value = 4064u;
        cpu.r0 = 100u;
        func_080278e4(&cpu);

        const uint32_t size_rounded = 112u;
        CHECK("caso1: retorna P+0x10", cpu.r0, P + 0x10u);
        for (uint32_t i = 0; i < size_rounded; i++) {
            char desc[48];
            snprintf(desc, sizeof(desc), "caso1: byte %u limpiado a 0", i);
            CHECK(desc, mem_read8(P + 0x10u + i), 0u);
        }
        CHECK("caso1: pc = lr sin bit de Thumb", cpu.pc, 0x08027c60u);
        CHECK("caso1: sp restaurado", cpu.sp, 0x03007f00u);
    }

    /* Caso 2: sin espacio -> retorna 0, NO llama al memset (nada que
     * limpiar). */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08027c60u | 1u;

        mem_write32(counter, 1u);
        mem_write32(pool_base + 0x4u, P);
        mem_write32(P + 0x8u, 0u);

        g_08027b68_call_count = 0;
        g_08027b68_return_value = 10u;
        cpu.r0 = 100u;
        func_080278e4(&cpu);

        CHECK("caso2: sin espacio -> retorna 0", cpu.r0, 0u);
    }

    if (g_failures == 0) {
        printf("OK: func_080278e4 es malloc+memset(0) sobre el mismo sub-pool, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
