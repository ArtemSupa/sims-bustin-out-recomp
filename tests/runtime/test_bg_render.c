/* Test funcional del renderizador de fondos en modo texto
 * (src/runtime/bg_render.c, continuación del sexto subsistema de la
 * Fase 4). Sin ningún llamador real confirmado todavía (no se encontró
 * dónde el juego configura DISPCNT -- ver docs/DECISIONS.md
 * 2026-10-19), así que se prueba con datos sintéticos, siguiendo el
 * formato EXACTO de GBATEK ("BG Control"/"BG Text Screen") -- mismo
 * criterio ya usado para CpuSet/CpuFastSet en el paso de BIOS.
 *
 * Escenarios: tile 4bpp simple (incluida transparencia real del índice
 * de paleta 0), flip horizontal+vertical, tile 8bpp, scroll con
 * wraparound real, y los 4 tamaños de mapa (incluida la selección real
 * de bloque de pantalla por cuadrante en el tamaño 64x64).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "bg_render.h"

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

static uint16_t g_fb[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];

/* Limpia VRAM/paleta y arma BG0CNT con char_base/screen_base propios
 * de cada escenario (bloques de VRAM bien separados para no pisarse). */
static void reset_bg0(uint32_t char_block, uint32_t screen_block, int is_8bpp, uint32_t size_sel) {
    for (uint32_t off = 0; off < 0x18000u; off += 4u) {
        mem_write32(0x06000000u + off, 0u);
    }
    for (uint32_t off = 0; off < 0x400u; off += 4u) {
        mem_write32(0x05000000u + off, 0u);
    }
    uint16_t cnt = (uint16_t)((char_block << BGCNT_CHARBASE_SHIFT) |
                              (screen_block << BGCNT_SCREENBASE_SHIFT) |
                              (size_sel << BGCNT_SCREENSIZE_SHIFT) |
                              (is_8bpp ? BGCNT_256COLOR : 0));
    mem_write16(REG_BG0CNT, cnt);
    mem_write16(REG_BG0HOFS, 0);
    mem_write16(REG_BG0VOFS, 0);
}

static void set_tile_4bpp_pixel(uint32_t char_base, uint32_t tile_num, int px, int py, uint8_t index4) {
    uint32_t addr = char_base + tile_num * 32u + (uint32_t)py * 4u + (uint32_t)(px / 2);
    uint8_t cur = mem_read8(addr);
    if (px & 1) {
        cur = (uint8_t)((cur & 0x0F) | (index4 << 4));
    } else {
        cur = (uint8_t)((cur & 0xF0) | index4);
    }
    mem_write8(addr, cur);
}

static void set_tile_8bpp_pixel(uint32_t char_base, uint32_t tile_num, int px, int py, uint8_t index8) {
    mem_write8(char_base + tile_num * 64u + (uint32_t)py * 8u + (uint32_t)px, index8);
}

