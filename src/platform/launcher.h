#ifndef RECOMP_LAUNCHER_H
#define RECOMP_LAUNCHER_H

#include <stdint.h>

#include "config.h"
#include "menu.h"

/* Pantalla de inicio: lo primero que se ve al abrir, ANTES de que el
 * juego arranque. Desde aca se configura todo y se entra a jugar.
 *
 * POR QUE ANTES Y NO SOLO EL MENU DE ESC. En escritorio el menu de ESC
 * alcanzaba porque siempre hay un teclado. En un telefono no: al abrir
 * la app no hay forma de llegar a la configuracion sin tocar algo que ya
 * este en pantalla. Y varias opciones (la escala de ventana, prender o
 * apagar el audio, que mods se aplican) SOLO tienen efecto al arrancar,
 * asi que el lugar natural para tocarlas es antes de empezar.
 *
 * NO DUPLICA LAS OPCIONES. Las filas salen del mismo modelo que el menu
 * de ESC (menu_row_count / menu_row_text / menu_handle, ver menu.h): lo
 * unico propio de esta pantalla es como se ve y la fila de JUGAR. Si se
 * agrega una opcion al menu, aparece aca sola. Mantener dos listas de
 * opciones seria la misma trampa que ya obligo a escribir
 * tools/android/verificar_fuentes.py.
 *
 * Igual que el menu, no depende de SDL: dibuja en un buffer ARGB plano y
 * se prueba en tests/platform/test_launcher.c.
 */

typedef enum {
    LAUNCHER_EN_PANTALLA = 0,
    LAUNCHER_JUGAR,        /* el usuario eligio empezar */
    LAUNCHER_SALIR         /* el usuario cerro la app */
} LauncherResultado;

#define LAUNCHER_MAX_FILAS 64

typedef struct {
    Menu menu;              /* el modelo de filas, compartido con el de ESC */
    /* Si se muestran las filas de ASIGNAR TECLAS.
     *
     * En un telefono no hay teclado: esas filas no se pueden completar
     * (hay que apretar la tecla que se quiere asignar) y ademas no
     * sirven para nada, porque ahi se juega con los controles en
     * pantalla. Dejarlas visibles es peor que inutil -- son 14 de las 23
     * filas, o sea que la configuracion que SI importa queda enterrada
     * detras de un desplazamiento largo.
     *
     * Lo decide la capa de plataforma, que es la unica que sabe si hay
     * pantalla tactil. */
    int  mostrar_teclas;
    int  fila;              /* -1 = la fila de JUGAR (va arriba de todo) */
    int  top;               /* primera fila de opciones visible */
    LauncherResultado resultado;
    int  dirty;             /* hay cambios para guardar */
    /* Rectangulos de lo que se dibujo en el ultimo render, para que un
     * toque sepa en que fila cayo. Se llenan en launcher_render(). */
    int  boton_jugar[4];
    int  filas_rect[32][4];
    int  filas_idx[32];
    int  filas_n;
} Launcher;

/* La fila de JUGAR, que no viene del modelo del menu. */
#define LAUNCHER_FILA_JUGAR (-1)

void launcher_init(Launcher *l);

/* Muestra u oculta las filas de asignar teclas (ver mostrar_teclas). Hay
 * que llamarla ANTES del primer render. */
void launcher_set_mostrar_teclas(Launcher *l, int mostrar);

/* Cuantas filas de opciones se muestran con la configuracion actual, y
 * cual es la fila del modelo en la posicion `i`. Expuesto para que el
 * test pueda verificar que ocultar las teclas saca exactamente esas
 * filas y ninguna otra. */
int launcher_filas_total(const Launcher *l);
int launcher_fila_modelo(const Launcher *l, int i);

/* Navegacion con teclado/mando. Devuelve 1 si consumio la accion. */
int launcher_handle(Launcher *l, Config *c, MenuAction a);

/* Un toque (o clic) en el lienzo. Devuelve 1 si cayo en algo.
 *
 * Un toque hace DOS cosas de una: selecciona la fila y la activa. En una
 * pantalla tactil nadie espera tener que tocar dos veces (una para
 * marcar y otra para elegir), y con filas grandes el riesgo de activar
 * algo sin querer es bajo. */
int launcher_tocar(Launcher *l, Config *c, int x, int y);

/* Dibuja la pantalla completa en el lienzo ARGB `w` x `h`. */
void launcher_render(Launcher *l, const Config *c, uint32_t *px, int w, int h);

/* Cuantas filas de opciones entran en pantalla para ese alto. Expuesto
 * para que el test verifique que el desplazamiento sigue al cursor. */
int launcher_filas_visibles(int h);

#endif /* RECOMP_LAUNCHER_H */
