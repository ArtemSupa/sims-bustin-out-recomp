/* Test funcional del input real (src/runtime/input.c, séptimo
 * subsistema de la Fase 4). Cubre KEYINPUT (inversión real a
 * activa-en-bajo + bits altos sin uso siempre en 1) y KEYCNT (IRQ de
 * Keypad con las dos condiciones reales, OR y AND).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "irq.h"
#include "input.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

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

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);
    mem_write16(REG_IME, 1u);
    mem_write16(REG_IE, IRQ_KEYPAD);

    /* --- Nada presionado: KEYINPUT en todo 1s (activo-bajo). --- */
    input_set_keys(0u);
    CHECK("nada presionado: KEYINPUT = 0xFFFF", mem_read16(REG_KEYINPUT), 0xFFFFu);

    /* --- A + START presionados: esos 2 bits en 0, el resto en 1. --- */
    input_set_keys((uint16_t)(KEY_A | KEY_START));
    CHECK("A+START presionados: bits reales en 0, resto en 1",
          mem_read16(REG_KEYINPUT), (uint16_t)(~(KEY_A | KEY_START) & 0xFFFFu));
    check_true("bit de A en 0 (presionado)", (mem_read16(REG_KEYINPUT) & KEY_A) == 0);
    check_true("bit de B en 1 (no presionado)", (mem_read16(REG_KEYINPUT) & KEY_B) != 0);

    /* --- KEYCNT modo OR: alcanza con UNA de las seleccionadas. --- */
    mem_write16(REG_IF, 0xFFFFu);
    mem_write16(REG_KEYCNT, (uint16_t)(KEYCNT_IRQ_ENABLE | KEY_A | KEY_B)); /* OR, selecciona A y B */
    input_set_keys(KEY_A); /* solo A -- alcanza en modo OR */
    input_check_irq();
    CHECK("OR: alcanza con A solo -- IRQ levantada", mem_read16(REG_IF) & IRQ_KEYPAD, IRQ_KEYPAD);

    mem_write16(REG_IF, 0xFFFFu);
    input_set_keys(KEY_START); /* START no está seleccionada -- no dispara */
    input_check_irq();
    CHECK("OR: ninguna seleccionada presionada -- IRQ NO levantada",
          mem_read16(REG_IF) & IRQ_KEYPAD, 0u);

    /* --- KEYCNT modo AND: hacen falta TODAS las seleccionadas. --- */
    mem_write16(REG_IF, 0xFFFFu);
    mem_write16(REG_KEYCNT,
                (uint16_t)(KEYCNT_IRQ_ENABLE | KEYCNT_IRQ_COND_AND | KEY_A | KEY_B));
    input_set_keys(KEY_A); /* solo A -- NO alcanza en modo AND */
    input_check_irq();
    CHECK("AND: solo A de las 2 seleccionadas -- IRQ NO levantada",
          mem_read16(REG_IF) & IRQ_KEYPAD, 0u);

    mem_write16(REG_IF, 0xFFFFu);
    input_set_keys((uint16_t)(KEY_A | KEY_B)); /* A y B -- SI alcanza */
    input_check_irq();
    CHECK("AND: A y B presionadas (las 2 seleccionadas) -- IRQ levantada",
          mem_read16(REG_IF) & IRQ_KEYPAD, IRQ_KEYPAD);

    /* --- IRQ deshabilitada en KEYCNT: nunca dispara, aunque la
     * condición se cumpla. --- */
    mem_write16(REG_IF, 0xFFFFu);
    mem_write16(REG_KEYCNT, (uint16_t)(KEY_A)); /* sin KEYCNT_IRQ_ENABLE */
    input_set_keys(KEY_A);
    input_check_irq();
    CHECK("IRQ deshabilitada en KEYCNT: nunca dispara", mem_read16(REG_IF) & IRQ_KEYPAD, 0u);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: input real -- KEYINPUT con inversion activa-baja real, "
               "e IRQ de Keypad con las 2 condiciones reales (OR/AND)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
