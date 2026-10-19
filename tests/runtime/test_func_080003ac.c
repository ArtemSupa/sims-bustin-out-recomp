/* Test funcional de generated/func_080003ac.c (84 bytes reales,
 * 0x080003ac-0x080003fc -- lifteado por RANGO, ver
 * test_func_08000334.c y docs/DECISIONS.md 2026-10-19 para el detalle
 * de por que estas 6 funciones necesitan ExportPcodeRange.java en vez
 * de Function de Ghidra).
 *
 * Entrada publica independiente del lector de bitstream: lee r9 bits
 * de GOLPE directo del buffer r8 (sin GetBit bit a bit) y los combina
 * con el r5 que ya traiga el caller via OR: r5 = (r5<<r9) | bits.
 * Si "r8<<r9" da exactamente 0 (no quedan bits reales en el buffer
 * para los r9 pedidos), cae a la cola compartida (0x3e4) que lee los
 * r9 bits uno por uno via GetBit -- ESA rama si puede recargar memoria
 * desde *r0, asi que el segundo escenario prueba exactamente eso.
 *
 * Ensamblador real (ver docs/HARDWARE.md):
 *   movs r3,r8, lsl r9
 *   beq 0x080003e4
 *   rsb r3,r9,#0x20
 *   mov r3,r8, lsr r3
 *   orr r5,r3,r5, lsl r9
 *   mov r8,r8, lsl r9
 *   bx lr
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080003ac(CpuState *cpu);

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

static CpuState run(uint32_t r9, uint32_t r8, uint32_t r5, uint32_t r0) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08020000u | 1u;
    cpu.r9 = r9;
    cpu.r8 = r8;
    cpu.r5 = r5;
    cpu.r0 = r0;
    func_080003ac(&cpu);
    return cpu;
}

int main(void) {
    /* Escenario 1: camino directo (sin recarga). r9=4 bits pedidos,
     * r8=0xF8000000 (bits 31-27 = 11111, resto 0 -- shiftear 4 deja
     * 0x80000000, no cero, no cae al fallback). r5 inicial = 0x5.
     * Bits extraidos (los 4 bits mas significativos de r8) = 0b1111 = 0xF.
     * r5 final = (0x5<<4) | 0xF = 0x50 | 0xF = 0x5F. */
    {
        CpuState c = run(4u, 0xF8000000u, 0x5u, 0x02000100u);
        CHECK("escenario 1: r5 = (r5<<4)|0xF = 0x5F", c.r5, 0x5Fu);
        CHECK("escenario 1: r8 tras el shift de golpe", c.r8, 0x80000000u);
        CHECK("escenario 1: r9 sin tocar (es parametro, no se escribe)", c.r9, 4u);
        CHECK("escenario 1: r0 sin tocar (no hizo falta recargar)", c.r0, 0x02000100u);
        CHECK("escenario 1: retorna via lr", c.pc, 0x08020000u);
    }

    /* Escenario 2: camino de fallback CON recarga real de memoria.
     * r9=4, r8=0xF0000000 (bits31-28=1111, resto 0 -- shiftear 4 bits
     * da EXACTAMENTE 0, dispara "beq 0x3e4"). La cola compartida lee
     * los 4 bits uno por uno via GetBit: los primeros 3 salen del
     * mismo r8 (1,1,1, sin recargar), el 4to agota el buffer
     * (0x80000000<<1==0) y recarga la palabra real en *r0=0xAAAAAAAA
     * (bit31=1) -- se simula con mem_test_double sembrando esa
     * palabra en una direccion EWRAM de prueba. r5 inicial=1 (el valor
     * real con el que FUN_08000334 entra a esta cola). */
    {
        uint32_t src = 0x02001000u;
        mem_write32(src, 0xAAAAAAAAu);
        CpuState c = run(4u, 0xF0000000u, 0x1u, src);
        CHECK("escenario 2: r5 = 31 (prefijo 1 + 4 bits 1,1,1,1)", c.r5, 31u);
        CHECK("escenario 2: r9 = 0 (consumidos los 4 bits)", c.r9, 0u);
        CHECK("escenario 2: r8 = palabra recargada desplazada | 1",
              c.r8, 0x55555555u);
        CHECK("escenario 2: r0 avanzo 4 bytes (hubo una recarga real)",
              c.r0, src + 4u);
        CHECK("escenario 2: retorna via lr", c.pc, 0x08020000u);
    }

    if (g_failures == 0) {
        printf("OK: func_080003ac extrae N bits de golpe del buffer "
               "(OR-combinando con r5), con fallback real a lectura bit a "
               "bit (incluida recarga de memoria) cuando el buffer no "
               "alcanza\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
