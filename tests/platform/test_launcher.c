/* Test de la pantalla de inicio (src/platform/launcher.c).
 *
 * Lo que importa verificar, en orden de cuanto duele si se rompe:
 *
 *  1. Que JUGAR funcione, con tecla y con el dedo. Es la unica forma de
 *     entrar al juego: si falla, la app es un menu del que no se sale.
 *  2. Que las opciones sean LAS MISMAS que las del menu de ESC. Se
 *     comparten a proposito (ver launcher.h); si el launcher empezara a
 *     tener su propia lista, agregar una opcion en un lado y no en el
 *     otro seria invisible.
 *  3. Que un toque caiga en la fila que se ve ahi. Los rectangulos que
 *     usa para acertar los llena el propio dibujo, asi que si el dibujo
 *     y el acierto se desincronizan, tocar una fila cambia otra -- y eso
 *     desde afuera parece "el menu esta loco".
 *  4. Que el desplazamiento siga al cursor: hay mas de 30 filas y solo
 *     entran unas pocas.
 *  5. Que no se pueda quedar atrapado esperando una tecla en un
 *     telefono, donde no hay teclado con que completarla.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "launcher.h"
#include "ui_draw.h"

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        long a_ = (long)(actual);                                            \
        long e_ = (long)(expected);                                          \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=%ld, esperado=%ld)\n", desc, a_, e_); \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

#define W 1170
#define H 540
static uint32_t g_lienzo[H][W];

static void render(Launcher *l, const Config *c) {
    memset(g_lienzo, 0, sizeof(g_lienzo));
    launcher_render(l, c, (uint32_t *)g_lienzo, W, H);
}

/* ------------------------------------------------------------------ */
/* 1. JUGAR                                                            */
/* ------------------------------------------------------------------ */
static void test_jugar(void) {
    Config c;
    config_defaults(&c);
    Launcher l;
    launcher_init(&l);

    CHECK("arranca en la fila de JUGAR", l.fila, LAUNCHER_FILA_JUGAR);
    CHECK("y sin resultado todavia", l.resultado, LAUNCHER_EN_PANTALLA);

    launcher_handle(&l, &c, MENU_ACT_ACCEPT);
    CHECK("aceptar en JUGAR entra al juego", l.resultado, LAUNCHER_JUGAR);

    /* Con el dedo. */
    launcher_init(&l);
    render(&l, &c);
    int bx = l.boton_jugar[0] + l.boton_jugar[2] / 2;
    int by = l.boton_jugar[1] + l.boton_jugar[3] / 2;
    check_true("el boton de JUGAR tiene tamanio",
               l.boton_jugar[2] > 50 && l.boton_jugar[3] > 20);
    CHECK("tocar JUGAR acierta", launcher_tocar(&l, &c, bx, by), 1);
    CHECK("y entra al juego", l.resultado, LAUNCHER_JUGAR);

    /* Cancelar sale de la app: es la unica salida sensata aca, porque no
     * hay ninguna partida atras a la que volver. */
    launcher_init(&l);
    launcher_handle(&l, &c, MENU_ACT_CANCEL);
    CHECK("cancelar sale de la app", l.resultado, LAUNCHER_SALIR);
}

/* ------------------------------------------------------------------ */
/* 2. Las mismas opciones que el menu de ESC                           */
/* ------------------------------------------------------------------ */
static void test_mismas_opciones(void) {
    Config c;
    config_defaults(&c);
    Launcher l;
    launcher_init(&l);

    /* El launcher muestra todas las filas del menu MENOS la ultima
     * ("volver al juego"), que aca no aplica. */
    int esperadas = menu_row_count() - 1;
    check_true("hay opciones que mostrar", esperadas > 10);

    /* Se baja hasta el final y se comprueba que la ultima fila
     * alcanzable es la anterior a "volver al juego". */
    for (int i = 0; i < esperadas + 10; i++) {
        launcher_handle(&l, &c, MENU_ACT_DOWN);
    }
    CHECK("la ultima fila es la previa a 'volver al juego'",
          l.fila, esperadas - 1);
    check_true("y esa fila NO es la de volver al juego",
               !menu_row_is_close(l.fila));

    /* Y los textos salen del mismo modelo. */
    char etiqueta[64], valor[64];
    Menu m;
    menu_init(&m);
    for (int row = 0; row < esperadas; row++) {
        char e2[64], v2[64];
        int a = menu_row_text(&l.menu, &c, row, etiqueta, sizeof(etiqueta),
                              valor, sizeof(valor));
        int b = menu_row_text(&m, &c, row, e2, sizeof(e2), v2, sizeof(v2));
        if (a != b || strcmp(etiqueta, e2) != 0) {
            printf("FAIL: la fila %d difiere entre launcher y menu\n", row);
            g_failures++;
            break;
        }
    }
}

