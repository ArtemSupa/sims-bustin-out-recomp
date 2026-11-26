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
 * (BizHawk, cartucho limpio, `tools/trace/ppu_feature_probe.lua`): este
 * juego escribe `BLDCNT=0x00bf` de forma CONSTANTE desde el frame 0
 * (efecto 2 = Brightness Increase, con las 6 capas + backdrop como
 * primer target) y rampa `BLDY` de 16 a 0 entre los frames 30 y 46 --
 * un fundido de entrada desde blanco. Sin esto, nuestro frame 40 difería
 * del real en el 98,6% de los píxeles.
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

/* Aplica el efecto configurado en BLDCNT/BLDY (leídos del bus real) a un
 * framebuffer ya compuesto, usando `layer` para saber qué capa produjo
 * cada píxel y así respetar la máscara de primer target de BLDCNT.
 *
 * NO implementa alpha blending (BLDCNT efecto 1). Hacerlo requiere
 * conservar el color de la capa que quedó DEBAJO de cada píxel, que el
 * compositor hoy descarta al componer -- es un cambio de estructura, no
 * una fórmula más. Este juego nunca lo usa (BLDCNT vale siempre 0x00bf,
 * efecto 2), así que no hay forma de verificarlo contra hardware real
 * todavía. Si aparece, se avisa UNA vez por stderr en vez de renderizar
 * algo incorrecto en silencio, y el frame queda sin efecto.
 */
/* `win_mask` (si no es NULL) es la mascara de ventanas: el efecto solo
 * se aplica donde esta encendido el bit de EFECTOS (bit 5, ver
 * src/runtime/window.h). Es parte del mismo mecanismo: WININ/WINOUT
 * tienen un bit dedicado a habilitar o no los efectos de color por
 * region. */
void blend_apply_frame(uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint8_t layer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH],
                       const uint8_t win_mask[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]);

#endif /* RECOMP_BLEND_H */
