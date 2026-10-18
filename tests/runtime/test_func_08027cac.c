/* Test funcional de generated/func_08027cac.c: la funcion que `main`
 * llama condicionalmente dentro de su bucle de catch-up (ver
 * test_func_08025c0c.c y docs/HARDWARE.md) cuando la diferencia entre
 * "target" y "current" supera el tope. Toca directo el mismo bloque de
 * estado global en IWRAM que usa `main` (0x03004280..), confirmando que
 * es un unico struct/bloque compartido, no varias direcciones sueltas:
 *
 *   - +0x30 (0x030042B0, relativo a *(0x03004280)): contador, +1 cada vez.
 *   - 0x03004344: otro contador independiente (no relativo al puntero de
 *     struct, es una direccion fija), +1 cada vez.
 *   - 0x03004310 (el flag que `main` deja en 0): recibe TRES operaciones
 *     en cadena, solo si una condicion (el valor que devuelve
 *     FUN_08027e20) es verdadera: OR 0x10; despues AND 0xFFFFF7FF (limpia
 *     el bit 0x800); despues AND (0 - 0x11). Esta ultima (y la mascara de
 *     0x03004390 mas abajo) viene de un `neg`/`rsb` real en el ensamblador
 *     original (negacion aritmetica de dos complementos), NO de un `bic`
 *     bitwise -- `0 - 0x11` = `0xFFFFFFEF`, que limpia SOLO el bit 0x10,
 *     no los bits 0x10 Y 0x01 como "bitwise NOT de 0x11" daria. Ojo con
 *     esta distincion al leer p-code con literales chicos tipo 0x11/0x81:
 *     casi siempre son el operando de un `neg` para despues hacer `AND`,
 *     no una mascara bitwise directa.
 *   - Bajo la misma condicion, rota 24 bytes entre tres ubicaciones:
 *     0x03004350 -> 0x03004370 (copia directa) y 0x03004390 -> 0x03004350
 *     (copia que pisa el origen anterior DESPUES de que ya se copio a
 *     0x03004370 -- por eso no se pierde nada). El primer word de
 *     0x03004390 tambien se enmascara ANTES de la rotacion con
 *     `AND (0 - 0x81)` = `AND 0xFFFFFF7F` (limpia SOLO el bit 0x80, por
 *     la misma razon de arriba), asi que el valor que termina copiado ya
 *     viene enmascarado.
 *
 * No se investiga que hacen las 11 funciones que llama (quedan sin
 * nombrar, ver tests/runtime/frame_update_subsystem_stubs.c) ni el
 * camino donde la condicion es falsa (mas simple: se salta todo este
 * bloque y va directo a incrementar el contador de 0x03004344 -- se leyo
 * en el p-code pero no se escribio un segundo test para ese camino, para
 * no sobre-extender esta tarea).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027cac(CpuState *cpu);

extern uint32_t g_frame_call_history[];
extern int g_frame_call_count;
extern uint32_t g_ret_08027e20;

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

static const uint32_t EXPECTED_HISTORY[] = {
    0x0803d6c0u, 0x08027e20u, 0x08027ea4u, 0x08027e44u, 0x0801f168u,
    0x08027e7cu, 0x08001168u, 0x0800d17cu, 0x080489c4u, 0x080117d4u,
    0x0802d054u,
};
#define EXPECTED_HISTORY_COUNT (sizeof(EXPECTED_HISTORY) / sizeof(EXPECTED_HISTORY[0]))

int main(void) {
    static CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));

    g_frame_call_count = 0;
    g_ret_08027e20 = 1; /* fuerza la rama "condicion verdadera" */

    const uint32_t state_ptr_slot = 0x03004280u;
    const uint32_t struct_addr = 0x03005000u;
    const uint32_t frame_counter_addr = 0x03004344u;
    const uint32_t flag_addr = 0x03004310u;
    const uint32_t src_a = 0x03004350u; /* copiado -> dest_b */
    const uint32_t dest_b = 0x03004370u;
    const uint32_t src_c = 0x03004390u; /* copiado -> src_a (pisa src_a DESPUES) */

    mem_write32(state_ptr_slot, struct_addr);
    mem_write32(struct_addr + 0x30u, 100u);
    mem_write32(frame_counter_addr, 7u);
    mem_write32(flag_addr, 0x802u);

    const uint32_t src_a_initial[6] = {
        0xAAAAAAAAu, 0xBBBBBBBBu, 0xCCCCCCCCu, 0xDDDDDDDDu, 0xEEEEEEEEu, 0xFFFFFFFFu,
    };
    for (int i = 0; i < 6; i++) {
        mem_write32(src_a + (uint32_t)i * 4u, src_a_initial[i]);
    }
    const uint32_t src_c_initial[6] = {
        0x00000081u, 0x22222222u, 0x33333333u, 0x44444444u, 0x55555555u, 0x66666666u,
    };
    for (int i = 0; i < 6; i++) {
        mem_write32(src_c + (uint32_t)i * 4u, src_c_initial[i]);
    }

    cpu.sp = 0x03007f00u;

    func_08027cac(&cpu);

    CHECK("cantidad de llamadas (11 subsistemas)",
          (uint32_t)g_frame_call_count, EXPECTED_HISTORY_COUNT);
    if ((uint32_t)g_frame_call_count == EXPECTED_HISTORY_COUNT) {
        for (uint32_t i = 0; i < EXPECTED_HISTORY_COUNT; i++) {
            if (g_frame_call_history[i] != EXPECTED_HISTORY[i]) {
                printf("FAIL: orden de llamada #%u (obtenido=0x%08X, esperado=0x%08X)\n",
                       i, g_frame_call_history[i], EXPECTED_HISTORY[i]);
                g_failures++;
            }
        }
    }

    CHECK("contador en struct+0x30 incrementado (100 -> 101)",
          mem_read32(struct_addr + 0x30u), 101u);
    CHECK("contador fijo 0x03004344 incrementado (7 -> 8)",
          mem_read32(frame_counter_addr), 8u);
    CHECK("flag 0x03004310: ((0x802|0x10) & 0xFFFFF7FF) & (0-0x11) = 0x02",
          mem_read32(flag_addr), 0x02u);

    CHECK("dest_b word0 = src_a_initial[0] (copia 0x03004350->0x03004370)",
          mem_read32(dest_b + 0u), src_a_initial[0]);
    CHECK("dest_b word5 = src_a_initial[5]",
          mem_read32(dest_b + 20u), src_a_initial[5]);

    CHECK("src_a word0 = src_c_initial[0] enmascarado (0x81 & (0-0x81) = 0x01)",
          mem_read32(src_a + 0u), 0x01u);
    CHECK("src_a word1 = src_c_initial[1] (0x22222222, sin mascara)",
          mem_read32(src_a + 4u), src_c_initial[1]);
    CHECK("src_a word5 = src_c_initial[5]",
          mem_read32(src_a + 20u), src_c_initial[5]);
    CHECK("src_c word0 quedo enmascarado (0x81 & (0-0x81) = 0x01, visible tambien ahi)",
          mem_read32(src_c + 0u), 0x01u);

    if (g_failures == 0) {
        printf("OK: func_08027cac actualiza los contadores/flags/buffers del bloque de estado global igual que el hardware real\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
