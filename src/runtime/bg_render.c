#include "bg_render.h"
#include "bus.h"

#define VRAM_BASE UINT32_C(0x06000000)
/* BG_PALETTE_BASE ahora vive en bg_render.h (el compositor también la
 * necesita para el color de "backdrop"). */

static const uint32_t BGCNT_ADDR[4]  = {REG_BG0CNT, REG_BG1CNT, REG_BG2CNT, REG_BG3CNT};
static const uint32_t BGHOFS_ADDR[4] = {REG_BG0HOFS, REG_BG1HOFS, REG_BG2HOFS, REG_BG3HOFS};
static const uint32_t BGVOFS_ADDR[4] = {REG_BG0VOFS, REG_BG1VOFS, REG_BG2VOFS, REG_BG3VOFS};

/* Tile de 4bpp: 32 bytes, 4 bits (1 nibble) por pixel, 2 pixeles por
 * byte (el nibble bajo es el pixel de la IZQUIERDA, GBATEK). Paleta:
 * 16 bancos de 16 colores cada uno, el banco lo elige la entrada del
 * mapa (bits12-15). Índice de paleta 0 = transparente. */
static uint16_t sample_pixel_4bpp(uint32_t tile_base, uint32_t tile_index, int px, int py, uint32_t pal_bank) {
    uint32_t tile_addr = tile_base + tile_index * 32u + (uint32_t)py * 4u + (uint32_t)(px / 2);
    uint8_t byte = mem_read8(tile_addr);
    uint8_t nibble = (uint8_t)((px & 1) ? (byte >> 4) : (byte & 0xF));
    if (nibble == 0) {
        return BG_PIXEL_TRANSPARENT;
    }
    uint32_t pal_addr = BG_PALETTE_BASE + pal_bank * 32u + (uint32_t)nibble * 2u;
    return (uint16_t)(mem_read16(pal_addr) & BGR555_MASK);
}

/* Tile de 8bpp: 64 bytes, 1 byte por pixel, UNA sola paleta de 256
 * colores (sin banco, ocupa toda la paleta de BG). Índice 0 =
 * transparente, igual que en 4bpp. */
static uint16_t sample_pixel_8bpp(uint32_t tile_base, uint32_t tile_index, int px, int py) {
    uint32_t tile_addr = tile_base + tile_index * 64u + (uint32_t)py * 8u + (uint32_t)px;
    uint8_t index = mem_read8(tile_addr);
    if (index == 0) {
        return BG_PIXEL_TRANSPARENT;
    }
    uint32_t pal_addr = BG_PALETTE_BASE + (uint32_t)index * 2u;
    return (uint16_t)(mem_read16(pal_addr) & BGR555_MASK);
}

void bg_render_text_layer(int bg_index, uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]) {
    uint16_t cnt = mem_read16(BGCNT_ADDR[bg_index]);
    uint32_t char_base = VRAM_BASE + (uint32_t)((cnt >> BGCNT_CHARBASE_SHIFT) & BGCNT_CHARBASE_MASK) * 0x4000u;
    uint32_t screen_base = VRAM_BASE + (uint32_t)((cnt >> BGCNT_SCREENBASE_SHIFT) & BGCNT_SCREENBASE_MASK) * 0x800u;
    int is_8bpp = (cnt & BGCNT_256COLOR) != 0;

    /* Tamaño real del mapa (GBATEK "BG Screen Size"):
     *   0 = 32x32 tiles (1 bloque), 1 = 64x32 (2 bloques lado a lado),
     *   2 = 32x64 (2 bloques uno arriba del otro), 3 = 64x64 (4 bloques,
     *   orden: arriba-izq, arriba-der, abajo-izq, abajo-der). */
    uint32_t size_sel = (uint32_t)((cnt >> BGCNT_SCREENSIZE_SHIFT) & BGCNT_SCREENSIZE_MASK);
    uint32_t map_w_tiles = (size_sel & 1u) ? 64u : 32u;
    uint32_t map_h_tiles = (size_sel & 2u) ? 64u : 32u;

    /* HOFS/VOFS son de 9 bits reales (0-511), el resto se ignora. */
    uint32_t hofs = (uint32_t)(mem_read16(BGHOFS_ADDR[bg_index]) & 0x1FFu);
    uint32_t vofs = (uint32_t)(mem_read16(BGVOFS_ADDR[bg_index]) & 0x1FFu);

    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        uint32_t world_y = ((uint32_t)y + vofs) % (map_h_tiles * 8u);
        uint32_t tile_y = world_y / 8u;
        uint32_t py_in_tile = world_y % 8u;

        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            uint32_t world_x = ((uint32_t)x + hofs) % (map_w_tiles * 8u);
            uint32_t tile_x = world_x / 8u;
            uint32_t px_in_tile = world_x % 8u;

            /* Selecciona el bloque de pantalla real según el cuadrante
             * -- solo importa para tamaños 1-3 (GBATEK "BG Screen Data"). */
            uint32_t block_x = tile_x / 32u;
            uint32_t block_y = tile_y / 32u;
            uint32_t local_tile_x = tile_x % 32u;
            uint32_t local_tile_y = tile_y % 32u;
            uint32_t block_index;
            switch (size_sel) {
                case 1: block_index = block_x; break;
                case 2: block_index = block_y; break;
                case 3: block_index = block_y * 2u + block_x; break;
                default: block_index = 0u; break;
            }

            uint32_t map_entry_addr = screen_base + block_index * 0x800u
                + (local_tile_y * 32u + local_tile_x) * 2u;
            uint16_t entry = mem_read16(map_entry_addr);

            uint32_t tile_num = (uint32_t)(entry & 0x3FFu);
            int flip_h = (entry >> 10) & 1;
            int flip_v = (entry >> 11) & 1;
            uint32_t pal_bank = (uint32_t)((entry >> 12) & 0xFu);

            int sx = flip_h ? (int)(7u - px_in_tile) : (int)px_in_tile;
            int sy = flip_v ? (int)(7u - py_in_tile) : (int)py_in_tile;

            framebuffer[y][x] = is_8bpp
                ? sample_pixel_8bpp(char_base, tile_num, sx, sy)
                : sample_pixel_4bpp(char_base, tile_num, sx, sy, pal_bank);
        }
    }
}
