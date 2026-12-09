#include "blend.h"
#include "bus.h"

#include <stdio.h>

#define CH_MASK UINT16_C(0x001F)

static uint32_t clamp_coeff(uint32_t v) {
    /* GBATEK: los coeficientes son de 5 bits pero se saturan a 16. */
    v &= 0x1Fu;
    return (v > 16u) ? 16u : v;
}

uint16_t blend_brightness_increase(uint16_t color, uint32_t evy) {
    uint32_t e = clamp_coeff(evy);
    uint32_t r = (uint32_t)(color & CH_MASK);
    uint32_t g = (uint32_t)((color >> 5) & CH_MASK);
    uint32_t b = (uint32_t)((color >> 10) & CH_MASK);

    r += ((31u - r) * e) / 16u;
    g += ((31u - g) * e) / 16u;
    b += ((31u - b) * e) / 16u;

    return (uint16_t)(r | (g << 5) | (b << 10));
}

uint16_t blend_brightness_decrease(uint16_t color, uint32_t evy) {
    uint32_t e = clamp_coeff(evy);
    uint32_t r = (uint32_t)(color & CH_MASK);
    uint32_t g = (uint32_t)((color >> 5) & CH_MASK);
    uint32_t b = (uint32_t)((color >> 10) & CH_MASK);

    r -= (r * e) / 16u;
    g -= (g * e) / 16u;
    b -= (b * e) / 16u;

    return (uint16_t)(r | (g << 5) | (b << 10));
}

uint16_t blend_alpha(uint16_t top, uint16_t bottom, uint32_t eva, uint32_t evb) {
    uint32_t a = clamp_coeff(eva);
    uint32_t b = clamp_coeff(evb);

    uint32_t tr = (uint32_t)(top & CH_MASK);
    uint32_t tg = (uint32_t)((top >> 5) & CH_MASK);
    uint32_t tb = (uint32_t)((top >> 10) & CH_MASK);
    uint32_t br = (uint32_t)(bottom & CH_MASK);
    uint32_t bg = (uint32_t)((bottom >> 5) & CH_MASK);
    uint32_t bb = (uint32_t)((bottom >> 10) & CH_MASK);

    /* GBATEK: I = MIN(31, I_1st*EVA + I_2nd*EVB), con EVA/EVB en
     * dieciseisavos. La division por 16 va DESPUES de sumar los dos
     * terminos, no en cada uno por separado -- es la diferencia entre
     * (31*8 + 31*8)/16 = 31 y 31*8/16 + 31*8/16 = 15+15 = 30, o sea un
     * tono perdido en todos los claros al 50%.
     *
     * Verificado contra las dos implementaciones de referencia que este
     * proyecto ya usa como autoridad: mGBA (`_mix`:
     * `(a*weightA + b*weightB) / 16`) y NanoBoyAdvance (`blend`:
     * `(r_a*eva + r_b*evb) >> 4`). Las dos dividen despues de sumar. */
    uint32_t r = (tr * a + br * b) / 16u;
    uint32_t g = (tg * a + bg * b) / 16u;
    uint32_t bl = (tb * a + bb * b) / 16u;
    if (r > 31u)  { r = 31u; }
    if (g > 31u)  { g = 31u; }
    if (bl > 31u) { bl = 31u; }

    return (uint16_t)(r | (g << 5) | (bl << 10));
}

void blend_apply_frame(uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint8_t layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint8_t win_mask[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint16_t under_color[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint8_t under_layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]) {
    uint16_t bldcnt = mem_read16(REG_BLDCNT);
    uint32_t effect = (uint32_t)((bldcnt >> BLDCNT_EFFECT_SHIFT) & BLDCNT_EFFECT_MASK);

    if (effect == BLEND_EFFECT_NONE) {
        return;
    }

    uint16_t target1 = (uint16_t)(bldcnt & BLDCNT_TARGET1_MASK);

    if (effect == BLEND_EFFECT_ALPHA) {
        if (!under_color || !under_layer) {
            /* Sin el pixel de abajo no hay con que mezclar. Pasa en los
             * tests de capas sueltas, no en el compositor real. Un aviso
             * unico: en el loop de render esto correria 60 veces por
             * segundo. */
            static int warned = 0;
            if (!warned) {
                warned = 1;
                fprintf(stderr,
                        "blend: BLDCNT pide alpha blending pero no se paso el "
                        "pixel de abajo -- el frame queda sin efecto\n");
            }
            return;
        }
        uint16_t bldalpha = mem_read16(REG_BLDALPHA);
        uint32_t eva = (uint32_t)(bldalpha & BLDALPHA_EVA_MASK);
        uint32_t evb = (uint32_t)((bldalpha >> BLDALPHA_EVB_SHIFT) & BLDALPHA_EVB_MASK);
        uint16_t target2 = (uint16_t)((bldcnt >> BLDCNT_TARGET2_SHIFT) &
                                      BLDCNT_TARGET2_MASK);

        /* EVA=16 y EVB=0 es la identidad: el resultado es el pixel de
         * arriba tal cual. Salir temprano ahorra recorrer 38400 pixeles,
         * igual que con EVY=0 mas abajo. */
        if (clamp_coeff(eva) == 16u && clamp_coeff(evb) == 0u) {
            return;
        }

        for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
            for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
                /* GBATEK: hace falta que la capa de ARRIBA sea primer
                 * target Y que la de JUSTO ABAJO sea segundo target. Las
                 * dos condiciones: un pixel de BG1 sin nada abajo que sea
                 * segundo target se dibuja opaco, no medio transparente.
                 * Por eso no alcanza con mirar target1 como en los
                 * efectos de brillo. */
                if ((target1 & (uint16_t)(1u << layer[y][x])) == 0u) {
                    continue;
                }
                if ((target2 & (uint16_t)(1u << under_layer[y][x])) == 0u) {
                    continue;
                }
                if (win_mask && !(win_mask[y][x] & UINT8_C(0x20))) {
                    continue;
                }
                framebuffer[y][x] = blend_alpha(framebuffer[y][x],
                                                under_color[y][x], eva, evb);
            }
        }
        return;
    }

    uint32_t evy = clamp_coeff((uint32_t)mem_read16(REG_BLDY));
    if (evy == 0u) {
        /* Coeficiente 0: ambas fórmulas son la identidad. Salir temprano
         * evita recorrer 38400 píxeles para nada -- es el caso normal
         * una vez que termina un fundido. */
        return;
    }

    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            /* GBATEK: el efecto de brillo se aplica al píxel visible más
             * arriba, y SOLO si su capa está seleccionada como primer
             * target en BLDCNT. */
            if ((target1 & (uint16_t)(1u << layer[y][x])) == 0u) {
                continue;
            }
            /* Bit 5 de WININ/WINOUT: habilita los efectos de color por
             * region (GBATEK). Sin ventanas, la mascara es todo 1. */
            if (win_mask && !(win_mask[y][x] & UINT8_C(0x20))) {
                continue;
            }
            uint16_t c = framebuffer[y][x];
            framebuffer[y][x] = (effect == BLEND_EFFECT_BRIGHTEN)
                                    ? blend_brightness_increase(c, evy)
                                    : blend_brightness_decrease(c, evy);
        }
    }
}
