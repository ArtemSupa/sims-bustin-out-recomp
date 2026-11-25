#ifndef RECOMP_BG_RENDER_H
#define RECOMP_BG_RENDER_H

#include <stdint.h>

/* Renderizador de fondos en modo TEXTO (sexto subsistema de la Fase 4,
 * continuación del timing real -- ver docs/DECISIONS.md 2026-10-19
 * para el alcance completo de este corte). Direcciones reales
 * (GBATEK "BG Control", "BG Text Screen"):
 */
#define REG_BG0CNT  UINT32_C(0x04000008)
#define REG_BG1CNT  UINT32_C(0x0400000A)
#define REG_BG2CNT  UINT32_C(0x0400000C)
#define REG_BG3CNT  UINT32_C(0x0400000E)
#define REG_BG0HOFS UINT32_C(0x04000010)
#define REG_BG0VOFS UINT32_C(0x04000012)
#define REG_BG1HOFS UINT32_C(0x04000014)
#define REG_BG1VOFS UINT32_C(0x04000016)
#define REG_BG2HOFS UINT32_C(0x04000018)
#define REG_BG2VOFS UINT32_C(0x0400001A)

/* Mitad BAJA de la Paleta RAM (0x05000000-0x050001FF): 256 colores de
 * fondo, un banco de 16 por cada una de las 16 "paletas" en 4bpp. La
 * entrada 0 es especial: no es un color de fondo real, es el color de
 * "backdrop" que se ve cuando ningún fondo ni sprite cubre un píxel
 * (GBATEK) -- usado por el compositor (src/runtime/compositor.c). */
#define BG_PALETTE_BASE UINT32_C(0x05000000)
#define REG_BG3HOFS UINT32_C(0x0400001C)
#define REG_BG3VOFS UINT32_C(0x0400001E)

/* Bits de BGxCNT. */
#define BGCNT_PRIORITY_MASK    UINT16_C(0x0003)
#define BGCNT_CHARBASE_SHIFT   2u
#define BGCNT_CHARBASE_MASK    UINT16_C(0x0003)
#define BGCNT_MOSAIC           UINT16_C(0x0040)
#define BGCNT_256COLOR         UINT16_C(0x0080) /* 1=8bpp (256 colores), 0=4bpp (16x16) */
#define BGCNT_SCREENBASE_SHIFT 8u
#define BGCNT_SCREENBASE_MASK  UINT16_C(0x001F)
#define BGCNT_SCREENSIZE_SHIFT 14u
#define BGCNT_SCREENSIZE_MASK  UINT16_C(0x0003)

#define GBA_SCREEN_WIDTH  240
#define GBA_SCREEN_HEIGHT 160

/* Valor de píxel reservado para "transparente" (índice de paleta 0,
 * tanto en 4bpp como en 8bpp). Coincide numéricamente con un color
 * real válido (blanco, BGR555 0x7FFF con el bit15 ignorado) -- es una
 * limitación conocida de este corte, sin compositado multi-capa
 * todavía no hace falta distinguirlo de un blanco real; un futuro
 * compositor de capas va a necesitar un canal de transparencia
 * separado, no este sentinel. Ver docs/DECISIONS.md.
 */
#define BG_PIXEL_TRANSPARENT UINT16_C(0xFFFF)

/* Máscara de un color BGR555 real (GBATEK: bits 0-14 son R/G/B, el bit15
 * NO se usa y el hardware lo ignora).
 *
 * Hay que aplicarla a TODA lectura de paleta, y no es cosmético: el
 * sentinel de transparencia de arriba vale 0xFFFF, que es un valor que
 * una entrada de paleta real PUEDE tener. Si pasa, el renderizador
 * confunde un blanco legítimo con "no dibujar nada" y deja ver el
 * backdrop.
 *
 * No es hipotético: es exactamente el bug de color que el usuario
 * reportó contra una GBA física en el logo de EA (2026-10-30). La
 * paleta de esa pantalla tiene UNA entrada con valor 0xFFFF (índice 46),
 * y por eso 1153 píxeles de la esfera metálica salían negros en vez de
 * blancos. Enmascarar a 15 bits es lo que hace el hardware y hace que el
 * sentinel no pueda colisionar nunca con un color real. */
#define BGR555_MASK UINT16_C(0x7FFF)

/* Renderiza UNA capa de fondo en modo texto (no afín, modos 0-2 de
 * DISPCNT según cuál sea esta capa) a un framebuffer de 240x160 en
 * formato nativo BGR555 (igual que la paleta real -- la conversión a
 * RGB para mostrar en pantalla es trabajo de la capa de
 * plataforma/SDL, todavía no implementada). `bg_index` 0-3.
 *
 * Soporta los 4 tamaños reales de mapa (32x32, 64x32, 32x64, 64x64),
 * 4bpp y 8bpp, flip horizontal/vertical, y scroll (HOFS/VOFS) con
 * wraparound real. NO mezcla con otras capas de fondo ni con sprites,
 * ni aplica prioridad entre ellas, ni mosaico, ni ventanas, ni blend
 * -- eso es compositado multi-capa, trabajo de una tarea futura.
 */
void bg_render_text_layer(int bg_index, uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]);

#endif /* RECOMP_BG_RENDER_H */
