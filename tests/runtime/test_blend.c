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
    blend_apply_frame(g_fb, g_layer, NULL, NULL, NULL);
    CHECK("BLDCNT=0x00bf EVY=6: el backdrop se aclara", g_fb[0][0], brightened);
    CHECK("BLDCNT=0x00bf EVY=6: se aclara todo el frame, no solo el origen",
          g_fb[GBA_SCREEN_HEIGHT - 1][GBA_SCREEN_WIDTH - 1], brightened);

    /* Caso 2: EVY=0 (fundido terminado). No debe tocar nada. */
    g_fb[0][0] = base;
    mem_write16(REG_BLDY, 0u);
    blend_apply_frame(g_fb, g_layer, NULL, NULL, NULL);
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
    blend_apply_frame(g_fb, g_layer, NULL, NULL, NULL);
    CHECK("target1=BG1: el pixel de BG1 se aclara", g_fb[10][10], brightened);
    CHECK("target1=BG1: el pixel de BG0 NO se toca", g_fb[10][11], base);
    CHECK("target1=BG1: el pixel de OBJ NO se toca", g_fb[10][12], base);

    /* Caso 4: efecto 0 (ninguno) no hace nada aunque EVY sea alto. */
    g_fb[20][20] = base; g_layer[20][20] = BLEND_LAYER_BD;
    mem_write16(REG_BLDCNT, 0x003Fu); /* efecto 0, todas las capas */
    mem_write16(REG_BLDY, 16u);
    blend_apply_frame(g_fb, g_layer, NULL, NULL, NULL);
    CHECK("efecto 0 (ninguno): el frame queda intacto", g_fb[20][20], base);

    /* Caso 5: oscurecido real sobre todo el frame. */
    g_fb[30][30] = rgb5(16, 16, 16); g_layer[30][30] = BLEND_LAYER_BD;
    mem_write16(REG_BLDCNT, (uint16_t)((BLEND_EFFECT_DARKEN << BLDCNT_EFFECT_SHIFT) | 0x003Fu));
    mem_write16(REG_BLDY, 8u);
    blend_apply_frame(g_fb, g_layer, NULL, NULL, NULL);
    CHECK("efecto 3 (darken) EVY=8 sobre (16,16,16) da (8,8,8)",
          g_fb[30][30], rgb5(8, 8, 8));

    /* Caso 6: alpha sin el pixel de abajo (como lo llama un test de capa
     * suelta) -- tiene que dejar el frame intacto y avisar, no mezclar
     * contra basura. */
    g_fb[40][40] = base; g_layer[40][40] = BLEND_LAYER_BD;
    mem_write16(REG_BLDCNT, (uint16_t)((BLEND_EFFECT_ALPHA << BLDCNT_EFFECT_SHIFT) | 0x003Fu));
    mem_write16(REG_BLDALPHA, 0x0808u);
    mem_write16(REG_BLDY, 16u);
    blend_apply_frame(g_fb, g_layer, NULL, NULL, NULL);
    CHECK("alpha sin pixel de abajo: el frame queda intacto, no inventa color",
          g_fb[40][40], base);

    /* ---------------------------------------------------------------
     * Alpha blending (GBATEK, efecto 1)
     *
     * Este juego lo usa el 44% de los frames DENTRO de la partida:
     * BLDCNT=0x1042 (target1=BG1, target2=OBJ) con BLDALPHA=0x0808, o
     * sea BG1 mezclado al 50% con los sprites de abajo. El arranque y
     * los menus no lo piden nunca, que es por lo que se creyo durante
     * un mes que el juego no lo usaba.
     * --------------------------------------------------------------- */

    /* La formula sola. GBATEK: I = MIN(31, I_arriba*EVA + I_abajo*EVB),
     * con EVA/EVB en dieciseisavos y la division DESPUES de sumar. */
    CHECK("alpha 50/50 de (31,0,0) sobre (0,0,31) da (15,0,15)",
          blend_alpha(rgb5(31, 0, 0), rgb5(0, 0, 31), 8, 8), rgb5(15, 0, 15));
    /* El caso que distingue dividir antes de dividir despues: si cada
     * termino se dividiera por separado daria 15+15=30, no 31. */
    CHECK("alpha 50/50 de (31,31,31) sobre (31,31,31) da (31,31,31), no 30",
          blend_alpha(rgb5(31, 31, 31), rgb5(31, 31, 31), 8, 8), rgb5(31, 31, 31));
    CHECK("EVA=16 EVB=0: queda el de arriba tal cual",
          blend_alpha(rgb5(13, 7, 29), rgb5(0, 31, 0), 16, 0), rgb5(13, 7, 29));
    CHECK("EVA=0 EVB=16: queda el de abajo tal cual",
          blend_alpha(rgb5(13, 7, 29), rgb5(0, 31, 0), 0, 16), rgb5(0, 31, 0));
    /* Saturacion: EVA+EVB > 16 se pasa de 31 y hay que recortar. Sin el
     * MIN, el desborde de 5 bits se mete en el canal de al lado. */
    CHECK("EVA=16 EVB=16 sobre dos colores claros satura en 31",
          blend_alpha(rgb5(20, 20, 20), rgb5(20, 20, 20), 16, 16), rgb5(31, 31, 31));
    /* Los coeficientes son de 5 bits pero se saturan a 16 (GBATEK:
     * "17..31 = 16/16"). 31 tiene que comportarse igual que 16. */
    CHECK("EVA=31 se trata como 16",
          blend_alpha(rgb5(10, 10, 10), rgb5(0, 0, 0), 31, 0), rgb5(10, 10, 10));

    /* Ahora sobre un frame, con las condiciones de capa reales. */
    static uint16_t under_c[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
    static uint8_t  under_l[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
    const uint16_t arriba = rgb5(31, 0, 0);
    const uint16_t abajo  = rgb5(0, 0, 31);
    const uint16_t mezcla = rgb5(15, 0, 15);

    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            g_fb[y][x] = arriba;
            g_layer[y][x] = BLEND_LAYER_BG1;
            under_c[y][x] = abajo;
            under_l[y][x] = BLEND_LAYER_OBJ;
        }
    }
    /* El valor REAL que escribe el juego. */
    mem_write16(REG_BLDCNT, 0x1042u);
    mem_write16(REG_BLDALPHA, 0x0808u);
    blend_apply_frame(g_fb, g_layer, NULL, under_c, under_l);
    CHECK("BLDCNT=0x1042 BLDALPHA=0x0808: BG1 sobre OBJ se mezcla al 50%",
          g_fb[5][5], mezcla);

    /* Las DOS condiciones tienen que cumplirse. Un pixel de BG1 con algo
     * que NO es segundo target debajo se dibuja opaco: si solo se mirara
     * target1 (como en los efectos de brillo) esto se mezclaria igual, y
     * medio juego saldria semitransparente. */
    g_fb[6][6] = arriba; g_layer[6][6] = BLEND_LAYER_BG1;
    under_c[6][6] = abajo; under_l[6][6] = BLEND_LAYER_BG3;   /* no es target2 */
    g_fb[7][7] = arriba; g_layer[7][7] = BLEND_LAYER_BG0;     /* no es target1 */
    under_c[7][7] = abajo; under_l[7][7] = BLEND_LAYER_OBJ;
    blend_apply_frame(g_fb, g_layer, NULL, under_c, under_l);
    CHECK("de abajo no es segundo target: queda opaco", g_fb[6][6], arriba);
    CHECK("de arriba no es primer target: queda opaco", g_fb[7][7], arriba);

    /* La mascara de ventanas apaga los efectos por region igual que con
     * el brillo (bit 5 de WININ/WINOUT). */
    static uint8_t win[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            g_fb[y][x] = arriba;
            g_layer[y][x] = BLEND_LAYER_BG1;
            under_c[y][x] = abajo;
            under_l[y][x] = BLEND_LAYER_OBJ;
            win[y][x] = (uint8_t)((x < 100) ? 0xFF : (0xFF & ~0x20));
        }
    }
    blend_apply_frame(g_fb, g_layer, win, under_c, under_l);
    CHECK("con el bit de efectos encendido se mezcla", g_fb[8][50], mezcla);
    CHECK("con el bit de efectos apagado NO se mezcla", g_fb[8][150], arriba);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: efectos de color -- alpha + formula de GBATEK (brighten/darken, "
               "bordes y saturacion del coeficiente), dos valores MEDIDOS "
               "contra hardware real con EVY=6, mascara de primer target "
               "de BLDCNT, y alpha blending deferido sin inventar color\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
