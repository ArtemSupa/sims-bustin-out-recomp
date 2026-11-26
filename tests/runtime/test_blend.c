/* Test de los efectos especiales de color del PPU (src/runtime/blend.c).
 *
 * Dos clases de caso, a propósito:
 *
 *  (a) La fórmula pura contra GBATEK ("Color Special Effects"), incluidos
 *      los bordes: coeficiente 0 (identidad), 16 (saturación completa) y
 *      el saturado de valores mayores a 16.
 *
 *  (b) Valores MEDIDOS CONTRA HARDWARE REAL. No son constantes inventadas
 *      para que el test pase: salen de correr la ROM en BizHawk con
 *      cartucho limpio (`tools/trace/ppu_feature_probe.lua`) y comparar
 *      píxel a píxel contra nuestro framebuffer en el frame 40, donde el
 *      juego está a mitad del fundido de entrada con EVY=6. Ver
 *      docs/DECISIONS.md 2026-11-23. Dos de las sustituciones de color
 *      más frecuentes de ese frame se reproducen acá exactas.
 *
 * Y el comportamiento de `blend_apply_frame()` sobre un framebuffer
 * completo: la máscara de primer target de BLDCNT (el efecto se aplica
 * SOLO a las capas seleccionadas), y la deferencia explícita del alpha
 * blending.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "bg_render.h"
#include "blend.h"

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

/* Arma un BGR555 nativo a partir de los tres canales de 5 bits. */
static uint16_t rgb5(uint32_t r, uint32_t g, uint32_t b) {
    return (uint16_t)(r | (g << 5) | (b << 10));
}

static uint16_t g_fb[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
static uint8_t  g_layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];

