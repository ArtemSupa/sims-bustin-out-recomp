#ifndef RECOMP_WINDOW_H
#define RECOMP_WINDOW_H

#include <stdint.h>

#include "bg_render.h" /* GBA_SCREEN_WIDTH/HEIGHT */

/* Ventanas del PPU (GBATEK, "LCD I/O Window Feature"): recortan QUE
 * capas se ven en QUE region de la pantalla.
 *
 * Por que existe (ver docs/DECISIONS.md 2026-11-25): las pantallas de
 * nombre y personalizacion del Sim no se renderizaban completas --
 * faltaba el teclado en pantalla y buena parte de la UI. Medido contra
 * hardware real con el mismo input: ahi el juego habilita WIN1
 * (`DISPCNT=0x5c40/0x5f40`) y configura `WININ=0x3f00`,
 * `WINOUT=0x003c`.
 *
 * Esto NO contradice la medicion del 2026-11-23 que daba las ventanas
 * por no usadas: aquella se hizo sobre las pantallas INICIALES (idioma,
 * titulo, logo de EA), donde de verdad no se usan. Las pantallas
 * profundas si.
 *
 * Alcance, acotado POR MEDICION sobre 3000 frames reales:
 *   - Solo se habilita WIN1. Nunca WIN0, nunca la OBJ-window.
 *   - `WIN1H` se escribe UNA vez por frame, siempre en VBlank
 *     (linea 162 en 142 de los frames, el resto tambien >= 160). No hay
 *     animacion por scanline, asi que un compositor de una sola pasada
 *     por frame la reproduce exacto -- no hace falta render por linea.
 * WIN0 se implementa igual porque es el mismo codigo y cuesta lo mismo.
 */

#define REG_WIN0H  UINT32_C(0x04000040)
#define REG_WIN1H  UINT32_C(0x04000042)
#define REG_WIN0V  UINT32_C(0x04000044)
#define REG_WIN1V  UINT32_C(0x04000046)
#define REG_WININ  UINT32_C(0x04000048)
#define REG_WINOUT UINT32_C(0x0400004A)

/* DISPCNT: bits de habilitacion de cada ventana. */
#define DISPCNT_WIN0   UINT16_C(0x2000)
#define DISPCNT_WIN1   UINT16_C(0x4000)
#define DISPCNT_OBJWIN UINT16_C(0x8000)

/* Los 6 bits de WININ/WINOUT: BG0-3, OBJ, y efectos de color. El bit de
 * capa coincide con BLEND_LAYER_* de blend.h, a proposito. */
#define WIN_MASK_ALL     UINT8_C(0x3F)
#define WIN_BIT_OBJ      4
#define WIN_BIT_EFFECTS  5

/* Arma la mascara de habilitacion por pixel. Cada byte lleva los 6 bits
 * de "esta capa se ve aca".
 *
 * Si DISPCNT no habilita ninguna ventana, llena todo con WIN_MASK_ALL
 * -- o sea el comportamiento es EXACTAMENTE el de antes de que este
 * modulo existiera, sin ninguna rama nueva en el camino comun.
 *
 * La OBJ-window (DISPCNT bit15) NO esta implementada: necesita renderizar
 * los sprites de modo 2 a una mascara aparte antes de componer, que es
 * un paso extra de render. Este juego no la usa nunca (medido), asi que
 * no hay con que verificarla contra hardware real. Si aparece, se avisa
 * UNA vez por stderr y se la ignora, en vez de recortar mal en silencio.
 */
void window_build_mask(uint8_t mask[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]);

#endif /* RECOMP_WINDOW_H */