/* ------------------------------------------------------------------ */
/* 3. Un toque cae en la fila que se ve                                */
/* ------------------------------------------------------------------ */
static void test_toque_cae_donde_se_ve(void) {
    Config c;
    config_defaults(&c);
    Launcher l;
    launcher_init(&l);
    render(&l, &c);

    check_true("el render registro filas", l.filas_n > 3);

    /* Para cada fila dibujada, tocar su centro tiene que seleccionar
     * ESA fila. Es la unica forma de atar el dibujo al acierto. */
    for (int i = 0; i < l.filas_n; i++) {
        int esperada = l.filas_idx[i];
        int x = l.filas_rect[i][0] + 20;
        int y = l.filas_rect[i][1] + l.filas_rect[i][3] / 2;
        Launcher l2;
        launcher_init(&l2);
        render(&l2, &c);
        launcher_tocar(&l2, &c, x, y);
        if (l2.fila != esperada) {
            printf("FAIL: tocar la fila dibujada %d selecciono la %d\n",
                   esperada, l2.fila);
            g_failures++;
            break;
        }
    }

    /* Las filas no se pueden solapar entre si: si lo hicieran, un toque
     * en la frontera cambiaria una opcion distinta a la que se ve. */
    for (int i = 0; i + 1 < l.filas_n; i++) {
        int fin = l.filas_rect[i][1] + l.filas_rect[i][3];
        if (fin > l.filas_rect[i + 1][1]) {
            printf("FAIL: la fila %d se solapa con la %d\n", i, i + 1);
            g_failures++;
            break;
        }
    }

    /* Y ninguna se sale del lienzo. */
    for (int i = 0; i < l.filas_n; i++) {
        const int *r = l.filas_rect[i];
        if (r[0] < 0 || r[1] < 0 || r[0] + r[2] > W || r[1] + r[3] > H) {
            printf("FAIL: la fila %d se sale del lienzo: %d,%d %dx%d\n",
                   i, r[0], r[1], r[2], r[3]);
            g_failures++;
            break;
        }
    }

    /* Un toque en el vacio no cambia nada. */
    Launcher l3;
    launcher_init(&l3);
    render(&l3, &c);
    int antes = l3.fila;
    CHECK("tocar el fondo no acierta nada", launcher_tocar(&l3, &c, 2, H - 2), 0);
    CHECK("y no mueve el cursor", l3.fila, antes);
}

/* ------------------------------------------------------------------ */
/* 4. Desplazamiento                                                   */
/* ------------------------------------------------------------------ */
static void test_desplazamiento(void) {
    Config c;
    config_defaults(&c);
    Launcher l;
    launcher_init(&l);
    int visibles = launcher_filas_visibles(H);
    check_true("entran varias filas pero no todas",
               visibles >= 3 && visibles < menu_row_count());

    for (int i = 0; i <= visibles + 2; i++) {
        launcher_handle(&l, &c, MENU_ACT_DOWN);
    }
    render(&l, &c);
    check_true("el cursor sigue visible tras bajar",
               l.fila >= l.top && l.fila < l.top + visibles);

    /* Y la fila seleccionada esta entre las dibujadas. */
    int encontrada = 0;
    for (int i = 0; i < l.filas_n; i++) {
        if (l.filas_idx[i] == l.fila) { encontrada = 1; break; }
    }
    check_true("la fila seleccionada se dibujo", encontrada);

    /* Subir hasta arriba vuelve a JUGAR. */
    for (int i = 0; i < 200; i++) {
        launcher_handle(&l, &c, MENU_ACT_UP);
    }
    CHECK("subiendo del todo se llega a JUGAR", l.fila, LAUNCHER_FILA_JUGAR);
    render(&l, &c);
    CHECK("y el panel vuelve arriba", l.top, 0);
}

/* ------------------------------------------------------------------ */
/* 5. No quedar atrapado esperando una tecla                           */
/* ------------------------------------------------------------------ */
static void test_no_queda_atrapado(void) {
    Config c;
    config_defaults(&c);
    Launcher l;
    launcher_init(&l);

    /* Fila 0 es el primer boton del GBA: aceptar ahi pide una tecla. */
    launcher_handle(&l, &c, MENU_ACT_DOWN);
    CHECK("la fila 0 es una tecla", menu_row_is_key(l.fila), 1);
    launcher_handle(&l, &c, MENU_ACT_ACCEPT);
    CHECK("queda esperando una tecla", l.menu.state, MENU_WAITING_KEY);

    /* En un telefono no hay teclado: un toque tiene que cancelar. */
    render(&l, &c);
    launcher_tocar(&l, &c, W / 2, H / 2);
    CHECK("un toque cancela la espera", l.menu.state, MENU_OPEN);
    CHECK("y no se entro al juego por accidente", l.resultado,
          LAUNCHER_EN_PANTALLA);
}

