/* Test funcional de generated/func_08027b20.c (64 bytes): dado
 * (r0=indice, r1=start, r2=end), configura la entrada `indice` (stride
 * 16 bytes) de una tabla en 0x03001dc0, reservando los primeros 16
 * bytes como cabecera y dejando el resto como region libre:
 *   C[indice]+0x0 (word) = start+16
 *   C[indice]+0x4 (word) = start+16  (mismo valor, dos veces)
 *   C[indice]+0x8 (word) = (end-start)-16
 *   C[indice]+0xC (word) = end
 *   *(start+16 .. +16+16) = 0           (limpia 16 bytes de cabecera)
 *   *(0x03001dd0) += 1                   (contador global, JUSTO
 *     despues de la entrada 0 de la tabla -- NO indexado por
 *     `indice`, es un contador unico para toda la tabla)
 * Patron clasico de sub-allocator: reserva un header fijo y arma el
 * resto como region libre con tamanio ya calculado.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027b20(CpuState *cpu);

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
    cpu.lr = 0x08027c00u | 1u;
    cpu.r4 = 0x44444444u;
    cpu.r5 = 0x55555555u;
    cpu.r6 = 0x66666666u;

    const uint32_t c_base = 0x03001dc0u;
    const uint32_t counter_addr = 0x03001dd0u;
    const uint32_t index = 0u;
    const uint32_t start = 0x03006000u;
    const uint32_t end = 0x03006100u;
    const uint32_t entry = c_base + index * 16u;
    const uint32_t header = start + 16u;

    mem_write32(entry + 0x0u, 0xFFFFFFFFu);
    mem_write32(entry + 0x4u, 0xFFFFFFFFu);
    mem_write32(entry + 0x8u, 0xFFFFFFFFu);
    mem_write32(entry + 0xCu, 0xFFFFFFFFu);
    for (uint32_t i = 0; i < 16u; i++) {
        mem_write8(header + i, 0xAAu);
    }
    mem_write32(counter_addr, 5u);

    cpu.r0 = index;
    cpu.r1 = start;
    cpu.r2 = end;

    func_08027b20(&cpu);

    CHECK("entry+0x0 = start+16", mem_read32(entry + 0x0u), header);
    CHECK("entry+0x4 = start+16 (de nuevo)", mem_read32(entry + 0x4u), header);
    CHECK("entry+0x8 = (end-start)-16", mem_read32(entry + 0x8u), (end - start) - 16u);
    CHECK("entry+0xC = end", mem_read32(entry + 0xCu), end);
    for (uint32_t i = 0; i < 16u; i++) {
        char desc[48];
        snprintf(desc, sizeof(desc), "cabecera byte %u limpiado", i);
        CHECK(desc, mem_read8(header + i), 0u);
    }
    CHECK("contador global incrementado (5->6)", mem_read32(counter_addr), 6u);
    CHECK("r4 restaurado (callee-saved)", cpu.r4, 0x44444444u);
    CHECK("r5 restaurado (callee-saved)", cpu.r5, 0x55555555u);
    CHECK("r6 restaurado (callee-saved)", cpu.r6, 0x66666666u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x08027c00u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08027b20 arma la entrada del sub-allocator y limpia su cabecera, incrementando el contador global, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
