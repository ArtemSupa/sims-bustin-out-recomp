#ifndef RECOMP_MENU_H
#define RECOMP_MENU_H

#include <stdint.h>

#include "config.h"

/* Menu de configuracion que se abre ENCIMA del juego.
 *
 * La logica esta separada del dibujo y no depende de SDL, para poder
 * probarla (tests/platform/test_menu.c). La capa de SDL traduce teclas a
 * `MenuAction` y dibuja lo que `menu_row_*()` le dice.
 *
 * Como pausa el juego: no hace falta ningun mecanismo especial. El juego
 * avanza solo cuando el runtime le entrega un frame, y eso pasa dentro del
 * hook de VBlank; mientras el menu esta abierto, ese hook no vuelve. O sea
 * que el juego queda detenido exactamente donde estaba, sin tocar nada de
 * su estado.
 */

typedef enum {
    MENU_CLOSED = 0,
    MENU_OPEN,
    MENU_WAITING_KEY   /* esperando que el usuario apriete la tecla a asignar */
} MenuState;

typedef enum {
    MENU_ACT_UP, MENU_ACT_DOWN, MENU_ACT_LEFT, MENU_ACT_RIGHT,
    MENU_ACT_ACCEPT, MENU_ACT_CANCEL
} MenuAction;

/* Filas, en el orden en que se muestran: primero los 10 botones del GBA (en
 * el mismo orden que el enum de config.h), despues las 4 teclas del
 * emulador, y al final las opciones y "volver al juego". */
#define MENU_ROW_COUNT (CFG_BUTTON_COUNT + CFG_HOTKEY_COUNT + 9)

/* Indices de cada fila. Viven aca y no en el .c para que no haya DOS
 * copias del layout: el test referenciaba las filas por "CFG_BUTTON_COUNT
 * + 2" y al insertar opciones nuevas en el medio se desincronizo en
 * silencio. */
#define MENU_ROW_HOTKEY0    (CFG_BUTTON_COUNT)
#define MENU_ROW_OPTIONS    (CFG_BUTTON_COUNT + CFG_HOTKEY_COUNT)
#define MENU_ROW_SCALE      (MENU_ROW_OPTIONS + 0)
#define MENU_ROW_FULLSCREEN (MENU_ROW_OPTIONS + 1)
#define MENU_ROW_SMOOTH     (MENU_ROW_OPTIONS + 2)
#define MENU_ROW_SHOWFPS    (MENU_ROW_OPTIONS + 3)
#define MENU_ROW_TURBO      (MENU_ROW_OPTIONS + 4)
#define MENU_ROW_AUDIO      (MENU_ROW_OPTIONS + 5)
#define MENU_ROW_VOLUME     (MENU_ROW_OPTIONS + 6)
#define MENU_ROW_LATENCY    (MENU_ROW_OPTIONS + 7)
#define MENU_ROW_CLOSE      (MENU_ROW_OPTIONS + 8)

/* Cuantas filas entran en el panel a la vez. Con 23 filas y 160 pixeles de
 * alto no entran todas, asi que el menu se desplaza siguiendo al cursor. */
#define MENU_VISIBLE_ROWS 15

typedef struct {
    MenuState state;
    int row;
    int top;    /* primera fila visible; el menu se desplaza con el cursor */
    int dirty;  /* 1 si se cambio algo y hay que persistir al cerrar */
} Menu;

void menu_init(Menu *m);
void menu_open(Menu *m);
void menu_close(Menu *m);
int  menu_is_open(const Menu *m);

/* Procesa una accion. Devuelve 1 si el menu la consumio (siempre, mientras
 * este abierto: con el menu abierto el juego no recibe nada). */
int menu_handle(Menu *m, Config *c, MenuAction a);

/* 1 si la fila `row` es una tecla (boton del GBA o accion del emulador), o
 * sea si ENTER en esa fila pide una tecla. */
int menu_row_is_key(int row);

/* En estado MENU_WAITING_KEY, asigna `key_name` a la tecla de la fila
 * seleccionada. `key_name` NULL o vacio cancela la captura sin cambiar
 * nada. Devuelve 1 si asigno. */
int menu_assign_key(Menu *m, Config *c, const char *key_name);

/* Texto de la fila `row`: `out_label` es lo de la izquierda y `out_value`
 * lo de la derecha (puede quedar vacio). Devuelve 0 si `row` esta fuera de
 * rango. */
int menu_row_text(const Menu *m, const Config *c, int row,
                  char *out_label, int label_size,
                  char *out_value, int value_size);

/* Linea de ayuda de abajo, que cambia segun el estado. */
const char *menu_hint(const Menu *m);

/* Ancho util del panel en pixeles, para el ancho de pantalla `w`. Esta
 * expuesto para que un test pueda verificar que ningun texto se sale:
 * un texto mas largo que esto se dibuja igual y se CORTA contra el borde
 * de la pantalla, y eso solo se ve mirando. */
int menu_panel_inner_width(int w);

/* Dibuja el menu ENCIMA de `px` (ARGB de 32 bits, `w` x `h`, una fila
 * detras de la otra). Lo que ya estaba se oscurece, no se tapa: deja ver
 * que la partida sigue ahi, detenida.
 *
 * No depende de SDL: escribe pixeles en un buffer plano. Eso es a
 * proposito -- asi se puede renderizar en un test y MIRAR el resultado,
 * en vez de descubrir un menu ilegible apretando ESC en el juego. */
void menu_render(const Menu *m, const Config *c, uint32_t *px, int w, int h);

/* 1 si cambiar esa fila necesita reiniciar el juego para verse. Hoy solo
 * la escala de ventana y el prendido/apagado del audio: el resto se aplica
 * al instante. */
int menu_row_needs_restart(int row);

#endif /* RECOMP_MENU_H */
