#ifndef RECOMP_INPUT_H
#define RECOMP_INPUT_H

#include <stdint.h>

/* Input real del GBA (séptimo subsistema de la Fase 4, "input").
 * Direcciones y bits reales (GBATEK "Keypad Input"):
 *   KEYINPUT 0x04000130 (10 bits, ACTIVA EN BAJO: 0=tecla presionada,
 *            1=no presionada; bits10-15 sin uso, siempre en 1 en
 *            hardware real)
 *   KEYCNT   0x04000132 (bits0-9 = qué teclas seleccionar para el IRQ
 *            de Keypad; bit14 = habilitar IRQ; bit15 = condición,
 *            0=OR ("alguna de las seleccionadas"), 1=AND ("todas las
 *            seleccionadas"))
 *
 * Esta pieza NO lee ningún dispositivo real (teclado/joystick) --
 * eso es trabajo de la capa de plataforma (SDL, todavía sin empezar,
 * Fase 6). `input_set_keys()` es el punto de entrada que esa capa va
 * a llamar una vez por frame cuando exista; por ahora los tests la
 * llaman directo con valores sintéticos.
 */
#define REG_KEYINPUT UINT32_C(0x04000130)
#define REG_KEYCNT   UINT32_C(0x04000132)

#define KEY_A      UINT16_C(0x0001)
#define KEY_B      UINT16_C(0x0002)
#define KEY_SELECT UINT16_C(0x0004)
#define KEY_START  UINT16_C(0x0008)
#define KEY_RIGHT  UINT16_C(0x0010)
#define KEY_LEFT   UINT16_C(0x0020)
#define KEY_UP     UINT16_C(0x0040)
#define KEY_DOWN   UINT16_C(0x0080)
/* OJO con estos dos: GBATEK ("Keypad Input") pone **R en el bit 8 y L en
 * el bit 9**, no al reves. Es contraintuitivo -- en la consola el boton L
 * esta a la izquierda y uno espera que vaya primero -- y estuvieron
 * invertidos en este proyecto desde la Fase 4 hasta el 2026-12-09.
 *
 * El sintoma era mudo: apretar L le llegaba al juego como R y al reves.
 * En este juego L y R rotan la camara, asi que se sentia como que la
 * camara gira para el lado contrario, algo que se le echa la culpa al
 * juego y no al emulador. No lo encontro nadie jugando: lo encontro el
 * test de los controles tactiles (tests/platform/test_touch.c), que ata
 * sus propios bits a estos. tests/runtime/test_input.c no ejercitaba L
 * ni R, que es por lo que paso un mes y medio sin que se notara. */
#define KEY_R      UINT16_C(0x0100)
#define KEY_L      UINT16_C(0x0200)
#define KEY_ALL_MASK UINT16_C(0x03FF)

#define KEYCNT_IRQ_ENABLE    UINT16_C(0x4000)
#define KEYCNT_IRQ_COND_AND  UINT16_C(0x8000)

/* Actualiza KEYINPUT a partir de una máscara "normal" (bit en 1 =
 * tecla PRESIONADA, bits KEY_* de arriba) -- hace la inversión real a
 * activa-en-bajo adentro, y deja los bits10-15 en 1 (sin uso, fieles a
 * hardware real). */
void input_set_keys(uint16_t pressed_mask);

/* Chequea KEYCNT contra el estado actual de KEYINPUT y levanta el IRQ
 * de Keypad (irq_raise(IRQ_KEYPAD)) si la condición real (OR/AND sobre
 * las teclas seleccionadas) se cumple. Hay que llamarla después de
 * cada input_set_keys() real -- nada la dispara todavía de forma
 * automática (no existe el loop real de Fase 5).
 */
void input_check_irq(void);

#endif /* RECOMP_INPUT_H */