static void set_map_entry(uint32_t screen_base, uint32_t block, uint32_t tx, uint32_t ty, uint16_t entry) {
    mem_write16(screen_base + block * 0x800u + (ty * 32u + tx) * 2u, entry);
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);

    const uint32_t VRAM = 0x06000000u;
    const uint32_t PAL = 0x05000000u;

    /* --- Escenario 1: tile 4bpp simple + transparencia real (índice 0). --- */
    reset_bg0(0u, 2u, 0, 0u); /* char_base=bloque0, screen_base=bloque2 (0x1000), 4bpp, 32x32 */
    mem_write16(PAL + 1u * 2u, 0x1234u); /* paleta banco0, índice1 */
    set_tile_4bpp_pixel(VRAM, 0u, 0, 0, 1u); /* tile0, pixel(0,0)=índice1 */
    /* pixel(1,0) queda en índice0 (transparente) -- nunca se escribió. */
    set_map_entry(VRAM + 0x1000u, 0u, 0u, 0u, 0u); /* tile(0,0) de la pantalla = tile0, sin flip, banco0 */

    memset(g_fb, 0xAA, sizeof(g_fb));
    bg_render_text_layer(0, g_fb);
    CHECK("4bpp simple: pixel(0,0) = color real de la paleta", g_fb[0][0], 0x1234u);
    CHECK("4bpp simple: pixel(1,0) = transparente (índice 0)", g_fb[0][1], BG_PIXEL_TRANSPARENT);

    /* --- Escenario 2: flip horizontal + vertical. --- */
    reset_bg0(0u, 2u, 0, 0u);
    mem_write16(PAL + 2u * 2u, 0x2222u);
    set_tile_4bpp_pixel(VRAM, 1u, 0, 0, 2u); /* tile1, esquina SUPERIOR-IZQUIERDA real = índice2 */
    set_map_entry(VRAM + 0x1000u, 0u, 0u, 0u, (uint16_t)(1u | (1u << 10) | (1u << 11))); /* tile1, flip H+V */

    memset(g_fb, 0xAA, sizeof(g_fb));
    bg_render_text_layer(0, g_fb);
    CHECK("flip H+V: la esquina INFERIOR-DERECHA en pantalla muestra el pixel real",
          g_fb[7][7], 0x2222u);
    CHECK("flip H+V: la esquina superior-izquierda en pantalla queda transparente",
          g_fb[0][0], BG_PIXEL_TRANSPARENT);

    /* --- Escenario 3: tile 8bpp (una sola paleta de 256, sin bancos). --- */
    reset_bg0(1u, 2u, 1, 0u); /* char_base=bloque1 (0x4000, no se cruza con 4bpp) */
    mem_write16(PAL + 42u * 2u, 0x5555u);
    set_tile_8bpp_pixel(VRAM + 0x4000u, 0u, 0, 0, 42u);
    set_map_entry(VRAM + 0x1000u, 0u, 0u, 0u, 0u);

    memset(g_fb, 0xAA, sizeof(g_fb));
    bg_render_text_layer(0, g_fb);
    CHECK("8bpp: pixel(0,0) = color real de la paleta (índice 42)", g_fb[0][0], 0x5555u);
    CHECK("8bpp: pixel(1,0) = transparente (índice 0)", g_fb[0][1], BG_PIXEL_TRANSPARENT);

    /* --- Escenario 4: scroll (HOFS) con wraparound real en un mapa 32x32. --- */
    reset_bg0(0u, 2u, 0, 0u);
    mem_write16(PAL + 3u * 2u, 0x3333u);
    set_tile_4bpp_pixel(VRAM, 2u, 0, 0, 3u); /* tile2, pixel(0,0)=índice3 */
    set_map_entry(VRAM + 0x1000u, 0u, 0u, 0u, 2u); /* tile(0,0) de la pantalla = tile2 */
    mem_write16(REG_BG0HOFS, 250u); /* 250 + 6 = 256 = ancho real del mapa (32*8) -> da la vuelta a 0 */

    memset(g_fb, 0xAA, sizeof(g_fb));
    bg_render_text_layer(0, g_fb);
    CHECK("scroll: x=6 con HOFS=250 da la vuelta exacta a tile(0,0)", g_fb[0][6], 0x3333u);
    CHECK("scroll: x=0 (antes de dar la vuelta) cae en tile vacío", g_fb[0][0], BG_PIXEL_TRANSPARENT);

    /* --- Escenario 5: mapa 64x64 (tamaño 3), selección real de los 4
     * bloques de pantalla por cuadrante. --- */
    const uint32_t screen_base_big = VRAM + 0x1000u;
    reset_bg0(0u, 2u, 0, 3u);
    /* Cada bloque usa su tile de color distinto. */
    mem_write16(PAL + 4u * 2u, 0x4001u);
    mem_write16(PAL + 5u * 2u, 0x4002u);
    mem_write16(PAL + 6u * 2u, 0x4003u);
    mem_write16(PAL + 7u * 2u, 0x4004u);
    set_tile_4bpp_pixel(VRAM, 4u, 0, 0, 4u);
    set_tile_4bpp_pixel(VRAM, 5u, 0, 0, 5u);
    set_tile_4bpp_pixel(VRAM, 6u, 0, 0, 6u);
    set_tile_4bpp_pixel(VRAM, 7u, 0, 0, 7u);
    set_map_entry(screen_base_big, 0u, 0u, 0u, 4u); /* bloque0 = arriba-izq */
    set_map_entry(screen_base_big, 1u, 0u, 0u, 5u); /* bloque1 = arriba-der */
    set_map_entry(screen_base_big, 2u, 0u, 0u, 6u); /* bloque2 = abajo-izq */
    set_map_entry(screen_base_big, 3u, 0u, 0u, 7u); /* bloque3 = abajo-der */

    mem_write16(REG_BG0HOFS, 0); mem_write16(REG_BG0VOFS, 0);
    memset(g_fb, 0xAA, sizeof(g_fb));
    bg_render_text_layer(0, g_fb);
    CHECK("64x64: bloque arriba-izquierda", g_fb[0][0], 0x4001u);

    mem_write16(REG_BG0HOFS, 256); mem_write16(REG_BG0VOFS, 0);
    memset(g_fb, 0xAA, sizeof(g_fb));
    bg_render_text_layer(0, g_fb);
    CHECK("64x64: bloque arriba-derecha", g_fb[0][0], 0x4002u);

    mem_write16(REG_BG0HOFS, 0); mem_write16(REG_BG0VOFS, 256);
    memset(g_fb, 0xAA, sizeof(g_fb));
    bg_render_text_layer(0, g_fb);
    CHECK("64x64: bloque abajo-izquierda", g_fb[0][0], 0x4003u);

    mem_write16(REG_BG0HOFS, 256); mem_write16(REG_BG0VOFS, 256);
    memset(g_fb, 0xAA, sizeof(g_fb));
    bg_render_text_layer(0, g_fb);
    CHECK("64x64: bloque abajo-derecha", g_fb[0][0], 0x4004u);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: renderizador de fondos en modo texto -- 4bpp/8bpp, "
               "transparencia real, flip H+V, scroll con wraparound, y los "
               "4 tamanios de mapa con seleccion real de bloque por "
               "cuadrante\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
