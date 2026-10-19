/* Test funcional de generated/func_0803bfc4.c (82 bytes): 2 vueltas
 * (indice 0,1) inicializando 3 arreglos paralelos:
 *   DEST_B[indice] (word, stride4, base 0x03007328) =
 *     FUN_080278e4(0x1C20)        (0xE1<<5 -- tamanio fijo de alloc)
 *   DEST_C[indice] (word, stride4, base 0x03007320) =
 *     FUN_08024d18(r1=0x12C, r2=0x18)   (r0 queda con el retorno de
 *     la llamada anterior, NO es argumento real -- mismo patron ya
 *     visto en FUN_0802ead8)
 *   DEST_A[indice] (8 bytes, stride8, base 0x03007310) = {0,0}
 * Al final: *(0x03001fd0+4) = 0, *(0x03001fd0+5) = 0.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803bfc4(CpuState *cpu);

extern int g_080278e4_call_count;
extern uint32_t g_080278e4_arg_r0;
extern uint32_t g_080278e4_return_value;
extern int g_08024d18_call_count;
extern uint32_t g_08024d18_arg_r1;
extern uint32_t g_08024d18_arg_r2;
extern uint32_t g_08024d18_return_value;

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
    cpu.lr = 0x0803c100u | 1u;
    cpu.r4 = 0x44444444u;
    cpu.r5 = 0x55555555u;
    cpu.r6 = 0x66666666u;
    cpu.r7 = 0x77777777u;
    cpu.r8 = 0x88888888u;

    const uint32_t dest_a = 0x03007310u;
    const uint32_t dest_b = 0x03007328u;
    const uint32_t dest_c = 0x03007320u;
    const uint32_t dest_d = 0x03001fd0u;

    for (uint32_t i = 0; i < 16u; i++) {
        mem_write8(dest_a + i, 0xAAu);
        mem_write8(dest_b + i, 0xAAu);
        mem_write8(dest_c + i, 0xAAu);
    }
    mem_write8(dest_d + 4u, 0xFFu);
    mem_write8(dest_d + 5u, 0xFFu);

    g_080278e4_call_count = 0;
    g_08024d18_call_count = 0;
    g_080278e4_return_value = 0xAABBCCDDu;
    g_08024d18_return_value = 0x11223344u;

    func_0803bfc4(&cpu);

    CHECK("FUN_080278e4 se llamo 2 veces", g_080278e4_call_count, 2);
    CHECK("FUN_080278e4 arg = 0x1C20 (0xE1<<5)", g_080278e4_arg_r0, 0x1C20u);
    CHECK("FUN_08024d18 se llamo 2 veces", g_08024d18_call_count, 2);
    CHECK("FUN_08024d18 arg r1 = 0x12C (0x96<<1)", g_08024d18_arg_r1, 0x12Cu);
    CHECK("FUN_08024d18 arg r2 = 0x18", g_08024d18_arg_r2, 0x18u);

    for (uint32_t i = 0; i < 2u; i++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "DEST_B[%u] = retorno de FUN_080278e4", i);
        CHECK(desc, mem_read32(dest_b + i * 4u), g_080278e4_return_value);
        snprintf(desc, sizeof(desc), "DEST_C[%u] = retorno de FUN_08024d18", i);
        CHECK(desc, mem_read32(dest_c + i * 4u), g_08024d18_return_value);
        snprintf(desc, sizeof(desc), "DEST_A[%u] = {0,0}", i);
        CHECK(desc, mem_read32(dest_a + i * 8u + 0u), 0u);
        snprintf(desc, sizeof(desc), "DEST_A[%u]+4 = 0", i);
        CHECK(desc, mem_read32(dest_a + i * 8u + 4u), 0u);
    }

    CHECK("*(0x03001fd0+4) = 0", mem_read8(dest_d + 4u), 0u);
    CHECK("*(0x03001fd0+5) = 0", mem_read8(dest_d + 5u), 0u);
    CHECK("r4 restaurado (callee-saved)", cpu.r4, 0x44444444u);
    CHECK("r5 restaurado (callee-saved)", cpu.r5, 0x55555555u);
    CHECK("r6 restaurado (callee-saved)", cpu.r6, 0x66666666u);
    CHECK("r7 restaurado (callee-saved)", cpu.r7, 0x77777777u);
    CHECK("r8 restaurado (callee-saved)", cpu.r8, 0x88888888u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x0803c100u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0803bfc4 inicializa 2 pools de recursos (alloc+registro) y limpia sus cabeceras, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
