#ifndef RECOMP_OBJ_RENDER_H
#define RECOMP_OBJ_RENDER_H

#include <stdint.h>

#include "bg_render.h" /* GBA_SCREEN_WIDTH/HEIGHT */

/* Renderizador de sprites (OBJ), continuación del sexto subsistema de
 * la Fase 4 ("PPU"). Direcciones reales (GBATEK "OBJ Attributes",
 * confirmado contra gbadev.net/gbadoc/sprites.html y
 * gbadev.net/tonc/objbg.html -- ver docs/DECISIONS.md 2026-10-19 para
 * el detalle de por qué se verificó esto contra la documentación real
 * en vez de confiar en memoria sin chequear, dado un quirk real no
 * obvio).
 */
#define OAM_BASE          UINT32_C(0x07000000)
#define OAM_ENTRY_STRIDE  8u
#define OBJ_VRAM_BASE     UINT32_C(0x06010000)
#define OBJ_PALETTE_BASE  UINT32_C(0x05000200) /* mitad ALTA de la paleta -- la de BG es la mitad baja, 0x05000000 */

/* Attribute 0 (GBATEK). */
#define ATTR0_ROTSCALE           UINT16_C(0x0100) /* bit8: 1=afín */
#define ATTR0_DISABLE_OR_DBLSIZE UINT16_C(0x0200) /* bit9: si NO es afín=deshabilitado; si es afín=double-size */
#define ATTR0_256COLOR           UINT16_C(0x2000) /* bit13: 1=8bpp, 0=4bpp */
#define ATTR0_SHAPE_SHIFT        14u
#define ATTR0_SHAPE_MASK         UINT16_C(0x0003)

/* Attribute 1. */
/* GBATEK "OBJ Attribute 1": el flip horizontal es el bit 12 y el
 * vertical el bit 13 (ambos solo si NO es afín).
 *
 * Estuvieron mal (bit9 y bit10) desde que se escribió este archivo, y el
 * efecto fue que NINGÚN sprite del juego se volteó NUNCA: todo personaje
 * caminando hacia la izquierda se veía partido, porque sus piezas se
 * dibujaban con el contenido sin espejar. Lo reportó el usuario jugando
 * ("cuando el personaje camina a la izquierda se ve medio crasheado") y
 * se confirmó renderizando el estado de video del hardware real con
 * nuestro compositor (ver tools/trace/render_real_state.c): la
 * predicción SIN flip calzaba con nuestra salida al 100%.
 *
 * Por qué sobrevivió tanto: los bits 9-13 son el índice de parámetros
 * afines (ATTR1_ROTPARAM_* acá abajo), y de ahí salió la confusión. Y el
 * test de flip no lo detectaba porque usaba ESTAS MISMAS constantes y
 * probaba H y V juntos -- con los dos bits equivocados puestos, el
 * código igual los veía activos. Ahora el test usa los valores de bit
 * literales y prueba cada flip por separado. */
#define ATTR1_HFLIP           UINT16_C(0x1000) /* bit12 (solo si NO es afín) */
#define ATTR1_VFLIP           UINT16_C(0x2000) /* bit13 (solo si NO es afín) */
#define ATTR1_ROTPARAM_SHIFT  9u               /* bits9-13 (solo si ES afín): índice del bloque de 4 params PA-PD */
#define ATTR1_ROTPARAM_MASK   UINT16_C(0x001F)
#define ATTR1_SIZE_SHIFT      14u
#define ATTR1_SIZE_MASK       UINT16_C(0x0003)

/* Attribute 2. */
#define ATTR2_TILE_MASK       UINT16_C(0x03FF)
#define ATTR2_PRIORITY_SHIFT  10u
#define ATTR2_PRIORITY_MASK   UINT16_C(0x0003)
#define ATTR2_PALBANK_SHIFT   12u
#define ATTR2_PALBANK_MASK    UINT16_C(0x000F)

/* DISPCNT bit6: mapeo de tiles de OBJ, 0=2D (grilla fija de 32
 * "granos" de 32 bytes por fila), 1=1D (secuencial según el ancho real
 * del sprite). Mismo registro que bg_render.h todavía no usa (nadie
 * encontró dónde el juego lo configura, ver docs/DECISIONS.md) -- este
 * renderizador SÍ lo lee, porque afecta directamente el direccionamiento. */
#define DISPCNT_OBJ_MAP_1D UINT16_C(0x0040)

/* Renderiza UN sprite (índice OAM 0-127) sobre un framebuffer de
 * 240x160 ya existente (BGR555 nativo) -- los píxeles transparentes
 * (índice de paleta 0) NO se tocan, para poder componer varios
 * sprites/fondos en el mismo framebuffer llamando esta función varias
 * veces. No dibuja nada si el sprite está deshabilitado, en modo
 * afín con double-size, o con una combinación de forma/tamaño prohibida.
 */
void obj_render_sprite(int obj_index, uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]);

/* Igual que obj_render_sprite(), pero además anota en `layer_out` (si no
 * es NULL) qué píxeles escribió realmente este sprite, con el valor
 * BLEND_LAYER_OBJ. El compositor lo necesita para los efectos de color:
 * BLDCNT selecciona POR CAPA a qué píxeles se les aplica el efecto, así
 * que hay que saber qué capa quedó arriba en cada píxel (ver
 * src/runtime/blend.h). Se pasa el valor por parámetro en vez de incluir
 * blend.h acá para no acoplar el renderizador de sprites al módulo de
 * efectos de color. */
/* `win_mask` (si no es NULL) recorta por ventana: un pixel solo se
 * dibuja si tiene encendido el bit `win_bit` (ver src/runtime/window.h).
 * Se pasa el bit por parametro, igual que `layer_value`, para no acoplar
 * este renderizador al modulo de ventanas. */
/* `under_color`/`under_layer` (si no son NULL) reciben lo que HABIA en
 * cada pixel justo antes de que este sprite lo pisara. Es lo que necesita
 * el alpha blending: mezcla el pixel visible con el que quedo debajo (ver
 * src/runtime/blend.h). Como el compositor dibuja de atras hacia
 * adelante, guardar el valor anterior en cada escritura deja, al
 * terminar, exactamente el segundo de arriba.
 *
 * Van como dos punteros sueltos y no en un struct para no meter un tipo
 * compartido entre el renderizador de sprites y el modulo de efectos de
 * color, que es justo el acoplamiento que `layer_value` y `win_bit` ya
 * evitan pasandose por parametro. */
void obj_render_sprite_ex(int obj_index,
                          uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                          uint8_t layer_out[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                          uint8_t layer_value,
                          const uint8_t win_mask[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                          uint8_t win_bit,
                          uint16_t under_color[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                          uint8_t under_layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]);

#endif /* RECOMP_OBJ_RENDER_H */