int main(void) {
    /* ---------------------------------------------------------------
     * (a) Fórmula pura: Brightness Increase, I = I + (31-I)*EVY/16
     * --------------------------------------------------------------- */
    CHECK("brighten EVY=0 es la identidad (negro)",
          blend_brightness_increase(rgb5(0, 0, 0), 0), rgb5(0, 0, 0));
    CHECK("brighten EVY=0 es la identidad (color cualquiera)",
          blend_brightness_increase(rgb5(9, 3, 20), 0), rgb5(9, 3, 20));
    CHECK("brighten EVY=16 lleva el negro a blanco pleno",
          blend_brightness_increase(rgb5(0, 0, 0), 16), rgb5(31, 31, 31));
    CHECK("brighten EVY=16 deja el blanco en blanco",
          blend_brightness_increase(rgb5(31, 31, 31), 16), rgb5(31, 31, 31));
    /* 8 + (31-8)*8/16 = 8 + 11 = 19 (división entera, como el hardware). */
    CHECK("brighten EVY=8 sobre 8 da 19 (trunca, no redondea)",
          blend_brightness_increase(rgb5(8, 8, 8), 8), rgb5(19, 19, 19));
    /* GBATEK: coeficientes mayores a 16 se tratan como 16. */
    CHECK("brighten satura el coeficiente a 16 (EVY=31 == EVY=16)",
          blend_brightness_increase(rgb5(5, 10, 15), 31),
          blend_brightness_increase(rgb5(5, 10, 15), 16));

    /* Brightness Decrease, I = I - I*EVY/16 */
    CHECK("darken EVY=0 es la identidad",
          blend_brightness_decrease(rgb5(9, 3, 20), 0), rgb5(9, 3, 20));
    CHECK("darken EVY=16 lleva cualquier color a negro",
          blend_brightness_decrease(rgb5(31, 17, 4), 16), rgb5(0, 0, 0));
    CHECK("darken EVY=16 deja el negro en negro",
          blend_brightness_decrease(rgb5(0, 0, 0), 16), rgb5(0, 0, 0));
    /* 16 - 16*8/16 = 16 - 8 = 8. */
    CHECK("darken EVY=8 sobre 16 da 8",
          blend_brightness_decrease(rgb5(16, 16, 16), 8), rgb5(8, 8, 8));
    CHECK("darken satura el coeficiente a 16 (EVY=31 == EVY=16)",
          blend_brightness_decrease(rgb5(5, 10, 15), 31),
          blend_brightness_decrease(rgb5(5, 10, 15), 16));

    /* ---------------------------------------------------------------
     * (b) Valores medidos contra hardware real (BizHawk, frame 40,
     *     EVY=6). Ver cabecera de este archivo.
     * --------------------------------------------------------------- */
    /* Negro -> gris medio. En 8 bits el hardware mostró #5a5a5a, que es
     * exactamente 11 en 5 bits escalado a 8. */
    CHECK("hardware real: negro con EVY=6 da 11,11,11",
          blend_brightness_increase(rgb5(0, 0, 0), 6), rgb5(11, 11, 11));
    /* El color dominante de la pantalla de selección de idioma: el fondo
     * magenta oscuro. 8 bits #4a0042 == 5 bits (9,0,8); el hardware
     * mostró #8c5a84 == 5 bits (17,11,16). */
    CHECK("hardware real: el fondo (9,0,8) con EVY=6 da (17,11,16)",
          blend_brightness_increase(rgb5(9, 0, 8), 6), rgb5(17, 11, 16));

    /* ---------------------------------------------------------------
     * blend_apply_frame() sobre un framebuffer completo
     * --------------------------------------------------------------- */
    bus_init(ROM_PATH);

    const uint16_t base = rgb5(0, 0, 0);
    const uint16_t brightened = rgb5(11, 11, 11); /* mismo caso real de arriba */

    /* Caso 1: todas las capas como primer target (es lo que hace este
     * juego: BLDCNT=0x00bf). Todo el frame recibe el efecto. */
    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            g_fb[y][x] = base;
            g_layer[y][x] = BLEND_LAYER_BD;
        }
    }
    mem_write16(REG_BLDCNT, 0x00BFu); /* efecto 2 (brighten), target1 = las 6 capas */
    mem_write16(REG_BLDY, 6u);
    blend_apply_frame(g_fb, g_layer, NULL);
    CHECK("BLDCNT=0x00bf EVY=6: el backdrop se aclara", g_fb[0][0], brightened);
    CHECK("BLDCNT=0x00bf EVY=6: se aclara todo el frame, no solo el origen",
          g_fb[GBA_SCREEN_HEIGHT - 1][GBA_SCREEN_WIDTH - 1], brightened);

    /* Caso 2: EVY=0 (fundido terminado). No debe tocar nada. */
    g_fb[0][0] = base;
    mem_write16(REG_BLDY, 0u);
    blend_apply_frame(g_fb, g_layer, NULL);
    CHECK("EVY=0: el frame queda intacto", g_fb[0][0], base);

    /* Caso 3: máscara de primer target. Solo BG1 seleccionada (bit1):
     * un píxel de BG1 se aclara y uno de BG0 no. Es el comportamiento
     * documentado en GBATEK; este juego no lo ejercita, pero el
     * mecanismo tiene que ser correcto igual. */
    g_fb[10][10] = base; g_layer[10][10] = BLEND_LAYER_BG1;
    g_fb[10][11] = base; g_layer[10][11] = BLEND_LAYER_BG0;
    g_fb[10][12] = base; g_layer[10][12] = BLEND_LAYER_OBJ;
    mem_write16(REG_BLDCNT, (uint16_t)((BLEND_EFFECT_BRIGHTEN << BLDCNT_EFFECT_SHIFT) | 0x0002u));
    mem_write16(REG_BLDY, 6u);
    blend_apply_frame(g_fb, g_layer, NULL);
    CHECK("target1=BG1: el pixel de BG1 se aclara", g_fb[10][10], brightened);
    CHECK("target1=BG1: el pixel de BG0 NO se toca", g_fb[10][11], base);
    CHECK("target1=BG1: el pixel de OBJ NO se toca", g_fb[10][12], base);

    /* Caso 4: efecto 0 (ninguno) no hace nada aunque EVY sea alto. */
    g_fb[20][20] = base; g_layer[20][20] = BLEND_LAYER_BD;
    mem_write16(REG_BLDCNT, 0x003Fu); /* efecto 0, todas las capas */
    mem_write16(REG_BLDY, 16u);
    blend_apply_frame(g_fb, g_layer, NULL);
    CHECK("efecto 0 (ninguno): el frame queda intacto", g_fb[20][20], base);

    /* Caso 5: oscurecido real sobre todo el frame. */
    g_fb[30][30] = rgb5(16, 16, 16); g_layer[30][30] = BLEND_LAYER_BD;
    mem_write16(REG_BLDCNT, (uint16_t)((BLEND_EFFECT_DARKEN << BLDCNT_EFFECT_SHIFT) | 0x003Fu));
    mem_write16(REG_BLDY, 8u);
    blend_apply_frame(g_fb, g_layer, NULL);
    CHECK("efecto 3 (darken) EVY=8 sobre (16,16,16) da (8,8,8)",
          g_fb[30][30], rgb5(8, 8, 8));

    /* Caso 6: alpha blending está deferido a propósito -- tiene que
     * dejar el frame intacto (y avisar una vez por stderr), no producir
     * un color inventado. */
    g_fb[40][40] = base; g_layer[40][40] = BLEND_LAYER_BD;
    mem_write16(REG_BLDCNT, (uint16_t)((BLEND_EFFECT_ALPHA << BLDCNT_EFFECT_SHIFT) | 0x003Fu));
    mem_write16(REG_BLDALPHA, 0x0808u);
    mem_write16(REG_BLDY, 16u);
    blend_apply_frame(g_fb, g_layer, NULL);
    CHECK("efecto 1 (alpha, deferido): el frame queda intacto, no inventa color",
          g_fb[40][40], base);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: efectos de color -- formula de GBATEK (brighten/darken, "
               "bordes y saturacion del coeficiente), dos valores MEDIDOS "
               "contra hardware real con EVY=6, mascara de primer target "
               "de BLDCNT, y alpha blending deferido sin inventar color\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
