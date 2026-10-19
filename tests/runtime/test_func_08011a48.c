/* Test funcional de generated/func_08011a48.c (38 bytes): recorre las
 * 12 entradas (stride 8) del arreglo en 0x030032F0 -- EL MISMO arreglo
 * que ya usa FUN_08011a20 -- y para cada entrada cuyo byte0 tiene el
 * bit0x1 puesto, llama a FUN_08011a74(direccion_de_la_entrada). El
 * limite "0xb" del pcode (patron LS) compila a 12 iteraciones
 * (indices 0..11).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08011a48(CpuState *cpu);

extern int g_08011a74_call_count;
extern uint32_t g_08011a74_arg_history[];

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
    cpu.lr = 0x08011b00u | 1u;

    const uint32_t base = 0x030032F0u;
    for (int i = 0; i < 12; i++) {
        mem_write32(base + (uint32_t)i * 8u, 0u);
    }
    /* activas (bit0x1 puesto en byte0): indices 2, 5 y 11 */
    mem_write8(base + 2u * 8u, 0x01u);
    mem_write8(base + 5u * 8u, 0x07u); /* otros bits tambien puestos, igual cuenta */
    mem_write8(base + 11u * 8u, 0x01u);
    /* indice 7: byte0 con otro bit puesto pero NO el 0x1 -> no debe llamar */
    mem_write8(base + 7u * 8u, 0x02u);

    g_08011a74_call_count = 0;

    func_08011a48(&cpu);

    CHECK("FUN_08011a74 se llamo exactamente 3 veces", g_08011a74_call_count, 3);
    CHECK("1ra llamada: entrada indice 2", g_08011a74_arg_history[0], base + 2u * 8u);
    CHECK("2da llamada: entrada indice 5", g_08011a74_arg_history[1], base + 5u * 8u);
    CHECK("3ra llamada: entrada indice 11", g_08011a74_arg_history[2], base + 11u * 8u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x08011b00u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08011a48 llama a FUN_08011a74 para cada entrada activa (bit0x1) del arreglo 0x030032F0, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
