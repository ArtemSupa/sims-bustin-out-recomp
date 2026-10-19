/* Test funcional de generated/func_08000618.c (562 bytes, ~1427 lineas
 * generadas) -- el orquestador mas grande de todo el barrido de "todo
 * lo que falte". Resuelto con el mismo arnes instrumentado (printf
 * temporales, nunca commiteado) que FUN_0801155c, mas sondeo empirico
 * directo para cada condicion de activacion, dado el tamanio real
 * (orquesta 9 subsistemas sin investigar + 2 trampolines "bx r9"/
 * "bx r10" ya confirmados como reales).
 *
 * **Estructura confirmada (dado (r0=puntero_header, r1=modo)):**
 *   bit `0x10008` de `*(0x03004310)` (el MISMO flag compartido de
 *   FUN_08027cac/FUN_0803d6c0/FUN_0803a41c) selecciona cual de DOS
 *   listas enlazadas recorrer:
 *     ==8: lista en `header+0x0` (siguiente en nodo+0x0)
 *     !=8: lista en `header+0x4` (siguiente en nodo+0x4)
 *   En ambos casos, por cada nodo: `FUN_08001ccc(nodo, modo)` (sin
 *   investigar -- confirmada como un dispatcher de 242 bytes que
 *   enruta por tipo de nodo a ~10 sub-handlers propios, el NIVEL de
 *   anidamiento donde este barrido se detiene).
 *
 *   Despues, SIEMPRE recorre de nuevo `header+0x0` (una lista
 *   SEPARADA, de "objetos a actualizar"): por nodo, si `nodo+0x94 !=
 *   0` llama a `FUN_080031e4(nodo)`; SIEMPRE copia `nodo+0x20/+0x24`
 *   a `nodo+0x18/+0x1c` y llama a `FUN_080034d8(nodo)`.
 *
 *   Vuelve a recorrer `header+0x0` UNA TERCERA VEZ: si
 *   `(*(nodo+0xc) & 0x1003) == 0x1001`, llama a `FUN_08003248(nodo)`.
 *
 *   Si `modo == 1`: llama a `FUN_0804cd18` (trampolin real "bx r10").
 *   SIEMPRE llama a `FUN_080305e4()` (sin argumentos relevantes).
 *
 *   Si `modo == 1`: recorre el arreglo global en `0x03002700`
 *   (cantidad en `0x030015b8`) llamando a `FUN_08031164(indice)` por
 *   cada entrada con bit `0x40000000` de `*(entrada+0xc)` puesto;
 *   despues un loop FIJO de 3 vueltas (indice 0..2) llama a
 *   `FUN_08031164(indice)` sin condicion.
 *
 *   `FUN_0802d010()` se llama cuando el bit `0x100` de
 *   `*(entrada+0xc)` esta puesto (confirmado junto con el caso modo==1
 *   de arriba).
 *
 * **Hallazgo real importante: dos contadores globales compartidos,
 * `*(0x03002ca8)` y `*(0x030024f8)`, se ponen en 0 por ESTA MISMA
 * funcion al principio (housekeeping), y gatean `FUN_08002c98`, las 3
 * llamadas a `FUN_080023e8`, y la condicion de `FUN_0804cd18` que
 * depende de `0x03002ca8` siendo > 0.** Confirmado que NINGUNA
 * escritura a esas direcciones ocurre en el cuerpo propio de
 * `FUN_08000618`, y que `FUN_08001ccc` (la unica dependencia llamada
 * ANTES de esos chequeos) TAMPOCO las escribe en su propio cuerpo --
 * verificado leyendo sus 685 lineas completas. Esto implica que el
 * valor real se puebla DENTRO de uno de los ~10 sub-handlers sin
 * investigar de `FUN_08001ccc` (otro nivel de anidamiento, fuera del
 * alcance razonable de esta funcion). Por eso estas 4 llamadas NO se
 * prueban aca -- no se puede activar su condicion sin inventar un
 * efecto secundario de una dependencia sin investigar (CLAUDE.md
 * principio 2: nunca fabricar comportamiento no verificado).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "dispatch.h"

extern void func_08000618(CpuState *cpu);

extern int g_08001ccc_call_count;
extern uint32_t g_08001ccc_arg_r0_history[];
extern uint32_t g_08001ccc_arg_r1_history[];
extern int g_080031e4_call_count;
extern int g_080034d8_call_count;
extern int g_08003248_call_count;
extern int g_080305e4_call_count;
extern int g_08031164_call_count;
extern int g_0802d010_call_count;
extern int g_08002c98_call_count;
extern int g_080023e8_call_count;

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

static void reset_counters(void) {
    g_08001ccc_call_count = 0;
    g_080031e4_call_count = 0;
    g_080034d8_call_count = 0;
    g_08003248_call_count = 0;
    g_080305e4_call_count = 0;
    g_08031164_call_count = 0;
    g_0802d010_call_count = 0;
    g_08002c98_call_count = 0;
    g_080023e8_call_count = 0;
}

int main(void) {
    const uint32_t header = 0x02020000u;

    /* Caso 1: mask &0x10008 == 8 -> recorre la lista en header+0x0
     * (siguiente en nodo+0x0), 2 nodos. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08000900u | 1u;

        mem_write32(0x03004310u, 8u);
        mem_write32(header + 0x0u, 0x02001000u);
        mem_write32(0x02001000u + 0x0u, 0x02002000u);
        mem_write32(0x02002000u + 0x0u, 0u);

        reset_counters();
        cpu.r0 = header;
        cpu.r1 = 0u;
        func_08000618(&cpu);

        CHECK("caso1: FUN_08001ccc llamado 2 veces (lista en +0x0)", (uint32_t)g_08001ccc_call_count, 2u);
        CHECK("caso1: nodo 1", g_08001ccc_arg_r0_history[0], 0x02001000u);
        CHECK("caso1: nodo 2", g_08001ccc_arg_r0_history[1], 0x02002000u);
        CHECK("caso1: FUN_080305e4 llamado 1 vez (incondicional)", (uint32_t)g_080305e4_call_count, 1u);
        CHECK("caso1: pc = lr sin bit de Thumb", cpu.pc, 0x08000900u);
        CHECK("caso1: sp restaurado", cpu.sp, 0x03007f00u);
    }

    /* Caso 2: mask &0x10008 != 8 -> recorre la lista en header+0x4
     * (siguiente en nodo+0x4), 2 nodos. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08000900u | 1u;

        mem_write32(0x03004310u, 0u);
        mem_write32(header + 0x4u, 0x02001000u);
        mem_write32(0x02001000u + 0x4u, 0x02002000u);
        mem_write32(0x02002000u + 0x4u, 0u);

        reset_counters();
        cpu.r0 = header;
        cpu.r1 = 0u;
        func_08000618(&cpu);

        CHECK("caso2: FUN_08001ccc llamado 2 veces (lista en +0x4)", (uint32_t)g_08001ccc_call_count, 2u);
        CHECK("caso2: nodo 1", g_08001ccc_arg_r0_history[0], 0x02001000u);
        CHECK("caso2: nodo 2", g_08001ccc_arg_r0_history[1], 0x02002000u);
    }

    /* Caso 3: modo==1, con los 3 recorridos adicionales de header+0x0
     * y el arreglo global poblados para activar
     * FUN_080031e4/FUN_080034d8/FUN_08003248/FUN_08031164(x4)/
     * FUN_0802d010. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08000900u | 1u;

        mem_write32(0x03004310u, 0u); /* lista en +0x4 (vacia, no importa aca) */
        mem_write32(header + 0x4u, 0u);

        const uint32_t nodeC = 0x02003000u;
        mem_write32(header + 0x0u, nodeC);
        mem_write32(nodeC + 0x0u, 0u);            /* 1 solo nodo */
        mem_write32(nodeC + 0x94u, 0x12345678u);   /* !=0 -> FUN_080031e4 */
        mem_write32(nodeC + 0x20u, 0xAAAAAAAAu);
        mem_write32(nodeC + 0x24u, 0xBBBBBBBBu);
        mem_write32(nodeC + 0xCu, 0x1001u);        /* &0x1003==0x1001 -> FUN_08003248 */

        const uint32_t entry = 0x02005000u;
        mem_write32(0x030015b8u, 1u);     /* cantidad real = 1 */
        mem_write32(0x03002700u, entry);  /* arreglo real, entrada 0 */
        mem_write32(entry + 0xCu, 0x40000100u); /* bit0x40000000 -> FUN_08031164; bit0x100 -> FUN_0802d010 */

        reset_counters();
        cpu.r0 = header;
        cpu.r1 = 1u; /* modo == 1 */
        cpu.r10 = 0x0801f944u | 1u;
        func_08000618(&cpu);

        CHECK("caso3: FUN_080031e4 llamado 1 vez (nodo+0x94 != 0)", (uint32_t)g_080031e4_call_count, 1u);
        CHECK("caso3: FUN_080034d8 llamado 1 vez (incondicional por nodo)", (uint32_t)g_080034d8_call_count, 1u);
        CHECK("caso3: campo copiado nodo+0x18 = nodo+0x20", mem_read32(nodeC + 0x18u), 0xAAAAAAAAu);
        CHECK("caso3: campo copiado nodo+0x1c = nodo+0x24", mem_read32(nodeC + 0x1Cu), 0xBBBBBBBBu);
        CHECK("caso3: FUN_08003248 llamado 1 vez (mascara 0x1003==0x1001)", (uint32_t)g_08003248_call_count, 1u);
        CHECK("caso3: FUN_080305e4 llamado 1 vez", (uint32_t)g_080305e4_call_count, 1u);
        CHECK("caso3: FUN_08031164 llamado 4 veces (1 por bit0x40000000 + 3 del loop fijo)", (uint32_t)g_08031164_call_count, 4u);
        CHECK("caso3: FUN_0802d010 llamado 1 vez (bit0x100)", (uint32_t)g_0802d010_call_count, 1u);
        CHECK("caso3: pc = lr sin bit de Thumb", cpu.pc, 0x08000900u);
        CHECK("caso3: sp restaurado", cpu.sp, 0x03007f00u);
    }

    if (g_failures == 0) {
        printf("OK: func_08000618 orquesta sus 9 subsistemas y 2 recorridos de lista segun el modo y los flags globales, igual que el pcode original (4 llamadas -- FUN_08002c98/FUN_080023e8 x3/FUN_0804cd18 -- quedan documentadas como no activables sin investigar FUN_08001ccc)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
