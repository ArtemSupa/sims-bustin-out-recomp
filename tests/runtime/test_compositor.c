/* Test funcional del compositor multi-capa (src/runtime/compositor.c,
 * cierre del sexto subsistema de la Fase 4 -- "PPU"). Reglas de
 * prioridad y empate verificadas contra documentación real antes de
 * implementar (ver docs/DECISIONS.md 2026-10-19): a igual prioridad
 * numérica, el sprite gana sobre cualquier fondo; entre fondos,
 * BG0 > BG1 > BG2 > BG3; entre sprites, el índice OAM más bajo gana.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "ppu.h"
#include "bg_render.h"
#include "obj_render.h"
#include "compositor.h"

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

static void clear_all(void) {
    for (uint32_t off = 0; off < 0x18000u; off += 4u) {
        mem_write32(0x06000000u + off, 0u);
    }
    for (uint32_t off = 0; off < 0x400u; off += 4u) {
        mem_write32(0x05000000u + off, 0u);
    }
    for (uint32_t off = 0; off < 0x400u; off += 4u) {
        mem_write32(0x07000000u + off, 0u);
    }
    mem_write16(REG_DISPCNT, 0);
}

static void setup_bg(int bg_index, uint32_t char_block, uint32_t screen_block, uint32_t priority) {
    static const uint32_t CNT_ADDR[4] = {REG_BG0CNT, REG_BG1CNT, REG_BG2CNT, REG_BG3CNT};
    uint16_t cnt = (uint16_t)((char_block << BGCNT_CHARBASE_SHIFT) |
                              (screen_block << BGCNT_SCREENBASE_SHIFT) |
                              priority);
    mem_write16(CNT_ADDR[bg_index], cnt);
}

static void set_bg_tile_pixel(uint32_t char_block, uint32_t tile_num, int px, int py, uint8_t index4) {
    uint32_t addr = 0x06000000u + char_block * 0x4000u + tile_num * 32u + (uint32_t)py * 4u + (uint32_t)(px / 2);
    uint8_t cur = mem_read8(addr);
    cur = (px & 1) ? (uint8_t)((cur & 0x0F) | (index4 << 4)) : (uint8_t)((cur & 0xF0) | index4);
    mem_write8(addr, cur);
}

static void set_oam(int idx, uint16_t attr0, uint16_t attr1, uint16_t attr2) {
    uint32_t base = OAM_BASE + (uint32_t)idx * OAM_ENTRY_STRIDE;
    mem_write16(base + 0u, attr0);
    mem_write16(base + 2u, attr1);
    mem_write16(base + 4u, attr2);
}

static void set_obj_tile_pixel(uint32_t tile_num, int px, int py, uint8_t index4) {
    uint32_t addr = OBJ_VRAM_BASE + tile_num * 32u + (uint32_t)py * 4u + (uint32_t)(px / 2);
    uint8_t cur = mem_read8(addr);
    cur = (px & 1) ? (uint8_t)((cur & 0x0F) | (index4 << 4)) : (uint8_t)((cur & 0xF0) | index4);
    mem_write8(addr, cur);
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);

    /* --- Escenario A: solo backdrop (nada habilitado). --- */
    clear_all();
    mem_write16(BG_PALETTE_BASE, 0x1111u); /* paleta BG, entrada 0 = backdrop */
    memset(g_fb, 0xAA, sizeof(g_fb));
    compositor_render_frame(g_fb);
    CHECK("backdrop solo: esquina (0,0)", g_fb[0][0], 0x1111u);
    CHECK("backdrop solo: centro (80,120)", g_fb[80][120], 0x1111u);

    /* --- Escenario B: BG0 (prioridad 0) sobre BG1 (prioridad 1), y
     * transparencia real dejando ver BG1 donde BG0 no cubre. --- */
    clear_all();
    mem_write16(REG_DISPCNT, (uint16_t)(0x0100u | 0x0200u)); /* modo0, BG0+BG1 habilitados */
    setup_bg(0, 0u, 16u, 0u); /* BG0: char bloque0, screen bloque16, prioridad0 */
    setup_bg(1, 1u, 17u, 1u); /* BG1: char bloque1, screen bloque17, prioridad1 */
    mem_write16(BG_PALETTE_BASE + 1u * 2u, 0xB000u); /* color de BG0 */
    mem_write16(BG_PALETTE_BASE + 2u * 2u, 0xB111u); /* color de BG1 */
    set_bg_tile_pixel(0u, 0u, 0, 0, 1u); /* BG0: tile0 pixel(0,0) opaco */
    set_bg_tile_pixel(1u, 0u, 1, 0, 2u); /* BG1: tile0 pixel(1,0) opaco (BG0 transparente ahí) */
    memset(g_fb, 0xAA, sizeof(g_fb));
    compositor_render_frame(g_fb);
    CHECK("prioridad: BG0 (prioridad0) gana en (0,0)", g_fb[0][0], 0x3000u);
    CHECK("transparencia real: BG1 se ve en (1,0) donde BG0 es transparente",
          g_fb[0][1], 0x3111u);

    /* --- Escenario C: empate BG0 vs sprite, misma prioridad -> gana
     * el sprite (GBATEK). --- */
    clear_all();
    mem_write16(REG_DISPCNT, (uint16_t)(0x0100u | 0x1000u)); /* modo0, BG0 + OBJ habilitados */
    setup_bg(0, 0u, 16u, 0u); /* BG0 prioridad0 */
    mem_write16(BG_PALETTE_BASE + 1u * 2u, 0xC000u);
    set_bg_tile_pixel(0u, 0u, 0, 0, 1u); /* BG0 opaco en (0,0) (y en cada esquina de tile por el mapa en 0) */
    mem_write16(OBJ_PALETTE_BASE + 1u * 2u, 0xC111u);
    set_obj_tile_pixel(0u, 0, 0, 1u);
    set_oam(0, 0u /*Y=0*/, 0u /*X=0*/, 0u /*tile0, prioridad0*/);
    memset(g_fb, 0xAA, sizeof(g_fb));
    compositor_render_frame(g_fb);
    CHECK("empate BG vs OBJ: gana el sprite en (0,0)", g_fb[0][0], 0x4111u);

    /* --- Escenario D: 2 sprites, prioridad distinta (gana prioridad0)
     * y, a igual prioridad, gana el índice OAM más bajo. --- */
    clear_all();
    mem_write16(REG_DISPCNT, 0x1000u); /* solo OBJ */
    mem_write16(OBJ_PALETTE_BASE + 1u * 2u, 0xD002u); /* sprite indice1, prioridad2 */
    mem_write16(OBJ_PALETTE_BASE + 2u * 2u, 0xD000u); /* sprite indice0, prioridad0 (gana) */
    set_obj_tile_pixel(0u, 0, 0, 1u);
    set_obj_tile_pixel(1u, 0, 0, 2u);
    set_oam(1, 10u, 10u, (uint16_t)(0u | (2u << ATTR2_PRIORITY_SHIFT))); /* indice1: tile0, prioridad2 */
    set_oam(0, 10u, 10u, (uint16_t)(1u | (0u << ATTR2_PRIORITY_SHIFT))); /* indice0: tile1, prioridad0 */
    memset(g_fb, 0xAA, sizeof(g_fb));
    compositor_render_frame(g_fb);
    CHECK("prioridad entre sprites: gana prioridad0 (indice0) sobre prioridad2 (indice1)",
          g_fb[10][10], 0x5000u);

    clear_all();
    mem_write16(REG_DISPCNT, 0x1000u);
    mem_write16(OBJ_PALETTE_BASE + 1u * 2u, 0xD102u); /* sprite indice5 */
    mem_write16(OBJ_PALETTE_BASE + 2u * 2u, 0xD100u); /* sprite indice0 (mismo prioridad, gana por indice) */
    set_obj_tile_pixel(0u, 0, 0, 1u);
    set_obj_tile_pixel(1u, 0, 0, 2u);
    set_oam(5, 20u, 20u, (uint16_t)(0u | (1u << ATTR2_PRIORITY_SHIFT)));
    set_oam(0, 20u, 20u, (uint16_t)(1u | (1u << ATTR2_PRIORITY_SHIFT)));
    memset(g_fb, 0xAA, sizeof(g_fb));
    compositor_render_frame(g_fb);
    CHECK("empate entre sprites (misma prioridad): gana el indice OAM mas bajo (0)",
          g_fb[20][20], 0x5100u);

    /* --- Escenario E: modo1 -- BG2 (afin, deferido) NO se dibuja aunque
     * esté habilitado y tenga datos reales. --- */
    clear_all();
    mem_write16(REG_DISPCNT, (uint16_t)(1u | 0x0400u)); /* modo1, BG2 habilitado */
    setup_bg(2, 0u, 16u, 0u);
    mem_write16(BG_PALETTE_BASE, 0xE000u); /* backdrop distinguible */
    mem_write16(BG_PALETTE_BASE + 1u * 2u, 0xE111u);
    set_bg_tile_pixel(0u, 0u, 0, 0, 1u); /* si se interpretara como texto, esto se veria */
    memset(g_fb, 0xAA, sizeof(g_fb));
    compositor_render_frame(g_fb);
    CHECK("modo1: BG2 (afin, deferido) no se dibuja -- queda el backdrop",
          g_fb[0][0], 0x6000u);

    /* ── Bit15 de una entrada de paleta: el hardware lo IGNORA ──────
     *
     * Las expectativas de arriba usan el valor ENMASCARADO a 15 bits
     * aunque la paleta se escribe con el bit15 encendido (0xB000...), a
     * propósito: así este test ejercita el enmascarado en vez de
     * esquivarlo. Antes esperaban el valor sin enmascarar, y eso estaba
     * MAL contra hardware real (GBATEK: BGR555, el bit15 no se usa).
     *
     * El caso de abajo es el que importa de verdad, y no es teórico: es
     * el bug de color que el usuario reportó contra una GBA física en el
     * logo de EA. Esa paleta tiene una entrada con valor 0xFFFF, que es
     * blanco puro para el hardware pero coincide EXACTO con nuestro
     * sentinel BG_PIXEL_TRANSPARENT -- sin enmascarar, el renderizador
     * la tomaba por "no dibujar" y dejaba ver el backdrop negro (1153
     * píxeles de la esfera metálica salían negros). Ver
     * docs/DECISIONS.md 2026-11-25. */
    clear_all();
    mem_write16(REG_DISPCNT, 0x0100u);            /* modo0, BG0 */
    setup_bg(0, 0u, 16u, 0u);
    mem_write16(BG_PALETTE_BASE, 0x0000u);        /* backdrop negro */
    mem_write16(BG_PALETTE_BASE + 1u * 2u, 0xFFFFu); /* blanco CON bit15, como la ROM real */
    set_bg_tile_pixel(0u, 0u, 0, 0, 1u);
    memset(g_fb, 0xAA, sizeof(g_fb));
    compositor_render_frame(g_fb);
    CHECK("paleta 0xFFFF es BLANCO, no transparente (bug real del logo de EA)",
          g_fb[0][0], 0x7FFFu);
    check_true("...y no deja ver el backdrop negro",
               g_fb[0][0] != 0x0000u);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: compositor multi-capa -- backdrop real, prioridad "
               "entre fondos, empate BG vs OBJ (gana el sprite), "
               "prioridad y empate entre sprites, y BG2 afin NO dibujado "
               "en modo1\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
