/* Test funcional del renderizador de sprites (src/runtime/obj_render.c,
 * continuación del sexto subsistema de la Fase 4). Sin llamador real
 * confirmado todavía (mismo motivo que bg_render.c -- no se encontró
 * dónde el juego configura los registros de video, ver
 * docs/DECISIONS.md 2026-10-19), probado con datos sintéticos contra
 * el formato real de OAM (GBATEK, verificado contra documentación real
 * -- no memoria sin chequear -- antes de implementar: confirmé el
 * layout exacto de attr0/attr1/attr2, el quirk real de que el
 * direccionamiento de tiles de OBJ SIEMPRE usa "granos" de 32 bytes
 * incluso en 8bpp, y la diferencia entre mapeo 1D/2D).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "ppu.h"
#include "obj_render.h"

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
    memset(g_fb, 0xAA, sizeof(g_fb)); /* 0xAAAA: ni un color real ni TRANSPARENT, para detectar "no se tocó" */
}

static void set_oam(int idx, uint16_t attr0, uint16_t attr1, uint16_t attr2) {
    uint32_t base = OAM_BASE + (uint32_t)idx * OAM_ENTRY_STRIDE;
    mem_write16(base + 0u, attr0);
    mem_write16(base + 2u, attr1);
    mem_write16(base + 4u, attr2);
}

static void set_tile_4bpp_pixel(uint32_t tile_num, int px, int py, uint8_t index4) {
    uint32_t addr = OBJ_VRAM_BASE + tile_num * 32u + (uint32_t)py * 4u + (uint32_t)(px / 2);
    uint8_t cur = mem_read8(addr);
    cur = (px & 1) ? (uint8_t)((cur & 0x0F) | (index4 << 4)) : (uint8_t)((cur & 0xF0) | index4);
    mem_write8(addr, cur);
}

