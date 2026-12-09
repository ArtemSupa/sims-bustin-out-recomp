#include "obj_render.h"
#include "ppu.h"
#include "bus.h"

/* Tabla real forma+tamaño -> dimensiones en tiles (GBATEK, confirmada
 * contra gbadev.net/gbadoc/sprites.html). shape=3 es una combinación
 * prohibida, no tiene fila -- se chequea aparte. */
static const uint32_t SHAPE_SIZE_W_TILES[3][4] = {
    {1u, 2u, 4u, 8u}, /* 0 = cuadrado: 8x8,16x16,32x32,64x64 */
    {2u, 4u, 4u, 8u}, /* 1 = ancho:    16x8,32x8,32x16,64x32 */
    {1u, 1u, 2u, 4u}, /* 2 = alto:     8x16,8x32,16x32,32x64 */
};
static const uint32_t SHAPE_SIZE_H_TILES[3][4] = {
    {1u, 2u, 4u, 8u},
    {1u, 1u, 2u, 4u},
    {2u, 4u, 4u, 8u},
};

/* Muestrea un pixel de un tile de OBJ.
 * Devuelve el color BGR555 si el pixel es opaco,
 * o BG_PIXEL_TRANSPARENT si el índice de paleta es 0.
 * tx/ty = tile dentro del sprite, px/py = pixel dentro del tile (0-7). */
static uint16_t sample_obj_pixel(
    uint32_t tile_num,
    uint32_t tx, uint32_t ty, int px, int py,
    uint32_t width_tiles, uint32_t units_per_tile, int map_1d,
    int is_8bpp, uint32_t pal_bank)
{
    uint32_t granule = map_1d
        ? tile_num + (ty * width_tiles + tx) * units_per_tile
        : tile_num + ty * 32u + tx * units_per_tile;
    uint32_t tile_addr = OBJ_VRAM_BASE + granule * 32u;

    if (is_8bpp) {
        uint8_t index = mem_read8(tile_addr + (uint32_t)py * 8u + (uint32_t)px);
        if (index == 0u) return BG_PIXEL_TRANSPARENT;
        return (uint16_t)(mem_read16(OBJ_PALETTE_BASE + (uint32_t)index * 2u) & BGR555_MASK);
    } else {
        uint32_t byte_off = (uint32_t)py * 4u + (uint32_t)(px / 2);
        uint8_t  byte     = mem_read8(tile_addr + byte_off);
        uint8_t  nibble   = (uint8_t)((px & 1) ? (byte >> 4) : (byte & 0xF));
        if (nibble == 0u) return BG_PIXEL_TRANSPARENT;
        return (uint16_t)(mem_read16(OBJ_PALETTE_BASE + pal_bank * 32u + (uint32_t)nibble * 2u) & BGR555_MASK);
    }
}

void obj_render_sprite(int obj_index, uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]) {
    obj_render_sprite_ex(obj_index, framebuffer, NULL, 0u, NULL, 0u, NULL, NULL);
}