/* El cambio de una opcion marca que hay que guardar. */
static void test_marca_cambios(void) {
    Config c;
    config_defaults(&c);
    Launcher l;
    launcher_init(&l);
    CHECK("arranca sin cambios", l.dirty, 0);

    l.fila = MENU_ROW_SHOWFPS;
    int antes = c.show_fps;
    launcher_handle(&l, &c, MENU_ACT_ACCEPT);
    check_true("cambio la opcion", c.show_fps != antes);
    CHECK("y quedo marcado para guardar", l.dirty, 1);
}

/* El render tiene que funcionar en una ventana chica de escritorio
 * tambien, no solo en un telefono. */
static void test_tamanio_chico(void) {
    Config c;
    config_defaults(&c);
    Launcher l;
    launcher_init(&l);
    static uint32_t chico[320][480];
    memset(chico, 0, sizeof(chico));
    launcher_render(&l, &c, (uint32_t *)chico, 480, 320);
    check_true("entra al menos una fila en 480x320", l.filas_n >= 1);
    check_true("y el boton de JUGAR tiene tamanio util",
               l.boton_jugar[2] > 40 && l.boton_jugar[3] > 10);

    int pintados = 0;
    for (int y = 0; y < 320; y++) {
        for (int x = 0; x < 480; x++) {
            if (chico[y][x] != 0u) { pintados++; }
        }
    }
    check_true("dibujo algo", pintados > 480 * 320 / 2);
}

/* Sin teclado (telefono): las filas de asignar teclas no se muestran.
 *
 * Es lo que pidio el usuario y tiene razon: en Android no hay teclado,
 * esas filas no se pueden completar -- hay que APRETAR la tecla que se
 * quiere asignar -- y ademas no se usan, porque ahi se juega con los
 * controles en pantalla. Son 14 de 23 filas: dejarlas visibles entierra
 * la configuracion que de verdad importa detras de un desplazamiento
 * largo. */
static void test_sin_teclado(void) {
    Config c;
    config_defaults(&c);
    Launcher con_teclado, sin_teclado;
    launcher_init(&con_teclado);
    launcher_init(&sin_teclado);
    launcher_set_tactil(&sin_teclado, 1);

    int n_con = launcher_filas_total(&con_teclado);
    int n_sin = launcher_filas_total(&sin_teclado);
    check_true("con teclado se ven mas filas", n_sin < n_con);

    /* Lo que desaparece es EXACTAMENTE: las filas de tecla (no hay
     * teclado con que completarlas) mas TAMANIO DE VENTANA y PANTALLA
     * COMPLETA (en Android la ventana es siempre toda la pantalla y el
     * sistema decide su tamanio; peor todavia, tocarlas hacia reaparecer
     * la barra de estado). Ni una fila mas. */
    int deben_irse = 0;
    for (int i = 0; i < n_con; i++) {
        int row = launcher_fila_modelo(&con_teclado, i);
        if (menu_row_is_key(row) || row == MENU_ROW_SCALE ||
                row == MENU_ROW_FULLSCREEN) {
            deben_irse++;
        }
    }
    CHECK("desaparecieron justo las filas que no sirven con el dedo",
          n_con - n_sin, deben_irse);
    for (int i = 0; i < n_sin; i++) {
        int row = launcher_fila_modelo(&sin_teclado, i);
        if (menu_row_is_key(row) || row == MENU_ROW_SCALE ||
                row == MENU_ROW_FULLSCREEN) {
            printf("FAIL: quedo visible una fila que no sirve con el dedo "
                   "(modelo %d)\n", row);
            g_failures++;
            break;
        }
    }

    /* Y las opciones que importan siguen estando. */
    int hay_audio = 0, hay_tactiles = 0;
    for (int i = 0; i < n_sin; i++) {
        int row = launcher_fila_modelo(&sin_teclado, i);
        if (row == MENU_ROW_AUDIO)    { hay_audio = 1; }
        if (row == MENU_ROW_TACTILES) { hay_tactiles = 1; }
    }
    check_true("sigue estando la opcion de audio", hay_audio);
    check_true("sigue estando la de controles en pantalla", hay_tactiles);

    /* Navegar no puede caer NUNCA en una fila oculta: si cayera, las
     * flechas se moverian sin que nada cambie en pantalla. */
    for (int i = 0; i < n_sin + 5; i++) {
        launcher_handle(&sin_teclado, &c, MENU_ACT_DOWN);
        int row = sin_teclado.fila;
        if (row != LAUNCHER_FILA_JUGAR &&
                (menu_row_is_key(row) || row == MENU_ROW_SCALE ||
                 row == MENU_ROW_FULLSCREEN)) {
            printf("FAIL: el cursor cayo en una fila oculta (%d)\n", row);
            g_failures++;
            break;
        }
    }

    /* Y el toque tambien respeta la lista: cada fila dibujada tiene que
     * ser una de las visibles. */
    Launcher l;
    launcher_init(&l);
    launcher_set_tactil(&l, 1);
    render(&l, &c);
    for (int i = 0; i < l.filas_n; i++) {
        int row = l.filas_idx[i];
        if (menu_row_is_key(row) || row == MENU_ROW_SCALE ||
                row == MENU_ROW_FULLSCREEN) {
            printf("FAIL: se dibujo una fila oculta (modelo %d)\n", row);
            g_failures++;
            break;
        }
    }
    check_true("se dibujaron filas igual", l.filas_n > 3);
}

