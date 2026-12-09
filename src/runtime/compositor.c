#include "compositor.h"
#include "ppu.h"
#include "bg_render.h"
#include "obj_render.h"
#include "blend.h"
#include "window.h"
#include "bus.h"

#define DISPCNT_MODE_MASK UINT16_C(0x0007)

static uint32_t bgcnt_addr(int bg_index) {
    switch (bg_index) {
        case 0: return REG_BG0CNT;
        case 1: return REG_BG1CNT;
        case 2: return REG_BG2CNT;
        default: return REG_BG3CNT;
    }
}

static int bg_enabled(uint16_t dispcnt, int bg_index) {
    return (dispcnt & (uint16_t)(UINT16_C(0x0100) << bg_index)) != 0;
}

/* True si `bg_index` es un fondo de TEXTO real en el modo de video
 * actual -- los afines (modo1 BG2, modo2 BG2/BG3) y los modos bitmap
 * (3-5, BG2 como framebuffer directo) quedan deferidos (ver
 * docs/DECISIONS.md), así que NO se dibujan (ni bien ni mal: no se
 * intenta interpretar sus datos con la lógica de texto). */
static int bg_is_text_in_mode(uint32_t mode, int bg_index) {
    if (mode == 0u) {
        return 1;
    }
    if (mode == 1u) {
        return bg_index < 2;
    }
    return 0;
}

/* Buffer temporal reusado para cada fondo: bg_render_text_layer()
 * escribe TODOS los píxeles (incluidos los transparentes, con el
 * sentinel) -- se renderiza acá primero y después se copian al
 * framebuffer real solo los píxeles que NO son transparentes, para no
 * pisar lo que ya dibujó una capa de atrás. */
static uint16_t g_bg_temp[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];

/* Qué capa produjo el píxel visible de cada posición. Como se compone de
 * atrás hacia adelante, el último que escribe es el que queda arriba, que
 * es justo lo que necesitan los efectos de color (ver blend.h). */
static uint8_t g_layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];

/* Mascara de ventanas por pixel (ver window.h). Sin ventanas
 * habilitadas queda todo en WIN_MASK_ALL y no cambia nada. */
static uint8_t g_win[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];

/* El pixel que quedo JUSTO DEBAJO del visible, color y capa. Lo necesita
 * el alpha blending, que mezcla uno con otro (ver blend.h).
 *
 * Como se compone de atras hacia adelante y cada capa solo pisa lo que ya
 * estaba, guardar el valor anterior en CADA escritura deja al final
 * exactamente el segundo de arriba: el ultimo que se piso es el que
 * estaba abajo del que gano. No hace falta ordenar ni recordar mas de un
 * nivel. */
static uint16_t g_under_color[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
static uint8_t  g_under_layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];

static void composite_bg_layer(int bg_index, uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]) {
    bg_render_text_layer(bg_index, g_bg_temp);
    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            if (g_bg_temp[y][x] != BG_PIXEL_TRANSPARENT
                    && (g_win[y][x] & (uint8_t)(1u << bg_index))) {
                g_under_color[y][x] = framebuffer[y][x];
                g_under_layer[y][x] = g_layer[y][x];
                framebuffer[y][x] = g_bg_temp[y][x];
                /* BLEND_LAYER_BG0..BG3 son 0..3, igual que bg_index. */
                g_layer[y][x] = (uint8_t)bg_index;
            }
        }
    }
}

void compositor_render_frame(uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]) {
    uint16_t dispcnt = mem_read16(REG_DISPCNT);
    uint32_t mode = (uint32_t)(dispcnt & DISPCNT_MODE_MASK);

    /* Forced Blank (DISPCNT bit7, GBATEK "LCD I/O Registers"): fuerza
     * la pantalla a BLANCO PURO (no negro, no el backdrop) sin dibujar
     * nada de VRAM/paleta/OAM -- el hardware real lo usa típicamente
     * durante el arranque, antes de que el juego termine de configurar
     * los gráficos (confirmado real: la traza golden de la Fase 2
     * muestra pantalla blanca en el frame 0, antes de esto nuestro
     * compositor ignoraba el bit por completo y mostraba el backdrop
     * -- ver docs/DECISIONS.md 2026-10-22). */
    if (dispcnt & UINT16_C(0x0080)) {
        for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
            for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
                framebuffer[y][x] = UINT16_C(0x7FFF);
            }
        }
        return;
    }

    /* Mascara de ventanas: hay que armarla ANTES de componer, porque
     * recorta capa por capa y pixel por pixel (ver window.h). */
    window_build_mask(g_win);

    /* Color de "backdrop" (GBATEK): paleta de fondo, entrada 0 -- se
     * ve donde ningún fondo ni sprite cubre el píxel. */
    uint16_t backdrop = (uint16_t)(mem_read16(BG_PALETTE_BASE) & BGR555_MASK);
    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            framebuffer[y][x] = backdrop;
            g_layer[y][x] = BLEND_LAYER_BD;
            /* Debajo del backdrop no hay nada: el propio backdrop es el
             * fondo de todo. Dejarlo asi (y no en cero) hace que un alpha
             * contra "nada" de el backdrop, que es lo que hace el
             * hardware -- el backdrop es una capa de pleno derecho y
             * tiene su bit en BLDCNT. */
            g_under_color[y][x] = backdrop;
            g_under_layer[y][x] = BLEND_LAYER_BD;
        }
    }

    /* De atrás (prioridad 3) hacia adelante (prioridad 0) -- dentro de
     * cada nivel, primero los fondos (BG3..BG0, para que BG0 gane los
     * empates) y DESPUÉS los sprites (para que el sprite gane el
     * empate contra un fondo de la misma prioridad, GBATEK). */
    for (int priority = 3; priority >= 0; priority--) {
        for (int bg_index = 3; bg_index >= 0; bg_index--) {
            if (!bg_enabled(dispcnt, bg_index) || !bg_is_text_in_mode(mode, bg_index)) {
                continue;
            }
            uint16_t cnt = mem_read16(bgcnt_addr(bg_index));
            if ((cnt & BGCNT_PRIORITY_MASK) != (uint16_t)priority) {
                continue;
            }
            composite_bg_layer(bg_index, framebuffer);
        }

        if (dispcnt & UINT16_C(0x1000) /* OBJ enable, DISPCNT bit12 */) {
            /* Orden OAM 127->0: el índice más bajo se dibuja AL FINAL
             * y gana los empates entre sprites (GBATEK). */
            for (int obj_index = 127; obj_index >= 0; obj_index--) {
                uint32_t base = OAM_BASE + (uint32_t)obj_index * OAM_ENTRY_STRIDE;
                uint16_t attr2 = mem_read16(base + 4u);
                uint32_t obj_priority = (uint32_t)((attr2 >> ATTR2_PRIORITY_SHIFT) & ATTR2_PRIORITY_MASK);
                if (obj_priority != (uint32_t)priority) {
                    continue;
                }
                obj_render_sprite_ex(obj_index, framebuffer, g_layer, BLEND_LAYER_OBJ,
                                     g_win, WIN_BIT_OBJ,
                                     g_under_color, g_under_layer);
            }
        }
    }

    /* Efectos de color (GBATEK): se aplican DESPUÉS de componer todas las
     * capas, sobre el píxel que quedó visible arriba de todo. */
    blend_apply_frame(framebuffer, g_layer, g_win, g_under_color, g_under_layer);
}
