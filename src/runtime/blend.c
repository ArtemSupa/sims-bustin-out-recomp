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

void blend_apply_frame(uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint8_t layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint8_t win_mask[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]) {
    uint16_t bldcnt = mem_read16(REG_BLDCNT);
    uint32_t effect = (uint32_t)((bldcnt >> BLDCNT_EFFECT_SHIFT) & BLDCNT_EFFECT_MASK);

    if (effect == BLEND_EFFECT_NONE) {
        return;
    }

    if (effect == BLEND_EFFECT_ALPHA) {
        /* Deferido a propósito, ver blend.h. Un aviso único: en el loop
         * de render esto correría 60 veces por segundo. */
        static int warned = 0;
        if (!warned) {
            warned = 1;
            fprintf(stderr,
                    "blend: BLDCNT pide alpha blending (efecto 1), no implementado "
                    "-- el frame queda sin efecto (ver src/runtime/blend.h)\n");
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

    uint16_t target1 = (uint16_t)(bldcnt & BLDCNT_TARGET1_MASK);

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