void obj_render_sprite_ex(int obj_index,
                          uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                          uint8_t layer_out[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                          uint8_t layer_value,
                          const uint8_t win_mask[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                          uint8_t win_bit,
                          uint16_t under_color[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                          uint8_t under_layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]) {
    uint32_t base  = OAM_BASE + (uint32_t)obj_index * OAM_ENTRY_STRIDE;
    uint16_t attr0 = mem_read16(base + 0u);
    uint16_t attr1 = mem_read16(base + 2u);
    uint16_t attr2 = mem_read16(base + 4u);

    int is_affine = (attr0 & ATTR0_ROTSCALE) != 0;

    /* Si NO es afín y bit9=1 → deshabilitado. */
    if (!is_affine && (attr0 & ATTR0_DISABLE_OR_DBLSIZE)) {
        return;
    }

    uint32_t shape = (uint32_t)((attr0 >> ATTR0_SHAPE_SHIFT) & ATTR0_SHAPE_MASK);
    uint32_t size  = (uint32_t)((attr1 >> ATTR1_SIZE_SHIFT)  & ATTR1_SIZE_MASK);
    if (shape == 3u) return; /* combinación prohibida (GBATEK) */

    uint32_t width_tiles  = SHAPE_SIZE_W_TILES[shape][size];
    uint32_t height_tiles = SHAPE_SIZE_H_TILES[shape][size];
    uint32_t width_px     = width_tiles  * 8u;
    uint32_t height_px    = height_tiles * 8u;

    /* Y: 8 bits SIN SIGNO (0-255) que ENVUELVE en 256 -- no es un valor
     * con signo. GBATEK/Tonc: "the y coordinate wraps around at 256",
     * que es como un sprite puede asomar parcialmente por ARRIBA de la
     * pantalla (y=250 con alto 16 ocupa las filas 250..255 y despues
     * 0..9).
     *
     * Antes esto estaba como `(int8_t)`, y era un bug GRAVE y silencioso:
     * para y >= 128 el cast da un negativo (y=144 -> -112), asi que el
     * sprite se dibujaba arriba de la pantalla y se descartaba ENTERO.
     * Efecto real: TODO sprite en la mitad inferior de la pantalla era
     * invisible. Sobrevivio tanto porque en el caso que la gente mira
     * primero -- un sprite asomando por arriba -- las dos
     * interpretaciones dan el MISMO resultado visible; solo difieren
     * cuando el sprite cae de verdad en la mitad de abajo.
     *
     * Encontrado comparando contra hardware real (2026-11-26): en la
     * pantalla "Nombra al Sim" faltaba el prompt "(A) Selec." de abajo a
     * la derecha. La OAM, la VRAM, la paleta y todos los registros de
     * PPU coincidian exacto con el hardware; los dos sprites que faltaban
     * estaban en y=142 e y=144, los dos >= 128.
     *
     * X: 9 bits, envuelve en 512. Convertir 256..511 a negativo es
     * equivalente a envolver para lo que se ve (un sprite en x=500 de 32
     * de ancho ocupa las columnas 500..511 y 0..19: con el valor negativo
     * -12 se obtienen las mismas columnas visibles 0..19), asi que ese
     * camino se deja como estaba. */
    uint32_t y  = (uint32_t)(attr0 & 0xFFu);
    int x9 = (int)(attr1 & 0x1FFu);
    int x  = (x9 & 0x100) ? (x9 - 512) : x9;

    int      is_8bpp  = (attr0 & ATTR0_256COLOR) != 0;
    uint32_t tile_num = (uint32_t)(attr2 & ATTR2_TILE_MASK);
    uint32_t pal_bank = (uint32_t)((attr2 >> ATTR2_PALBANK_SHIFT) & ATTR2_PALBANK_MASK);

    uint16_t dispcnt = mem_read16(REG_DISPCNT);
    int map_1d = (dispcnt & DISPCNT_OBJ_MAP_1D) != 0;

    /* El direccionamiento de tiles de OBJ cuenta en "granos" de 32 bytes
     * incluso en 8bpp (GBATEK / Tonc). Un tile 8bpp ocupa 2 granos. */
    uint32_t units_per_tile = is_8bpp ? 2u : 1u;

    if (!is_affine) {
        /* ── Camino normal (no afín) ─────────────────────────────── */
        int flip_h = (attr1 & ATTR1_HFLIP) != 0;
        int flip_v = (attr1 & ATTR1_VFLIP) != 0;

        for (uint32_t ty = 0; ty < height_tiles; ty++) {
            for (uint32_t tx = 0; tx < width_tiles; tx++) {
                for (int py = 0; py < 8; py++) {
                    for (int px = 0; px < 8; px++) {
                        /* Flip: sobre el sprite COMPLETO, no tile a tile. */
                        uint32_t sprite_px = tx * 8u + (uint32_t)px;
                        uint32_t sprite_py = ty * 8u + (uint32_t)py;
                        uint32_t disp_px = flip_h ? (width_px  - 1u - sprite_px) : sprite_px;
                        uint32_t disp_py = flip_v ? (height_px - 1u - sprite_py) : sprite_py;

                        int sx = x + (int)disp_px;
                        /* El `& 0xFF` ES el wraparound de la Y (ver arriba). */
                        int sy = (int)((y + disp_py) & 0xFFu);
                        if (sx < 0 || sx >= GBA_SCREEN_WIDTH  ||
                            sy >= GBA_SCREEN_HEIGHT) continue;

                        uint16_t color = sample_obj_pixel(
                            tile_num, tx, ty, px, py,
                            width_tiles, units_per_tile, map_1d, is_8bpp, pal_bank);
                        if (color == BG_PIXEL_TRANSPARENT) continue;
                        if (win_mask && !(win_mask[sy][sx] & (uint8_t)(1u << win_bit))) continue;
                        if (under_color) under_color[sy][sx] = framebuffer[sy][sx];
                        if (under_layer && layer_out) under_layer[sy][sx] = layer_out[sy][sx];
                        framebuffer[sy][sx] = color;
                        if (layer_out) layer_out[sy][sx] = layer_value;
                    }
                }
            }
        }
    } else {
        /* ── Camino afín (rotación/escala) ───────────────────────── */
        /*
         * GBATEK "OBJ Rotation/Scaling":
         *   Los 4 parámetros PA,PB,PC,PD del grupo `p` están en OAM en
         *   los bytes 6, 14, 22, 30 del bloque de 32 bytes OAM + p*32.
         *   Son signed 8.8 fixed-point (1 bit signo, 7 bits entero, 8
         *   bits fracción).
         *
         *   Para cada pixel del bounding-box en pantalla (dx, dy) relativo
         *   al centro, la posición en el sprite (tex_x, tex_y) es:
         *     tex_x = (PA*dx + PB*dy) >> 8  +  width_px/2
         *     tex_y = (PC*dx + PD*dy) >> 8  +  height_px/2
         *
         *   Double-size (ATTR0 bit9=1 cuando bit8=1): el bounding-box en
         *   pantalla se duplica (2*W × 2*H) pero el sprite sigue siendo
         *   W×H centrado -- permite rotar sin recorte (GBATEK).
         */
        uint32_t rot_param = (uint32_t)((attr1 >> ATTR1_ROTPARAM_SHIFT) & ATTR1_ROTPARAM_MASK);
        uint32_t rot_base  = OAM_BASE + rot_param * 32u;

        int16_t PA = (int16_t)mem_read16(rot_base +  6u);
        int16_t PB = (int16_t)mem_read16(rot_base + 14u);
        int16_t PC = (int16_t)mem_read16(rot_base + 22u);
        int16_t PD = (int16_t)mem_read16(rot_base + 30u);

        int dblsize = (attr0 & ATTR0_DISABLE_OR_DBLSIZE) != 0;
        uint32_t box_w = dblsize ? width_px  * 2u : width_px;
        uint32_t box_h = dblsize ? height_px * 2u : height_px;

        /* Centro del sprite (en pixeles del sprite). */
        int cx = (int)(width_px  / 2u);
        int cy = (int)(height_px / 2u);
        /* Centro del bounding-box (en pantalla). */
        int box_cx = (int)(box_w / 2u);
        int box_cy = (int)(box_h / 2u);

        for (uint32_t row = 0; row < box_h; row++) {
            int sy = (int)((y + row) & 0xFFu);
            if (sy >= GBA_SCREEN_HEIGHT) continue;

            int dy = (int)row - box_cy;

            for (uint32_t col = 0; col < box_w; col++) {
                int sx = x + (int)col;
                if (sx < 0 || sx >= GBA_SCREEN_WIDTH) continue;

                int dx = (int)col - box_cx;

                /* Transformación inversa: pantalla -> sprite. */
                int tex_x = (((int)PA * dx + (int)PB * dy) >> 8) + cx;
                int tex_y = (((int)PC * dx + (int)PD * dy) >> 8) + cy;

                /* Fuera del sprite -> transparente (no hay wrap en OBJ). */
                if (tex_x < 0 || tex_x >= (int)width_px ||
                    tex_y < 0 || tex_y >= (int)height_px) continue;

                uint32_t tx = (uint32_t)tex_x / 8u;
                uint32_t ty = (uint32_t)tex_y / 8u;
                int      px = (int)((uint32_t)tex_x % 8u);
                int      py = (int)((uint32_t)tex_y % 8u);

                uint16_t color = sample_obj_pixel(
                    tile_num, tx, ty, px, py,
                    width_tiles, units_per_tile, map_1d, is_8bpp, pal_bank);
                if (color == BG_PIXEL_TRANSPARENT) continue;
                if (win_mask && !(win_mask[sy][sx] & (uint8_t)(1u << win_bit))) continue;
                if (under_color) under_color[sy][sx] = framebuffer[sy][sx];
                if (under_layer && layer_out) under_layer[sy][sx] = layer_out[sy][sx];
                framebuffer[sy][sx] = color;
                if (layer_out) layer_out[sy][sx] = layer_value;
            }
        }
    }
}
