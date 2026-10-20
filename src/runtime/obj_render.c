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

void obj_render_sprite(int obj_index, uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]) {
    uint32_t base = OAM_BASE + (uint32_t)obj_index * OAM_ENTRY_STRIDE;
    uint16_t attr0 = mem_read16(base + 0u);
    uint16_t attr1 = mem_read16(base + 2u);
    uint16_t attr2 = mem_read16(base + 4u);

    if (attr0 & ATTR0_ROTSCALE) {
        return; /* sprite afín: deferido, ver docs/DECISIONS.md */
    }
    if (attr0 & ATTR0_DISABLE_OR_DBLSIZE) {
        return; /* deshabilitado (este bit solo significa esto cuando NO es afín) */
    }

    uint32_t shape = (uint32_t)((attr0 >> ATTR0_SHAPE_SHIFT) & ATTR0_SHAPE_MASK);
    uint32_t size = (uint32_t)((attr1 >> ATTR1_SIZE_SHIFT) & ATTR1_SIZE_MASK);
    if (shape == 3u) {
        return; /* combinación prohibida (GBATEK) */
    }

    uint32_t width_tiles = SHAPE_SIZE_W_TILES[shape][size];
    uint32_t height_tiles = SHAPE_SIZE_H_TILES[shape][size];
    uint32_t width_px = width_tiles * 8u;
    uint32_t height_px = height_tiles * 8u;

    /* Y: 8 bits con signo real (wraparound para sprites parcialmente
     * arriba de la pantalla). X: 9 bits con signo real (idem, a la
     * izquierda). */
    int y = (int)(int8_t)(attr0 & 0xFFu);
    int x9 = (int)(attr1 & 0x1FFu);
    int x = (x9 & 0x100) ? (x9 - 512) : x9;

    int is_8bpp = (attr0 & ATTR0_256COLOR) != 0;
    int flip_h = (attr1 & ATTR1_HFLIP) != 0;
    int flip_v = (attr1 & ATTR1_VFLIP) != 0;
    uint32_t tile_num = (uint32_t)(attr2 & ATTR2_TILE_MASK);
    uint32_t pal_bank = (uint32_t)((attr2 >> ATTR2_PALBANK_SHIFT) & ATTR2_PALBANK_MASK);

    uint16_t dispcnt = mem_read16(REG_DISPCNT);
    int map_1d = (dispcnt & DISPCNT_OBJ_MAP_1D) != 0;

    /* El direccionamiento de tiles de OBJ SIEMPRE cuenta en "granos" de
     * 32 bytes, incluso en 8bpp (a diferencia de los fondos, que
     * escalan el stride según bpp) -- confirmado contra
     * gbadev.net/tonc/objbg.html. Un tile de 8bpp (64 bytes) ocupa 2
     * granos consecutivos; por eso el número de tile debe ser PAR en
     * 8bpp (convención del juego, no algo que este renderizador
     * exija). */
    uint32_t units_per_tile = is_8bpp ? 2u : 1u;

    for (uint32_t ty = 0; ty < height_tiles; ty++) {
        for (uint32_t tx = 0; tx < width_tiles; tx++) {
            uint32_t granule = map_1d
                ? tile_num + (ty * width_tiles + tx) * units_per_tile
                : tile_num + ty * 32u + tx * units_per_tile; /* 2D: grilla fija de 32 granos/fila */
            uint32_t tile_addr = OBJ_VRAM_BASE + granule * 32u;

            for (int py = 0; py < 8; py++) {
                for (int px = 0; px < 8; px++) {
                    uint16_t color;
                    if (is_8bpp) {
                        uint8_t index = mem_read8(tile_addr + (uint32_t)py * 8u + (uint32_t)px);
                        if (index == 0u) {
                            continue;
                        }
                        color = mem_read16(OBJ_PALETTE_BASE + (uint32_t)index * 2u);
                    } else {
                        uint32_t byte_off = (uint32_t)py * 4u + (uint32_t)(px / 2);
                        uint8_t byte = mem_read8(tile_addr + byte_off);
                        uint8_t nibble = (uint8_t)((px & 1) ? (byte >> 4) : (byte & 0xF));
                        if (nibble == 0u) {
                            continue;
                        }
                        color = mem_read16(OBJ_PALETTE_BASE + pal_bank * 32u + (uint32_t)nibble * 2u);
                    }

                    /* Flip real: se aplica al sprite COMPLETO, no tile
                     * por tile -- se calcula sobre la posición dentro
                     * de todo el sprite (sprite_px/py), no solo dentro
                     * del tile actual. */
                    uint32_t sprite_px = tx * 8u + (uint32_t)px;
                    uint32_t sprite_py = ty * 8u + (uint32_t)py;
                    uint32_t disp_px = flip_h ? (width_px - 1u - sprite_px) : sprite_px;
                    uint32_t disp_py = flip_v ? (height_px - 1u - sprite_py) : sprite_py;

                    int screen_x = x + (int)disp_px;
                    int screen_y = y + (int)disp_py;
                    if (screen_x < 0 || screen_x >= GBA_SCREEN_WIDTH ||
                        screen_y < 0 || screen_y >= GBA_SCREEN_HEIGHT) {
                        continue;
                    }
                    framebuffer[screen_y][screen_x] = color;
                }
            }
        }
    }
}
