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

/* Filas, en el orden en que se muestran. Los 10 botones vienen primero y
 * en el mismo orden que el enum de config.h. */
#define MENU_ROW_COUNT (CFG_BUTTON_COUNT + 5)

typedef struct {
    MenuState state;
    int row;
    int dirty;  /* 1 si se cambio algo y hay que persistir al cerrar */
} Menu;

void menu_init(Menu *m);
void menu_open(Menu *m);
void menu_close(Menu *m);
int  menu_is_open(const Menu *m);

/* Procesa una accion. Devuelve 1 si el menu la consumio (siempre, mientras
 * este abierto: con el menu abierto el juego no recibe nada). */
int menu_handle(Menu *m, Config *c, MenuAction a);

/* En estado MENU_WAITING_KEY, asigna `key_name` al boton de la fila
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
