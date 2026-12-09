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
    /* ...y despues DESHABILITAR los 128 sprites, porque una entrada de
     * OAM en cero NO es "no hay sprite": es un sprite perfectamente
     * valido en (0,0), tile 0, prioridad 0 (GBATEK -- el bit de
     * deshabilitado es attr0 bit9, y vale 0). Con OAM a cero, cualquier
     * escenario que dibuje algo en el tile 0 de OBJ VRAM tiene 128
     * sprites encimados en la esquina, todos con la prioridad mas alta.
     *
     * Los escenarios que ya existian pasaban igual porque sus sprites
     * dibujaban exactamente lo mismo que los fantasmas, asi que la
     * diferencia no se notaba. El primer escenario que puso un sprite
     * con prioridad 1 debajo de un fondo se encontro con que ganaba el
     * sprite, y la causa no tenia nada que ver con lo que probaba. */
    for (int i = 0; i < 128; i++) {
        mem_write16(OAM_BASE + (uint32_t)i * OAM_ENTRY_STRIDE, UINT16_C(0x0200));
    }
    mem_write16(REG_DISPCNT, 0);
    /* Sin esto, el BLDCNT que deje un escenario se le aplica al
     * siguiente y los colores esperados dejan de cerrar por una razon
     * que no tiene nada que ver con lo que ese escenario prueba. */
    mem_write16(REG_BLDCNT, 0);
    mem_write16(REG_BLDALPHA, 0);
    mem_write16(REG_BLDY, 0);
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

    /* ── Alpha blending de punta a punta ───────────────────────────
     *
     * Lo que esto prueba, y que los tests de blend.c NO pueden probar:
     * que el compositor CONSERVE el pixel que quedo debajo. La formula
     * se testea aparte con arreglos armados a mano; aca el "de abajo"
     * lo tiene que producir la composicion real, y esa contabilidad es
     * la parte que mas facil sale mal (se escribe en dos lugares
     * distintos, composite_bg_layer y obj_render).
     *
     * El escenario es el REAL del juego: BLDCNT=0x1042 (target1=BG1,
     * target2=OBJ) con BLDALPHA=0x0808. Un sprite de prioridad 1 y BG1
     * de prioridad 0 encima: el compositor dibuja de atras hacia
     * adelante, asi que el sprite va primero y BG1 lo pisa.
     *
     * Rojo puro arriba (31,0,0) sobre azul puro abajo (0,0,31), al 50%,
     * da (15,0,15). Elegidos asi a proposito: si la contabilidad del
     * "de abajo" estuviera rota el resultado seria rojo puro (sin
     * mezclar) o violeta a medias con el backdrop, y los tres valores
     * se distinguen de un vistazo. */
    clear_all();
    mem_write16(REG_DISPCNT, (uint16_t)(0x0200u | 0x1000u)); /* modo0, BG1 + OBJ */
    setup_bg(1, 0u, 16u, 0u);                     /* BG1 prioridad 0 (arriba) */
    mem_write16(BG_PALETTE_BASE, 0x0000u);        /* backdrop negro */
    mem_write16(BG_PALETTE_BASE + 1u * 2u, 0x001Fu);   /* BG1: rojo puro */
    set_bg_tile_pixel(0u, 0u, 0, 0, 1u);
    mem_write16(OBJ_PALETTE_BASE + 1u * 2u, 0x7C00u);  /* OBJ: azul puro */
    set_obj_tile_pixel(0u, 0, 0, 1u);
    set_oam(0, 0u /*Y=0*/, 0u /*X=0*/, 0x0400u /*tile0, prioridad1*/);
    mem_write16(REG_BLDCNT, 0x1042u);
    mem_write16(REG_BLDALPHA, 0x0808u);
    memset(g_fb, 0xAA, sizeof(g_fb));
    compositor_render_frame(g_fb);
    CHECK("alpha real: BG1 rojo sobre sprite azul al 50% da (15,0,15)",
          g_fb[0][0], 0x3C0Fu);

    /* Mismo escenario SIN el sprite: debajo de BG1 queda el backdrop,
     * que no es segundo target, asi que BG1 se dibuja OPACO. Es la
     * mitad del contrato que mas facil se pierde: si se mezclara contra
     * lo que haya, todo BG1 saldria semitransparente siempre. */
    clear_all();
    mem_write16(REG_DISPCNT, (uint16_t)(0x0200u | 0x1000u));
    setup_bg(1, 0u, 16u, 0u);
    mem_write16(BG_PALETTE_BASE, 0x0000u);
    mem_write16(BG_PALETTE_BASE + 1u * 2u, 0x001Fu);
    set_bg_tile_pixel(0u, 0u, 0, 0, 1u);
    mem_write16(REG_BLDCNT, 0x1042u);
    mem_write16(REG_BLDALPHA, 0x0808u);
    memset(g_fb, 0xAA, sizeof(g_fb));
    compositor_render_frame(g_fb);
    CHECK("alpha real: BG1 sobre el backdrop (no es target2) queda opaco",
          g_fb[0][0], 0x001Fu);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: compositor multi-capa -- backdrop real, prioridad "
               "entre fondos, empate BG vs OBJ (gana el sprite), "
               "prioridad y empate entre sprites, BG2 afin NO dibujado "
               "en modo1, y alpha blending real con el pixel de abajo que "
               "produce la composicion\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
