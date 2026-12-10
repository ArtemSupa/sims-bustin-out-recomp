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

    /* --- CADA bit en su lugar, contra la tabla de GBATEK ---
     *
     * Esto no estaba, y por eso L y R estuvieron INVERTIDOS desde la
     * Fase 4 hasta el 2026-12-09 sin que nadie lo notara: el test de
     * arriba solo ejercitaba A, B y START, asi que los dos bits
     * equivocados nunca se miraron.
     *
     * GBATEK, "Keypad Input", KEYINPUT (4000130h):
     *   0 A, 1 B, 2 Select, 3 Start, 4 Right, 5 Left, 6 Up, 7 Down,
     *   8 Button R, 9 Button L
     *
     * El orden de R y L es contraintuitivo (en la consola L esta a la
     * izquierda y uno espera que vaya primero), que es justo por lo que
     * hay que fijarlo con un test y no confiar en la memoria. */
    static const struct { uint16_t bit; const char *nombre; } BITS[] = {
        { UINT16_C(0x0001), "bit0 = A" },
        { UINT16_C(0x0002), "bit1 = B" },
        { UINT16_C(0x0004), "bit2 = Select" },
        { UINT16_C(0x0008), "bit3 = Start" },
        { UINT16_C(0x0010), "bit4 = Right" },
        { UINT16_C(0x0020), "bit5 = Left" },
        { UINT16_C(0x0040), "bit6 = Up" },
        { UINT16_C(0x0080), "bit7 = Down" },
        { UINT16_C(0x0100), "bit8 = R (GBATEK: R antes que L)" },
        { UINT16_C(0x0200), "bit9 = L" },
    };
    static const uint16_t ESPERADOS[] = {
        KEY_A, KEY_B, KEY_SELECT, KEY_START,
        KEY_RIGHT, KEY_LEFT, KEY_UP, KEY_DOWN,
        KEY_R, KEY_L,
    };
    for (size_t i = 0; i < sizeof(BITS) / sizeof(BITS[0]); i++) {
        CHECK(BITS[i].nombre, ESPERADOS[i], BITS[i].bit);
        /* Y que de verdad llegue a KEYINPUT en ese bit, no solo que el
         * #define valga eso. */
        input_set_keys(ESPERADOS[i]);
        check_true(BITS[i].nombre,
                   (mem_read16(REG_KEYINPUT) & BITS[i].bit) == 0 &&
                   (uint16_t)(~mem_read16(REG_KEYINPUT) & KEY_ALL_MASK) == BITS[i].bit);
    }
    input_set_keys((uint16_t)(KEY_A | KEY_START));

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
