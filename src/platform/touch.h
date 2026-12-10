#ifndef RECOMP_TOUCH_H
#define RECOMP_TOUCH_H

#include <stdint.h>

/* Controles tactiles en pantalla: cruceta, A/B, L/R, Start/Select, y los
 * atajos del emulador.
 *
 * SEPARADO DE SDL A PROPOSITO, igual que el menu. Donde cae cada boton y
 * que boton toca un dedo son calculos puros, y poder probarlos sin abrir
 * una ventana es la diferencia entre encontrar un boton mal puesto en un
 * test o descubrirlo con el telefono en la mano. La capa de SDL solo
 * pasa los dedos que hay y pinta el lienzo que esto le llena.
 *
 * ---------------------------------------------------------------------
 * DONDE VAN LOS CONTROLES
 * ---------------------------------------------------------------------
 * El GBA es 3:2 y un telefono moderno es casi 2:1, asi que al poner el
 * juego lo mas grande posible quedan dos franjas negras a los costados.
 * En el telefono de prueba (2340x1080) son ~340 pixeles de cada lado: ahi
 * van los controles, SIN TAPAR el juego.
 *
 * Eso es lo contrario de lo que hace la mayoria de los emuladores en
 * telefono, que dibujan los botones encima de la imagen. Aca no hace
 * falta: el espacio sobra y tapar el juego en un titulo donde hay que
 * leer barras de necesidades y menus chicos seria peor.
 *
 * Si la pantalla es tan cuadrada que no quedan franjas utiles (una
 * tablet 4:3, o vertical), los controles PASAN a estar encima del juego,
 * semitransparentes y abajo. Es el unico caso donde se tapa algo, y
 * mejor eso que botones que no entran.
 */

/* Los mismos bits que usa el runtime (src/runtime/input.h, KEY_*). Se
 * repiten aca con otro nombre para no acoplar la interfaz tactil al
 * runtime: este modulo devuelve una mascara y quien la usa decide. El
 * test verifica que los dos conjuntos coincidan. */
#define TOUCH_A       0x0001u
#define TOUCH_B       0x0002u
#define TOUCH_SELECT  0x0004u
#define TOUCH_START   0x0008u
#define TOUCH_RIGHT   0x0010u
#define TOUCH_LEFT    0x0020u
#define TOUCH_UP      0x0040u
#define TOUCH_DOWN    0x0080u
#define TOUCH_R       0x0100u
#define TOUCH_L       0x0200u

/* Acciones del emulador, fuera de la mascara de botones del GBA. */
typedef enum {
    TOUCH_ACCION_NINGUNA = 0,
    TOUCH_ACCION_MENU,      /* abre el menu de configuracion */
    TOUCH_ACCION_TURBO      /* mantiene turbo mientras se tiene apretado */
} TouchAccion;

#define TOUCH_MAX_ZONAS 20

typedef struct {
    int x, y, w, h;      /* rectangulo de la zona SENSIBLE (acierto) */
    /* Rectangulo que se DIBUJA, que no es el mismo: las teclas de la
     * cruceta son sensibles mas alla de lo que se ve, para que las
     * diagonales funcionen. Tenerlos separados en vez de deducir uno del
     * otro evita el bug que tuvo el primer intento: se inferia la
     * orientacion del brazo comparando ancho contra alto, y como el
     * solape se agrega en el eje perpendicular, un brazo horizontal
     * terminaba mas alto que ancho y se dibujaba girado. */
    int dx, dy, dw, dh;
    int cx, cy, r;       /* centro y radio, para las redondas */
    uint16_t keys;       /* botones del GBA que activa (0 si es una accion) */
    TouchAccion accion;
    const char *etiqueta;
    uint8_t redonda;     /* 1 = se dibuja y se acierta como circulo */
    uint8_t es_dpad;     /* 1 = parte de la cruceta (se dibuja distinto) */
} TouchZona;

typedef struct {
    TouchZona zonas[TOUCH_MAX_ZONAS];
    int n;
    int sobre_el_juego;  /* 1 si no habia franjas y se dibuja encima */
    int lado_izq_w;      /* ancho de la franja izquierda usada */
    int lado_der_x;      /* donde empieza la franja derecha */
} TouchLayout;

/* Calcula la disposicion para un lienzo de `w` x `h` con el juego
 * ocupando `juego_x,juego_y,juego_w,juego_h` dentro de el. */
void touch_layout(int w, int h, int juego_x, int juego_y,
                  int juego_w, int juego_h, TouchLayout *out);

/* Que botones del GBA activan los dedos que hay. `puntos` son pares
 * (x,y) en coordenadas del lienzo; `n` cuantos. */
uint16_t touch_keys(const TouchLayout *l, const int *puntos, int n);

/* Primera accion de emulador tocada, o TOUCH_ACCION_NINGUNA. Se devuelve
 * aparte de la mascara porque una accion no es un boton del juego: el
 * menu se abre con un flanco (se toca una vez) y el turbo se mantiene. */
TouchAccion touch_accion(const TouchLayout *l, const int *puntos, int n);

/* Dibuja los controles en el lienzo ARGB. `apretados` es la mascara que
 * devolvio touch_keys(), para resaltar lo que se esta tocando -- sin esa
 * respuesta visual, en una pantalla sin relieve no se sabe si el dedo
 * esta donde uno cree. */
void touch_render(uint32_t *px, int w, int h, const TouchLayout *l,
                  uint16_t apretados, TouchAccion accion_activa);

#endif /* RECOMP_TOUCH_H */
