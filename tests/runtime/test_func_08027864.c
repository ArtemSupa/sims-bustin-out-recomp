/* Test funcional de generated/func_08027864.c (120 bytes): el
 * allocador tipo "malloc" sobre el sub-pool ya confirmado de
 * FUN_08027b20 (arreglo en 0x03001dc0, contador en 0x03001dd0).
 *
 * Dado `tamanio`:
 *   redondea a multiplo de 16 hacia arriba.
 *   recorre los pools (indice 0..contador-1): por cada uno, el
 *   puntero libre actual es `*(0x03001dc0 + 4 + indice*16)`
 *   (`entry[indice].word1`); si es 0, pasa al siguiente pool; si no,
 *   recorre la CADENA de sub-chunks de ESE pool via `*(chunk+8)`
 *   (siguiente), preguntando a `FUN_08027b68(chunk, indice)` (sin
 *   investigar -- devuelve el espacio libre disponible desde ese
 *   chunk) hasta encontrar uno con espacio suficiente.
 *   Si lo encuentra Y sobra espacio (`tamanio < disponible`, no
 *   exacto): arma un "resto" en `chunk + tamanio + 0x10` y lo empalma
 *   en las 2 listas enlazadas intrusivas del nodo via
 *   `FUN_08027b88`/`FUN_08027b9c` (sin investigar).
 *   En AMBOS casos (con o sin resto): desempalma el chunk de la lista
 *   de su pool via `FUN_08027c00(chunk, indice)` (sin investigar),
 *   marca `chunk+0x8 = indice`, `chunk+0xc = -1` (sentinela "en uso"),
 *   y retorna `chunk + 0x10` (el puntero util, despues del header de
 *   16 bytes).
 *   Si ningun pool tiene espacio: retorna 0.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027864(CpuState *cpu);

extern int g_08027b68_call_count;
extern uint32_t g_08027b68_arg_r0_history[];
extern uint32_t g_08027b68_arg_r1_history[];
extern uint32_t g_08027b68_return_value;
extern int g_08027b88_call_count;
extern uint32_t g_08027b88_arg_r0_history[];
extern uint32_t g_08027b88_arg_r1_history[];
extern int g_08027b9c_call_count;
extern int g_08027c00_call_count;
extern uint32_t g_08027c00_arg_r0_history[];
extern uint32_t g_08027c00_arg_r1_history[];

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

static void reset(void) {
    g_08027b68_call_count = 0;
    g_08027b88_call_count = 0;
    g_08027b9c_call_count = 0;
    g_08027c00_call_count = 0;
}

int main(void) {
    const uint32_t pool_base = 0x03001dc0u;
    const uint32_t counter = 0x03001dd0u;
    const uint32_t P = 0x02001010u;

    /* Caso 1: hay espacio de sobra -> se parte el chunk (split). */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08027c60u | 1u;

        mem_write32(counter, 1u);
        mem_write32(pool_base + 0x4u, P); /* entry[0].word1 = P */
        mem_write8(P + 0x8u, 0xCCu);
        mem_write8(P + 0xCu, 0xCCu);

        reset();
        g_08027b68_return_value = 4064u; /* mucho espacio libre */
        cpu.r0 = 100u;
        func_08027864(&cpu);

        const uint32_t size_rounded = 112u; /* round_up_16(100) */
        const uint32_t remainder = P + size_rounded + 0x10u;

        CHECK("caso1: FUN_08027b68(P, indice=0)", g_08027b68_call_count, 1);
        CHECK("caso1: arg r0=P", g_08027b68_arg_r0_history[0], P);
        CHECK("caso1: arg r1=indice 0", g_08027b68_arg_r1_history[0], 0u);
        CHECK("caso1: hay split -> FUN_08027b88(P, resto)", g_08027b88_call_count, 1);
        CHECK("caso1: FUN_08027b88 arg r0=P", g_08027b88_arg_r0_history[0], P);
        CHECK("caso1: FUN_08027b88 arg r1=resto", g_08027b88_arg_r1_history[0], remainder);
        CHECK("caso1: FUN_08027b9c tambien llamada (split)", g_08027b9c_call_count, 1);
        CHECK("caso1: FUN_08027c00(P, indice=0)", g_08027c00_call_count, 1);
        CHECK("caso1: FUN_08027c00 arg r0=P", g_08027c00_arg_r0_history[0], P);
        CHECK("caso1: FUN_08027c00 arg r1=indice 0", g_08027c00_arg_r1_history[0], 0u);
        CHECK("caso1: *(P+8) = indice (0)", mem_read32(P + 0x8u), 0u);
        CHECK("caso1: *(P+0xc) = -1 (sentinela en uso)", mem_read32(P + 0xCu), 0xFFFFFFFFu);
        CHECK("caso1: retorna P+0x10", cpu.r0, P + 0x10u);
        CHECK("caso1: pc = lr sin bit de Thumb", cpu.pc, 0x08027c60u);
        CHECK("caso1: sp restaurado", cpu.sp, 0x03007f00u);
    }

    /* Caso 2: el espacio disponible es EXACTO -> sin split. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08027c60u | 1u;

        mem_write32(counter, 1u);
        mem_write32(pool_base + 0x4u, P);

        reset();
        g_08027b68_return_value = 112u; /* exactamente el tamanio redondeado */
        cpu.r0 = 100u;
        func_08027864(&cpu);

        CHECK("caso2: sin split -> FUN_08027b88 NO se llama", g_08027b88_call_count, 0);
        CHECK("caso2: sin split -> FUN_08027b9c NO se llama", g_08027b9c_call_count, 0);
        CHECK("caso2: FUN_08027c00 si se llama (siempre)", g_08027c00_call_count, 1);
        CHECK("caso2: retorna P+0x10 igual", cpu.r0, P + 0x10u);
    }

    /* Caso 3: ningun pool tiene espacio suficiente -> retorna 0. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08027c60u | 1u;

        mem_write32(counter, 1u);
        mem_write32(pool_base + 0x4u, P);
        mem_write32(P + 0x8u, 0u); /* fin de la cadena de ese pool */

        reset();
        g_08027b68_return_value = 10u; /* menos que el tamanio pedido */
        cpu.r0 = 100u;
        func_08027864(&cpu);

        CHECK("caso3: no alcanza -> retorna 0", cpu.r0, 0u);
        CHECK("caso3: FUN_08027c00 NO se llama (no hubo allocacion)", g_08027c00_call_count, 0);
    }

    /* Caso 4: contador en 0 -> retorna 0 sin tocar nada. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08027c60u | 1u;

        mem_write32(counter, 0u);
        reset();
        cpu.r0 = 100u;
        func_08027864(&cpu);

        CHECK("caso4: contador=0 -> retorna 0", cpu.r0, 0u);
        CHECK("caso4: FUN_08027b68 NO se llama", g_08027b68_call_count, 0);
    }

    if (g_failures == 0) {
        printf("OK: func_08027864 es un allocador tipo malloc sobre el sub-pool de FUN_08027b20 (busca espacio, splitea si sobra, marca el chunk como usado), igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
