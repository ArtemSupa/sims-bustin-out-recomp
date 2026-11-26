/* Test de las ventanas del PPU (src/runtime/window.c).
 *
 * Casos elegidos con dos criterios: las reglas de GBATEK ("LCD I/O
 * Window Feature"), y los valores que este juego escribe DE VERDAD --
 * medidos en hardware real con `tools/trace/ppu_feature_probe.lua`
 * sobre las pantallas de nombre y personalizacion del Sim (ver
 * docs/DECISIONS.md 2026-11-25).
 *
 * Lo mas importante que cubre: el caso borde X1>X2. No es teorico --
 * este juego escribe `WIN1H=0x1100` (x1=17, x2=0), y GBATEK dice que
 * eso se interpreta como X2=240, o sea "desde 17 hasta el borde
 * derecho". Si se tomara literal (17..0 = vacio) la ventana quedaria
 * sin nada adentro y media UI desapareceria.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "ppu.h"
#include "bg_render.h"
#include "window.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

static int g_failures = 0;
#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        uint32_t a_ = (uint32_t)(actual);                                    \
        uint32_t e_ = (uint32_t)(expected);                                  \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=0x%02X, esperado=0x%02X)\n", desc, a_, e_); \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static uint8_t g_mask[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];

int main(void) {
    bus_init(ROM_PATH);

    /* --- Sin ventanas habilitadas: todo visible, sin excepciones.
     * Este es el camino que recorren todas las pantallas iniciales del
     * juego, asi que tiene que quedar EXACTAMENTE como antes de que
     * este modulo existiera. --- */
    mem_write16(REG_DISPCNT, 0x1F40u); /* modo0, varios BG + OBJ, sin ventanas */
    mem_write16(REG_WININ, 0x0000u);   /* a proposito en cero: debe ignorarse */
    mem_write16(REG_WINOUT, 0x0000u);
    memset(g_mask, 0xAA, sizeof(g_mask));
    window_build_mask(g_mask);
    CHECK("sin ventanas: esquina (0,0) todo visible", g_mask[0][0], WIN_MASK_ALL);
    CHECK("sin ventanas: centro todo visible", g_mask[80][120], WIN_MASK_ALL);
    CHECK("sin ventanas: esquina opuesta todo visible",
          g_mask[GBA_SCREEN_HEIGHT - 1][GBA_SCREEN_WIDTH - 1], WIN_MASK_ALL);

    /* --- WIN1 rectangular normal. Valores del juego real:
     * WININ=0x3f00 (los 6 bits en la mitad ALTA = WIN1), WINOUT=0x003c. --- */
    mem_write16(REG_DISPCNT, 0x5C40u); /* WIN1 habilitada (bit14) */
    mem_write16(REG_WININ, 0x3F00u);   /* dentro de WIN1: las 6 capas */
    mem_write16(REG_WINOUT, 0x003Cu);  /* afuera: BG2,BG3,OBJ,efectos (no BG0/BG1) */
    mem_write16(REG_WIN1H, (uint16_t)((20u << 8) | 100u)); /* x: [20,100) */
    mem_write16(REG_WIN1V, (uint16_t)((10u << 8) | 50u));  /* y: [10,50)  */
    window_build_mask(g_mask);
    CHECK("WIN1: adentro usa WININ(alto)", g_mask[30][60], 0x3Fu);
    CHECK("WIN1: afuera por X usa WINOUT", g_mask[30][10], 0x3Cu);
    CHECK("WIN1: afuera por Y usa WINOUT", g_mask[5][60], 0x3Cu);
    CHECK("WIN1: borde izquierdo/superior INCLUSIVE", g_mask[10][20], 0x3Fu);
    CHECK("WIN1: borde derecho EXCLUSIVE (x=100 ya es afuera)", g_mask[30][100], 0x3Cu);
    CHECK("WIN1: borde inferior EXCLUSIVE (y=50 ya es afuera)", g_mask[50][60], 0x3Cu);

    /* --- Caso borde X1>X2 (GBATEK: se interpreta como X2=240). Valor
     * REAL que escribe este juego: WIN1H=0x1100. --- */
    mem_write16(REG_WIN1H, 0x1100u);                        /* x1=17, x2=0 */
    mem_write16(REG_WIN1V, (uint16_t)((0u << 8) | 160u));   /* toda la altura */
    window_build_mask(g_mask);
    CHECK("X1>X2: antes de x1 es afuera", g_mask[80][16], 0x3Cu);
    CHECK("X1>X2: desde x1 es adentro", g_mask[80][17], 0x3Fu);
    CHECK("X1>X2: llega hasta el borde derecho",
          g_mask[80][GBA_SCREEN_WIDTH - 1], 0x3Fu);

    /* --- Caso borde X2>240 (GBATEK: se recorta a 240). Valor REAL:
     * WIN1H=0x13f0 -> x1=19, x2=240. --- */
    mem_write16(REG_WIN1H, 0x13F0u);
    window_build_mask(g_mask);
    CHECK("X2=240: desde x1 es adentro", g_mask[80][19], 0x3Fu);
    CHECK("X2=240: el ultimo pixel es adentro",
          g_mask[80][GBA_SCREEN_WIDTH - 1], 0x3Fu);
    CHECK("X2=240: antes de x1 sigue afuera", g_mask[80][18], 0x3Cu);

    /* --- Prioridad: WIN0 gana sobre WIN1 donde se solapan (GBATEK). --- */
    mem_write16(REG_DISPCNT, 0x7C40u); /* WIN0 (bit13) + WIN1 (bit14) */
    mem_write16(REG_WININ, (uint16_t)((0x3Fu << 8) | 0x03u)); /* WIN0: solo BG0/BG1 */
    mem_write16(REG_WINOUT, 0x0000u);
    mem_write16(REG_WIN0H, (uint16_t)((50u << 8) | 150u));
    mem_write16(REG_WIN0V, (uint16_t)((50u << 8) | 150u));
    mem_write16(REG_WIN1H, (uint16_t)((0u << 8) | 240u));
    mem_write16(REG_WIN1V, (uint16_t)((0u << 8) | 160u));
    window_build_mask(g_mask);
    CHECK("solape: gana WIN0", g_mask[100][100], 0x03u);
    CHECK("fuera de WIN0 pero dentro de WIN1: gana WIN1", g_mask[10][10], 0x3Fu);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: ventanas del PPU -- sin ventanas no cambia nada, rectangulo "
               "de WIN1 con bordes inclusive/exclusive, los dos casos borde "
               "REALES de este juego (X1>X2 y X2>240), y prioridad WIN0>WIN1\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