/* El menu de PAUSA es la misma pantalla con otro boton arriba.
 *
 * Lo que importa: que de ahi SE PUEDA SALIR. El menu anterior solo
 * entendia teclado, asi que en un telefono abrirlo dejaba el juego
 * congelado sin forma de volver -- el usuario lo reporto como "el menu
 * tactil no hace nada". */
static void test_modo_pausa(void) {
    Config c;
    config_defaults(&c);
    Launcher l;
    launcher_init(&l);
    launcher_set_modo(&l, LAUNCHER_MODO_PAUSA);

    CHECK("empieza en el boton de arriba", l.fila, LAUNCHER_FILA_JUGAR);
    launcher_handle(&l, &c, MENU_ACT_ACCEPT);
    CHECK("el boton de arriba vuelve al juego", l.resultado, LAUNCHER_JUGAR);

    /* Cancelar en PAUSA vuelve al juego; en la pantalla de inicio, en
     * cambio, sale de la app. Confundirlos seria cerrar la partida de
     * alguien al apretar ESC. */
    launcher_init(&l);
    launcher_set_modo(&l, LAUNCHER_MODO_PAUSA);
    launcher_handle(&l, &c, MENU_ACT_CANCEL);
    CHECK("cancelar en pausa vuelve al juego", l.resultado, LAUNCHER_JUGAR);

    launcher_init(&l);
    launcher_handle(&l, &c, MENU_ACT_CANCEL);
    CHECK("cancelar en la pantalla de inicio sale de la app",
          l.resultado, LAUNCHER_SALIR);

    /* Y con el dedo: tocar el boton de arriba tiene que volver al juego.
     * Es la unica salida en un telefono. */
    launcher_init(&l);
    launcher_set_modo(&l, LAUNCHER_MODO_PAUSA);
    launcher_set_tactil(&l, 1);
    render(&l, &c);
    int bx = l.boton_jugar[0] + l.boton_jugar[2] / 2;
    int by = l.boton_jugar[1] + l.boton_jugar[3] / 2;
    CHECK("tocar el boton acierta", launcher_tocar(&l, &c, bx, by), 1);
    CHECK("y vuelve al juego", l.resultado, LAUNCHER_JUGAR);

    /* Las filas son las mismas que en la pantalla de inicio: el modo
     * cambia el boton de arriba y el fondo, no el modelo. */
    Launcher inicio, pausa;
    launcher_init(&inicio);
    launcher_init(&pausa);
    launcher_set_modo(&pausa, LAUNCHER_MODO_PAUSA);
    CHECK("las mismas filas en los dos modos",
          launcher_filas_total(&pausa), launcher_filas_total(&inicio));
}

int main(void) {
    test_jugar();
    test_modo_pausa();
    test_sin_teclado();
    test_mismas_opciones();
    test_toque_cae_donde_se_ve();
    test_desplazamiento();
    test_no_queda_atrapado();
    test_marca_cambios();
    test_tamanio_chico();

    if (g_failures == 0) {
        printf("OK: pantalla de inicio -- JUGAR con tecla y con el dedo, las "
               "mismas opciones que el menu de ESC, el toque cae en la fila "
               "que se ve, desplazamiento, y no se queda atrapado pidiendo "
               "una tecla\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
