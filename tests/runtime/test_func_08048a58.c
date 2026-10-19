/* Test funcional de generated/func_08048a58.c (148 bytes): dado un
 * indice (r0), opera sobre la entrada ARRAY_BASE(0x03007460) +
 * indice*60, compuesta de un header de 4 bytes + 2 sub-entradas de 28
 * bytes (subA en +4, subB en +0x20):
 *   sub.flags(+0, half): si bit0x2 limpio, se saltea por completo.
 *   sub.mode(+2, half):
 *     ==0: acumulacion directa -- sub+4 += sub+0xc; sub+8 += sub+0x10
 *     ==1: snap directo -- sub+4 = sub+0x14; sub+8 = sub+0x18;
 *          flags &= 0xFFFD (limpia bit0x2); mode -= 1
 *     >=2: tween real -- para cada eje, distancia = target-actual,
 *          FUN_0804cd2c(distancia, mode) [division entera con signo,
 *          YA CONFIRMADA] da el paso, actual += paso; mode -= 1
 *   header(entry+0) |= 1 SOLO si al menos una sub-entrada estaba
 *   activa (bit0x2 puesto) -- el camino "saltear" nunca llega a esa
 *   escritura.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08048a58(CpuState *cpu);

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

static void clear_entry(uint32_t entry) {
    for (uint32_t i = 0; i < 60u; i++) {
        mem_write8(entry + i, 0xCCu);
    }
    mem_write16(entry + 0x0u, 0u);        /* header */
    mem_write16(entry + 0x4u, 0u);        /* subA.flags */
    mem_write16(entry + 0x24u, 0u);       /* subB.flags (entry+4+0x20) */
}

int main(void) {
    const uint32_t array_base = 0x03007460u;

    /* Escenario 1: indice 1, subA activa modo=0 (acumulacion), subB
     * inactiva. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08048b00u | 1u;
        cpu.r4 = 0x44444444u;

        const uint32_t entry = array_base + 1u * 60u;
        clear_entry(entry);
        const uint32_t subA = entry + 4u;
        mem_write16(subA + 0x0u, 0x0006u); /* bit0x2 puesto */
        mem_write16(subA + 0x2u, 0u);      /* modo = 0 */
        mem_write32(subA + 0x4u, 100u);    /* actual X */
        mem_write32(subA + 0xCu, 5u);      /* delta X */
        mem_write32(subA + 0x8u, 200u);    /* actual Y */
        mem_write32(subA + 0x10u, 7u);     /* delta Y */

        cpu.r0 = 1u;
        func_08048a58(&cpu);

        CHECK("esc1: subA actual X = 100+5", mem_read32(subA + 0x4u), 105u);
        CHECK("esc1: subA actual Y = 200+7", mem_read32(subA + 0x8u), 207u);
        CHECK("esc1: header |= 1 (subA estaba activa)", mem_read16(entry + 0x0u), 1u);
        CHECK("esc1: r4 restaurado", cpu.r4, 0x44444444u);
        CHECK("esc1: pc = lr sin bit de Thumb", cpu.pc, 0x08048b00u);
        CHECK("esc1: sp restaurado", cpu.sp, 0x03007f00u);
    }

    /* Escenario 2: indice 2, subB activa modo=1 (snap + clear bit +
     * decremento), subA inactiva. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08048b00u | 1u;

        const uint32_t entry = array_base + 2u * 60u;
        clear_entry(entry);
        const uint32_t subB = entry + 4u + 0x1Cu;
        mem_write16(subB + 0x0u, 0x0002u); /* bit0x2 puesto */
        mem_write16(subB + 0x2u, 1u);      /* modo = 1 */
        mem_write32(subB + 0x14u, 999u);   /* target X */
        mem_write32(subB + 0x18u, 888u);   /* target Y */

        cpu.r0 = 2u;
        func_08048a58(&cpu);

        CHECK("esc2: subB actual X = snap a 999", mem_read32(subB + 0x4u), 999u);
        CHECK("esc2: subB actual Y = snap a 888", mem_read32(subB + 0x8u), 888u);
        CHECK("esc2: subB.flags &= 0xFFFD (bit0x2 limpio)", mem_read16(subB + 0x0u), 0u);
        CHECK("esc2: subB.modo -= 1 (1->0)", mem_read16(subB + 0x2u), 0u);
        CHECK("esc2: header |= 1 (subB estaba activa)", mem_read16(entry + 0x0u), 1u);
    }

    /* Escenario 3: indice 3, subA activa modo=5 (tween real via
     * FUN_0804cd2c), subB inactiva. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08048b00u | 1u;

        const uint32_t entry = array_base + 3u * 60u;
        clear_entry(entry);
        const uint32_t subA = entry + 4u;
        mem_write16(subA + 0x0u, 0x0002u); /* bit0x2 puesto */
        mem_write16(subA + 0x2u, 5u);      /* modo = 5 */
        mem_write32(subA + 0x4u, 100u);    /* actual X */
        mem_write32(subA + 0x14u, 500u);   /* target X (distancia=400) */
        mem_write32(subA + 0x8u, 200u);    /* actual Y */
        mem_write32(subA + 0x18u, 700u);   /* target Y (distancia=500) */

        cpu.r0 = 3u;
        func_08048a58(&cpu);

        /* FUN_0804cd2c es division entera con signo ya confirmada:
         * 400/5=80, 500/5=100 (exactos, sin ambiguedad de truncamiento). */
        CHECK("esc3: subA actual X = 100 + (400/5)", mem_read32(subA + 0x4u), 180u);
        CHECK("esc3: subA actual Y = 200 + (500/5)", mem_read32(subA + 0x8u), 300u);
        CHECK("esc3: subA.modo -= 1 (5->4)", mem_read16(subA + 0x2u), 4u);
        CHECK("esc3: header |= 1", mem_read16(entry + 0x0u), 1u);
    }

    if (g_failures == 0) {
        printf("OK: func_08048a58 actualiza las 2 sub-entradas (acumulacion/snap/tween real) segun su modo, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