static void set_tile_8bpp_pixel(uint32_t tile_num, int px, int py, uint8_t index8) {
    mem_write8(OBJ_VRAM_BASE + tile_num * 32u + (uint32_t)py * 8u + (uint32_t)px, index8);
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);

    /* --- Escenario 1: sprite 8x8, 4bpp, simple, con transparencia real. --- */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 1u * 2u, 0x1234u);
    set_tile_4bpp_pixel(0u, 0, 0, 1u);
    set_oam(0, 20u /*Y*/, 10u /*X*/, 0u /*tile0, banco0*/);
    obj_render_sprite(0, g_fb);
    CHECK("sprite simple: pixel(0,0) real", g_fb[20][10], 0x1234u);
    CHECK("sprite simple: pixel(1,0) transparente -> NO toca el framebuffer",
          g_fb[20][11], 0xAAAAu);

    /* --- Escenario 2: sprite deshabilitado -> no dibuja nada. --- */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 1u * 2u, 0x1234u);
    set_tile_4bpp_pixel(0u, 0, 0, 1u);
    set_oam(0, (uint16_t)(20u | ATTR0_DISABLE_OR_DBLSIZE), 10u, 0u);
    obj_render_sprite(0, g_fb);
    CHECK("sprite deshabilitado: no toca el framebuffer", g_fb[20][10], 0xAAAAu);

    /* --- Escenario 3: flip, sobre un sprite de 16x16 (2x2 tiles). ---
     *
     * Los bits se escriben con su VALOR LITERAL, no con las constantes
     * del header, y H y V se prueban POR SEPARADO. Las dos cosas son a
     * proposito y no son pedanteria: la version anterior de este test
     * usaba `ATTR1_HFLIP | ATTR1_VFLIP` y comprobaba solo la esquina
     * opuesta en diagonal. Con eso, los dos bits podian estar en la
     * posicion EQUIVOCADA y el test pasaba igual -- que es exactamente lo
     * que paso: estuvieron en bit9/bit10 (que en realidad son parte del
     * indice de parametros afines) en vez de bit12/bit13, y el resultado
     * fue que NINGUN sprite del juego se volteo nunca. Un test que usa la
     * misma constante que el codigo no puede detectar que la constante
     * este mal; por eso aca va el numero crudo, tomado de GBATEK.
     *
     * GBATEK "OBJ Attribute 1": bit12 = flip horizontal, bit13 = flip
     * vertical (solo cuando el sprite NO es afin). */
    #define OAM_ATTR1_HFLIP_BIT UINT16_C(0x1000) /* bit12, de GBATEK */
    #define OAM_ATTR1_VFLIP_BIT UINT16_C(0x2000) /* bit13, de GBATEK */
    #define OAM_ATTR1_SIZE1_16  UINT16_C(0x4000) /* size=1 -> 16x16 */

    /* Solo flip HORIZONTAL: el pixel (0,0) del sprite tiene que aparecer
     * en la esquina superior-DERECHA, y la fila de arriba NO se mueve. */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 2u * 2u, 0x2222u);
    set_tile_4bpp_pixel(0u, 0, 0, 2u); /* pixel(0,0) del sprite completo */
    set_oam(0, 0u, 0u, 0u);
    mem_write16(OAM_BASE + 2u, (uint16_t)(OAM_ATTR1_HFLIP_BIT | OAM_ATTR1_SIZE1_16));
    obj_render_sprite(0, g_fb);
    CHECK("flip H solo: el pixel(0,0) va a la esquina superior-DERECHA",
          g_fb[0][15], 0x2222u);
    CHECK("flip H solo: NO se mueve en vertical (la esquina inferior queda libre)",
          g_fb[15][15], 0xAAAAu);
    CHECK("flip H solo: la esquina superior-izquierda queda transparente",
          g_fb[0][0], 0xAAAAu);

    /* Solo flip VERTICAL: el mismo pixel va a la esquina INFERIOR-izquierda. */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 2u * 2u, 0x2222u);
    set_tile_4bpp_pixel(0u, 0, 0, 2u);
    set_oam(0, 0u, 0u, 0u);
    mem_write16(OAM_BASE + 2u, (uint16_t)(OAM_ATTR1_VFLIP_BIT | OAM_ATTR1_SIZE1_16));
    obj_render_sprite(0, g_fb);
    CHECK("flip V solo: el pixel(0,0) va a la esquina INFERIOR-izquierda",
          g_fb[15][0], 0x2222u);
    CHECK("flip V solo: NO se mueve en horizontal",
          g_fb[15][15], 0xAAAAu);

    /* Los dos juntos: esquina opuesta en diagonal. */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 2u * 2u, 0x2222u);
    set_tile_4bpp_pixel(0u, 0, 0, 2u);
    set_oam(0, 0u, 0u, 0u);
    mem_write16(OAM_BASE + 2u,
                (uint16_t)(OAM_ATTR1_HFLIP_BIT | OAM_ATTR1_VFLIP_BIT | OAM_ATTR1_SIZE1_16));
    obj_render_sprite(0, g_fb);
    CHECK("flip H+V: el pixel(0,0) va a la esquina inferior-derecha",
          g_fb[15][15], 0x2222u);

    /* Guarda de regresion: los bits 9 y 10 son parte del indice de
     * parametros AFINES, no flips. Poniendolos en un sprite NO afin no
     * tiene que mover nada. Este es el caso que habria cazado el bug. */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 2u * 2u, 0x2222u);
    set_tile_4bpp_pixel(0u, 0, 0, 2u);
    set_oam(0, 0u, 0u, 0u);
    mem_write16(OAM_BASE + 2u, (uint16_t)(UINT16_C(0x0200) | UINT16_C(0x0400)
                                          | OAM_ATTR1_SIZE1_16));
    obj_render_sprite(0, g_fb);
    CHECK("los bits 9 y 10 NO son flips: el pixel(0,0) se queda arriba-izquierda",
          g_fb[0][0], 0x2222u);
    CHECK("los bits 9 y 10 NO son flips: la esquina opuesta queda transparente",
          g_fb[15][15], 0xAAAAu);

    /* --- Escenario 4: sprite 8bpp. --- */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 99u * 2u, 0x6666u);
    set_tile_8bpp_pixel(0u, 0, 0, 99u);
    set_oam(0, (uint16_t)(5u | ATTR0_256COLOR), 5u, 0u);
    obj_render_sprite(0, g_fb);
    CHECK("sprite 8bpp: pixel(0,0) real", g_fb[5][5], 0x6666u);

    /* --- Escenario 5: recorte real contra el borde de la pantalla
     * (X negativa -- sprite parcialmente fuera por la izquierda). --- */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 3u * 2u, 0x3333u);
    set_tile_4bpp_pixel(0u, 0, 0, 3u); /* pixel(0,0) del tile */
    set_tile_4bpp_pixel(0u, 7, 0, 3u); /* pixel(7,0): el que SI entra en pantalla */
    /* X = -5: el sprite ocupa pantalla_x -5..2; pixel(7,0) cae en pantalla_x=2 (visible),
     * pixel(0,0) cae en pantalla_x=-5 (recortado, no debe crashear ni escribirse). */
    set_oam(0, 50u, (uint16_t)((uint16_t)(-5) & 0x1FFu), 0u);
    obj_render_sprite(0, g_fb);
    CHECK("recorte: el pixel visible (pantalla_x=2) SI se dibuja", g_fb[50][2], 0x3333u);
    check_true("recorte: no crasheo al recortar los pixeles fuera de pantalla", 1);

    /* --- Escenario 6: mapeo 2D vs 1D real, sprite de 2x2 tiles, 4bpp. --- */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 4u * 2u, 0x4000u); /* tile usado por 2D en (1,0) */
    mem_write16(OBJ_PALETTE_BASE + 5u * 2u, 0x5000u); /* tile usado por 1D en (1,0) */
    /* Mapeo 2D: granulo(0,1) = tile_num(10) + 0*32 + 1 = 11. */
    set_tile_4bpp_pixel(11u, 0, 0, 4u);
    /* Mapeo 1D: granulo(0,1) = tile_num(10) + (0*2+1)*1 = 11 -- COINCIDE
     * con 2D para un sprite de 2 de ancho en la primera fila, asi que se
     * prueba la SEGUNDA fila (ty=1,tx=0), donde 2D y 1D difieren de verdad:
     *   2D: granulo(1,0) = 10 + 1*32 + 0 = 42
     *   1D: granulo(1,0) = 10 + (1*2+0)*1 = 12 */
    set_tile_4bpp_pixel(42u, 0, 0, 4u); /* lo que 2D va a leer */
    set_tile_4bpp_pixel(12u, 0, 0, 5u); /* lo que 1D va a leer (distinto) */
    set_oam(0, 0u, 0u, 10u /*tile_num*/);
    mem_write16(OAM_BASE + 2u, (uint16_t)(1u << ATTR1_SIZE_SHIFT)); /* size1 = 16x16 = 2x2 tiles */

    mem_write16(REG_DISPCNT, 0u); /* bit6=0 => 2D */
    memset(g_fb, 0xAA, sizeof(g_fb));
    obj_render_sprite(0, g_fb);
    CHECK("mapeo 2D: fila 1 (tile local (1,0)) lee el grano real 42", g_fb[8][0], 0x4000u);

    mem_write16(REG_DISPCNT, DISPCNT_OBJ_MAP_1D); /* bit6=1 => 1D */
    memset(g_fb, 0xAA, sizeof(g_fb));
    obj_render_sprite(0, g_fb);
    CHECK("mapeo 1D: fila 1 (tile local (1,0)) lee el grano real 12", g_fb[8][0], 0x5000u);

    /* --- Escenario 7: 2 sprites compuestos sin pisarse en sus zonas
     * transparentes. --- */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 6u * 2u, 0x7001u);
    mem_write16(OBJ_PALETTE_BASE + 7u * 2u, 0x7002u);
    set_tile_4bpp_pixel(0u, 0, 0, 6u);
    set_tile_4bpp_pixel(1u, 0, 0, 7u);
    set_oam(0, 30u, 30u, 0u);
    set_oam(1, 30u, 40u, 1u);
    obj_render_sprite(0, g_fb);
    obj_render_sprite(1, g_fb);
    CHECK("composicion: sprite 0 visible", g_fb[30][30], 0x7001u);
    CHECK("composicion: sprite 1 visible", g_fb[30][40], 0x7002u);

    /* --- La coordenada Y es SIN SIGNO (0-255) y envuelve en 256. ---
     *
     * Este es el caso que tapo un bug grave y silencioso durante toda la
     * Fase 5: la Y se leia como `int8_t`, asi que cualquier sprite con
     * y >= 128 pasaba a ser negativo (y=144 -> -112), se consideraba
     * arriba de la pantalla y se descartaba ENTERO. Efecto real: TODO
     * sprite en la mitad inferior de la pantalla era invisible.
     *
     * Sobrevivio tanto porque el caso que uno prueba primero -- un sprite
     * asomando por ARRIBA -- da el MISMO resultado visible con las dos
     * interpretaciones. Los casos de abajo son justo los que las
     * distinguen. Se encontro comparando contra hardware real
     * (2026-11-26: el prompt "(A) Selec." que faltaba en la pantalla del
     * nombre, con OAM/VRAM/paleta/registros todos identicos al real). */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 2u, 0x1234u);
    set_tile_4bpp_pixel(0u, 0, 0, 1u);
    set_oam(0, 144u, 100u, 0u);
    obj_render_sprite(0, g_fb);
    CHECK("Y sin signo: un sprite en y=144 se dibuja en la fila 144",
          g_fb[144][100], 0x1234u);

    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 2u, 0x1234u);
    set_tile_4bpp_pixel(0u, 0, 0, 1u);
    set_oam(0, 128u, 50u, 0u);
    obj_render_sprite(0, g_fb);
    CHECK("Y sin signo: y=128 (el limite del signo) se dibuja en la fila 128",
          g_fb[128][50], 0x1234u);

    /* El wraparound de verdad: un sprite de 16 de alto en y=250 ocupa las
     * filas 250..255 (fuera de pantalla) y despues 0..9. La fila 8 del
     * sprite tiene que caer en la fila 2 de la pantalla. Este es el caso
     * que hacia parecer razonable la version con signo. */
    clear_all();
    mem_write16(OBJ_PALETTE_BASE + 2u, 0x1234u);
    set_tile_4bpp_pixel(2u, 0, 0, 1u); /* tile 2 = segunda fila de un 16x16 en 1D */
    mem_write16(OAM_BASE + 0u, 250u);
    mem_write16(OAM_BASE + 2u, (uint16_t)(60u | (1u << ATTR1_SIZE_SHIFT)));
    mem_write16(OAM_BASE + 4u, 0u);
    mem_write16(REG_DISPCNT, DISPCNT_OBJ_MAP_1D);
    obj_render_sprite(0, g_fb);
    CHECK("Y envuelve en 256: la fila 8 de un sprite en y=250 cae en la fila 2",
          g_fb[2][60], 0x1234u);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: renderizador de sprites -- 4bpp/8bpp, transparencia "
               "real (sin pisar lo que ya estaba dibujado), flip H+V sobre "
               "el sprite completo, recorte real contra el borde de "
               "pantalla, mapeo 1D vs 2D real, composicion de varios "
               "sprites, y la coordenada Y SIN SIGNO que envuelve en 256 "
               "(y>=128 visible, y=250 envolviendo al tope)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
