#ifndef RECOMP_BLEND_H
#define RECOMP_BLEND_H

#include <stdint.h>

#include "bg_render.h" /* GBA_SCREEN_WIDTH/HEIGHT */

/* Efectos especiales de color del PPU (GBATEK, "Color Special Effects"):
 * aclarado y oscurecido de pantalla vía BLDCNT/BLDY.
 *
 * Por qué existe este módulo (ver docs/DECISIONS.md 2026-11-23): el
 * compositor no implementaba NINGÚN efecto de color -- no existía ni un
 * #define para estos registros en todo src/. Medido contra hardware real
 * (BizHawk, cartucho limpio, `tools/trace/ppu_feature_probe.lua`): en el
 * arranque este juego escribe `BLDCNT=0x00bf` de forma constante desde el
 * frame 0 (efecto 2 = Brightness Increase, con las 6 capas + backdrop
 * como primer target) y rampa `BLDY` de 16 a 0 entre los frames 30 y 46
 * -- un fundido de entrada desde blanco. Sin esto, nuestro frame 40
 * difería del real en el 98,6% de los píxeles.
 *
 * CORRECCIÓN 2026-12-09: la versión anterior de este comentario decía que
 * el juego "nunca" usa alpha blending y que BLDCNT "vale siempre 0x00bf".
 * Era cierto de lo único que se había medido -- el arranque y los menús --
 * y falso del juego. Medido ahora DENTRO de la partida (3200 frames sobre
 * la partida real del usuario, día 9):
 *
 *     BLDCNT=0x1042  efecto 1 = ALPHA, target1=BG1, target2=OBJ   44%
 *     BLDCNT=0x00ff  efecto 3 = Brightness Decrease, todas        31%
 *     BLDCNT=0x00c2  efecto 3, solo BG1                            8%
 *     BLDCNT=0x00bf  efecto 2 = Brightness Increase, todas         6%
 *
 * con `BLDALPHA=0x0808`, o sea EVA=8 y EVB=8: BG1 mezclado al 50% con los
 * sprites que quedan debajo, casi la mitad del tiempo de juego. La
 * lección: "este juego nunca usa X" solo se puede afirmar de lo que se
 * midió, y hasta ese día el harness automatizado no pasaba de los menús.
 *
 * Verificado: aplicando la fórmula de abajo con EVY=6 a nuestro
 * framebuffer del frame 40, 86,07% de los píxeles pasan a coincidir
 * EXACTO con hardware real, contra 1,41% para cualquier otro EVY -- un
 * pico único y sin ambigüedad. El 13,9% restante son pares de color
 * intercambiados simétricamente (mismo contenido en distinta posición),
 * o sea el desfase de animación ya documentado, no un error de esta
 * fórmula.
 */

#define REG_BLDCNT   UINT32_C(0x04000050)
#define REG_BLDALPHA UINT32_C(0x04000052)
#define REG_BLDY     UINT32_C(0x04000054)

/* BLDCNT bits 6-7: qué efecto se aplica. */
#define BLDCNT_EFFECT_SHIFT 6u
#define BLDCNT_EFFECT_MASK  UINT16_C(0x0003)
#define BLEND_EFFECT_NONE       0u
#define BLEND_EFFECT_ALPHA      1u
#define BLEND_EFFECT_BRIGHTEN   2u
#define BLEND_EFFECT_DARKEN     3u

/* BLDCNT bits 0-5: capas que son "primer target" (las que reciben el
 * efecto). El orden de los bits es el de GBATEK. */
#define BLDCNT_TARGET1_MASK UINT16_C(0x003F)

/* Identificador de capa por píxel, con los MISMOS valores que los bits
 * 0-5 de BLDCNT, para poder testear la máscara con un shift directo. */
#define BLEND_LAYER_BG0 0u
#define BLEND_LAYER_BG1 1u
#define BLEND_LAYER_BG2 2u
#define BLEND_LAYER_BG3 3u
#define BLEND_LAYER_OBJ 4u
#define BLEND_LAYER_BD  5u /* backdrop: paleta de fondo, entrada 0 */

/* Las tres funciones de abajo operan sobre un color BGR555 nativo
 * (bits 0-4 rojo, 5-9 verde, 10-14 azul) y son puras: no leen el bus.
 * `evy` se satura a 16 como hace el hardware (GBATEK: "values greater
 * than 16 are treated as 16"). */

/* Brightness Increase (GBATEK): I = I + (31-I)*EVY/16, por canal. */
uint16_t blend_brightness_increase(uint16_t color, uint32_t evy);

/* Brightness Decrease (GBATEK): I = I - I*EVY/16, por canal. */
uint16_t blend_brightness_decrease(uint16_t color, uint32_t evy);

/* Alpha blending (GBATEK): I = MIN(31, I_arriba*EVA/16 + I_abajo*EVB/16),
 * por canal. `eva` y `evb` salen de BLDALPHA (bits 0-4 y 8-12) y se
 * saturan a 16 igual que EVY.
 *
 * El MIN(31) no es un detalle: con EVA+EVB > 16 la suma se pasa del
 * rango de 5 bits, y sin saturar desborda al canal de al lado -- el
 * verde se mete en el azul y el resultado no se parece en nada. */
uint16_t blend_alpha(uint16_t top, uint16_t bottom, uint32_t eva, uint32_t evb);

/* BLDCNT bits 8-13: capas que son "segundo target" (las que se mezclan
 * DESDE abajo en el alpha blending). */
#define BLDCNT_TARGET2_SHIFT 8u
#define BLDCNT_TARGET2_MASK  UINT16_C(0x003F)

/* BLDALPHA: EVA en los bits 0-4, EVB en los 8-12. */
#define BLDALPHA_EVA_MASK  UINT16_C(0x001F)
#define BLDALPHA_EVB_SHIFT 8u
#define BLDALPHA_EVB_MASK  UINT16_C(0x001F)

/* Aplica el efecto configurado en BLDCNT/BLDY (leídos del bus real) a un
 * framebuffer ya compuesto, usando `layer` para saber qué capa produjo
 * cada píxel y así respetar la máscara de primer target de BLDCNT.
 *
 * `win_mask` (si no es NULL) es la mascara de ventanas: el efecto solo
 * se aplica donde esta encendido el bit de EFECTOS (bit 5, ver
 * src/runtime/window.h). Es parte del mismo mecanismo: WININ/WINOUT
 * tienen un bit dedicado a habilitar o no los efectos de color por
 * region.
 *
 * `under_color`/`under_layer` son el color y la capa del píxel que quedó
 * JUSTO DEBAJO del visible, y los necesita el alpha blending: mezcla el
 * de arriba con el de abajo. El compositor los lleva escribiéndolos en
 * cada composición (lo que había antes de pisar un píxel es, cuando se
 * termina de componer de atrás hacia adelante, exactamente el segundo de
 * arriba). Pueden ser NULL: ahí el alpha se saltea con un aviso en vez de
 * mezclar contra basura.
 */
void blend_apply_frame(uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint8_t layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint8_t win_mask[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint16_t under_color[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint8_t under_layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]);

#endif /* RECOMP_BLEND_H */
