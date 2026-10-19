/* Test funcional de generated/func_08000334.c (204 bytes reales,
 * 0x08000334-0x080003fc -- lifteado por RANGO con
 * tools/lifter/ghidra_scripts/ExportPcodeRange.java, no por Function de
 * Ghidra, ver docs/DECISIONS.md 2026-10-19). Es la primera de las "6
 * funciones mal delimitadas": en realidad es UNA sola rutina con
 * multiples puntos de entrada y una cola de instrucciones compartida
 * que se solapa con FUN_080003e0 (ya bien delimitada) -- Ghidra
 * rechaza representar eso como un Function.setBody() ancho
 * (OverlappingFunctionException, confirmado empiricamente), asi que
 * se liftea pidiendo p-code por rango de direcciones en vez de por
 * Function.
 *
 * Confirmado por lectura exacta del ensamblador (no es un opcode
 * documentado de GBATEK, es una rutina hecha a mano): lector de
 * bitstream tipo "Elias-gamma" --
 *   - GetBit(): "adds r8,r8,r8; ldreq r8,[r0],#4; adceqs r8,r8,r8" --
 *     r8 es un registro de desplazamiento con un bit centinela; cuando
 *     se queda en 0 tras desplazar, recarga una palabra de 32 bits
 *     desde *r0 (post-incrementando r0) y el bit real queda en el
 *     flag Carry.
 *   - FUN_08000334 (esta funcion) lee hasta 7 bits de un PREFIJO
 *     unario (cuenta cuantos "1" seguidos hay antes de un "0", maximo
 *     7). Si encuentra un "0" en el bit j+1 (j=0..6), salta a la cola
 *     compartida (0x3e4/0x3f4, dentro de FUN_080003e0) que lee j bits
 *     MAS, uno por uno, acumulandolos en r5 con "adc r5,r5,r5" (asi
 *     que r5 termina en (1<<j)|extra_bits, el valor Elias-gamma
 *     clasico). Si los 7 bits son todos "1" (nunca encuentra el "0"),
 *     salta en cambio a la etiqueta interna L_080003ac (el mismo
 *     cuerpo de FUN_080003ac) que lee los 7 bits restantes de GOLPE
 *     directo del buffer (sin GetBit bit a bit) y los combina con
 *     "or r5,r3,r5 lsl r9".
 *
 * Los 3 escenarios de abajo fueron derivados a mano, instruccion por
 * instruccion, a partir del desensamblado real (ver docs/DECISIONS.md
 * y docs/HARDWARE.md para el detalle), eligiendo valores de r8 que
 * evitan una recarga de memoria en los primeros dos casos (mas facil
 * de verificar a mano) y que SI fuerzan el camino "los 7 son 1" en el
 * tercero.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08000334(CpuState *cpu);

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

static CpuState run(uint32_t r8, uint32_t r0) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08020000u | 1u;
    cpu.r8 = r8;
    cpu.r0 = r0;
    func_08000334(&cpu);
    return cpu;
}

int main(void) {
    /* Escenario A: el primer bit ya es "0" (terminador inmediato,
     * prefijo de longitud 0) -- r8=0x00000002 (bit31=0, GetBit#1
     * retorna 0 sin recargar). Resultado Elias-gamma: r5 = 1<<0 = 1,
     * sin leer bits extra. r8 queda desplazado una vez: 0x00000004. */
    {
        CpuState c = run(0x00000002u, 0x02000100u);
        CHECK("escenario A: r5 = 1 (prefijo vacio)", c.r5, 1u);
        CHECK("escenario A: r8 desplazado una vez", c.r8, 0x00000004u);
        CHECK("escenario A: r0 sin tocar (no hubo recarga)", c.r0, 0x02000100u);
        CHECK("escenario A: retorna via lr", c.pc, 0x08020000u);
    }

    /* Escenario B: prefijo de un "1" seguido de un "0", mas 1 bit
     * extra de valor "1" -- r8=0xBFFFFFFF (bit31=1, bit30=0, bit29=1,
     * resto 1 para no tocar nunca exactamente 0 en los 3 shifts que
     * hacen falta). Elias-gamma: r5 = (1<<1)|1 = 3. */
    {
        CpuState c = run(0xBFFFFFFFu, 0x02000100u);
        CHECK("escenario B: r5 = 3 (prefijo=1, extra=1)", c.r5, 3u);
        CHECK("escenario B: r8 tras 3 shifts", c.r8, 0xFFFFFFF8u);
        CHECK("escenario B: r0 sin tocar (no hubo recarga)", c.r0, 0x02000100u);
        CHECK("escenario B: retorna via lr", c.pc, 0x08020000u);
    }

    /* Escenario C: los 7 bits del prefijo son todos "1" -- r8=0xFFFFFFFF
     * (32 unos: los primeros 7 shifts siempre devuelven bit=1 sin
     * recargar). Satura el prefijo y salta a la lectura "de golpe" de
     * 7 bits mas (el cuerpo de FUN_080003ac, ahora una etiqueta interna
     * de esta misma funcion): r9 queda en 7, r8 tras los 7 shifts del
     * prefijo es 0xFFFFFF80, y el bloque de golpe extrae los 7 bits
     * siguientes (0x7F) combinandolos con el bit de prefijo:
     * r5 = (1<<7)|0x7F = 0xFF. */
    {
        CpuState c = run(0xFFFFFFFFu, 0x02000100u);
        CHECK("escenario C: r5 = 0xFF (prefijo saturado + 7 bits de golpe)", c.r5, 0xFFu);
        CHECK("escenario C: r9 = 7 (cantidad de bits leidos de golpe)", c.r9, 7u);
        CHECK("escenario C: r8 tras el shift de golpe", c.r8, 0xFFFFC000u);
        CHECK("escenario C: r0 sin tocar (no hizo falta recargar)", c.r0, 0x02000100u);
        CHECK("escenario C: retorna via lr", c.pc, 0x08020000u);
    }

    if (g_failures == 0) {
        printf("OK: func_08000334 es un lector de bitstream Elias-gamma "
               "(prefijo unario de hasta 7 bits + bits extra), confirmado "
               "en sus 3 caminos reales (terminador inmediato, terminador "
               "con bits extra, y prefijo saturado)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
