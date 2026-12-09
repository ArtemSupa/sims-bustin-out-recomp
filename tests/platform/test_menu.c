/* Test del menu de configuracion (src/platform/menu.c) y de la fuente
 * (src/platform/font.c).
 *
 * La logica del menu esta separada del dibujo y sin SDL justamente para
 * poder probarla aca. Lo que se verifica no es "se ve bonito" sino las
 * cosas que se rompen y despues cuestan caro: que remapear una tecla no
 * deje dos botones con la misma (el juego responderia a las dos cosas a la
 * vez), que los rangos no se pasen, que cancelar no cambie nada, y que la
 * marca de "hay que persistir" solo se prenda cuando algo cambio de verdad.
 */
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "menu.h"
#include "font.h"

static int g_failures = 0;

#define CHECK_INT(desc, actual, expected)                                    \
    do {                                                                     \
        long a_ = (long)(actual);                                            \
        long e_ = (long)(expected);                                          \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=%ld, esperado=%ld)\n", desc, a_, e_); \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

#define CHECK_STR(desc, actual, expected)                                    \
    do {                                                                     \
        if (strcmp((actual), (expected)) != 0) {                             \
            printf("FAIL: %s (obtenido=\"%s\", esperado=\"%s\")\n",          \
                   desc, (actual), (expected));                              \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

static void act(Menu *m, Config *c, MenuAction a) { menu_handle(m, c, a); }

/* Mueve el cursor hasta `row` yendo para abajo. */
static void goto_row(Menu *m, Config *c, int row) {
    for (int guard = 0; m->row != row && guard < menu_row_count() * 2; guard++) {
        act(m, c, MENU_ACT_DOWN);
    }
}

/* ------------------------------------------------------------------ */
/* Proveedor de cheats de mentira                                      */
/* ------------------------------------------------------------------ */
/* El menu no conoce el motor de cheats: se lo pregunta a un proveedor. Eso
 * es lo que permite probar las filas de cheats aca, sin la ROM ni el bus
 * ni el runtime. */
static const char *FALSOS[] = { "Dinero al maximo", "Necesidades llenas", "Todo desbloqueado" };
static int falso_activo[3];
static int falso_count(void) { return 3; }
static const char *falso_name(int i) { return FALSOS[i]; }
static int falso_is_enabled(int i) { return falso_activo[i]; }
static void falso_set_enabled(int i, int e) { falso_activo[i] = e ? 1 : 0; }
static const MenuCheats FALSO_PROVEEDOR = {
    falso_count, falso_name, falso_is_enabled, falso_set_enabled
};

int main(void) {
    /* --- Abrir, cerrar, y que con el menu cerrado no pase nada. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        CHECK_INT("arranca cerrado", menu_is_open(&m), 0);
        CHECK_INT("cerrado: no consume acciones",
                  menu_handle(&m, &c, MENU_ACT_DOWN), 0);
        menu_open(&m);
        CHECK_INT("abierto", menu_is_open(&m), 1);
        CHECK_INT("abierto: consume todo", menu_handle(&m, &c, MENU_ACT_DOWN), 1);
        act(&m, &c, MENU_ACT_CANCEL);
        CHECK_INT("ESC cierra", menu_is_open(&m), 0);
    }

    /* --- El cursor da la vuelta, y la primera fila es el primer boton. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);
        CHECK_INT("abre en la primera fila", m.row, 0);
        act(&m, &c, MENU_ACT_UP);
        CHECK_INT("subir desde la primera va a la ultima", m.row, menu_row_count() - 1);
        act(&m, &c, MENU_ACT_DOWN);
        CHECK_INT("y bajar vuelve a la primera", m.row, 0);
    }

    /* --- Remapear una tecla. Y lo que importa: no quedan dos botones con
     * la misma tecla. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);
        goto_row(&m, &c, CFG_BTN_A);
        act(&m, &c, MENU_ACT_ACCEPT);
        CHECK_INT("ENTER en un boton pide una tecla", m.state, MENU_WAITING_KEY);
        CHECK_INT("esperando tecla: no cambio nada todavia", m.dirty, 0);

        /* Se le asigna la tecla que hoy tiene B. */
        CHECK_STR("control: B tiene X", c.keys[CFG_BTN_B], "X");
        CHECK_INT("se asigna", menu_assign_key(&m, &c, "X"), 1);
        CHECK_STR("A quedo en X", c.keys[CFG_BTN_A], "X");
        CHECK_STR("y B quedo SIN asignar, no duplicada", c.keys[CFG_BTN_B], "");
        CHECK_INT("vuelve al menu", m.state, MENU_OPEN);
        CHECK_INT("queda marcado para persistir", m.dirty, 1);

        /* Un boton sin asignar se muestra como tal. */
        char lab[64], val[64];
        check_true("hay texto para la fila de B",
                   menu_row_text(&m, &c, CFG_BTN_B, lab, sizeof(lab), val, sizeof(val)));
        CHECK_STR("B se muestra como sin asignar", val, "(sin asignar)");
    }

    /* --- Cancelar la captura no cambia nada. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);
        goto_row(&m, &c, CFG_BTN_A);
        act(&m, &c, MENU_ACT_ACCEPT);
        act(&m, &c, MENU_ACT_CANCEL);
        CHECK_INT("ESC durante la captura vuelve al menu, no cierra", m.state, MENU_OPEN);
        CHECK_STR("y la tecla no cambio", c.keys[CFG_BTN_A], "Z");
        CHECK_INT("no se marco nada para persistir", m.dirty, 0);

        /* Lo mismo asignando una tecla vacia. */
        act(&m, &c, MENU_ACT_ACCEPT);
        CHECK_INT("tecla vacia: no asigna", menu_assign_key(&m, &c, ""), 0);
        CHECK_STR("y la tecla sigue igual", c.keys[CFG_BTN_A], "Z");
    }

    /* --- Los valores numericos se mueven dentro de su rango y NO dan la
     * vuelta: pasar de 100% a 0% de un flechazo seria un sobresalto. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);
        goto_row(&m, &c, MENU_ROW_VOLUME);

        char lab[64], val[64];
        menu_row_text(&m, &c, m.row, lab, sizeof(lab), val, sizeof(val));
        CHECK_STR("la fila es la de volumen", lab, "Volumen");
        CHECK_STR("arranca en 100%", val, "100%");

        act(&m, &c, MENU_ACT_RIGHT);
        CHECK_INT("volumen no pasa de 100", c.audio_volume, 100);
        CHECK_INT("y como no cambio, no se marca para persistir", m.dirty, 0);

        act(&m, &c, MENU_ACT_LEFT);
        CHECK_INT("baja de a 5", c.audio_volume, 95);
        CHECK_INT("ahora si se marca", m.dirty, 1);

        for (int i = 0; i < 100; i++) { act(&m, &c, MENU_ACT_LEFT); }
        CHECK_INT("volumen se queda en 0, no da la vuelta", c.audio_volume, 0);
    }

    /* --- Cada rango numerico respeta sus limites reales. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);

        goto_row(&m, &c, MENU_ROW_SCALE);
        for (int i = 0; i < 20; i++) { act(&m, &c, MENU_ACT_RIGHT); }
        CHECK_INT("escala tope 6", c.scale, 6);
        for (int i = 0; i < 20; i++) { act(&m, &c, MENU_ACT_LEFT); }
        CHECK_INT("escala piso 1", c.scale, 1);

        goto_row(&m, &c, MENU_ROW_LATENCY);
        for (int i = 0; i < 200; i++) { act(&m, &c, MENU_ACT_RIGHT); }
        CHECK_INT("colchon tope 500", c.audio_latency_ms, 500);
        for (int i = 0; i < 200; i++) { act(&m, &c, MENU_ACT_LEFT); }
        CHECK_INT("colchon piso 15", c.audio_latency_ms, 15);

        goto_row(&m, &c, MENU_ROW_AUDIO);
        act(&m, &c, MENU_ACT_LEFT);
        CHECK_INT("audio se puede apagar", c.audio_enabled, 0);
        act(&m, &c, MENU_ACT_RIGHT);
        CHECK_INT("y volver a prender", c.audio_enabled, 1);
    }

    /* --- En una fila de boton, izquierda/derecha no deben hacer nada. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);
        goto_row(&m, &c, CFG_BTN_START);
        act(&m, &c, MENU_ACT_RIGHT);
        act(&m, &c, MENU_ACT_LEFT);
        CHECK_STR("la tecla no cambio", c.keys[CFG_BTN_START], "Return");
        CHECK_INT("y no se marco nada", m.dirty, 0);
    }

    /* --- Desplazamiento: con 23 filas y 15 visibles, el menu tiene que
     * seguir al cursor. Lo que importa: la fila seleccionada SIEMPRE esta
     * dentro de la ventana visible, y el desplazamiento es el minimo
     * necesario (saltar la lista entera hace perder la referencia). --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);
        check_true("hay mas filas que lugar en pantalla",
                   menu_row_count() > MENU_VISIBLE_ROWS);
        CHECK_INT("al abrir, arranca arriba de todo", m.top, 0);

        /* Bajando una por una, el cursor nunca se sale de la ventana. */
        for (int i = 0; i < menu_row_count() * 2; i++) {
            act(&m, &c, MENU_ACT_DOWN);
            if (m.row < m.top || m.row >= m.top + MENU_VISIBLE_ROWS) {
                printf("FAIL: bajando, la fila %d quedo fuera de la ventana "
                       "[%d,%d)\n", m.row, m.top, m.top + MENU_VISIBLE_ROWS);
                g_failures++;
                break;
            }
            if (m.top < 0 || m.top > menu_row_count() - MENU_VISIBLE_ROWS) {
                printf("FAIL: el desplazamiento %d se salio de rango\n", m.top);
                g_failures++;
                break;
            }
        }
        /* Y subiendo tambien. */
        for (int i = 0; i < menu_row_count() * 2; i++) {
            act(&m, &c, MENU_ACT_UP);
            if (m.row < m.top || m.row >= m.top + MENU_VISIBLE_ROWS) {
                printf("FAIL: subiendo, la fila %d quedo fuera de la ventana "
                       "[%d,%d)\n", m.row, m.top, m.top + MENU_VISIBLE_ROWS);
                g_failures++;
                break;
            }
        }

        /* Mientras el cursor entra en la ventana, NO se desplaza. */
        menu_open(&m);
        for (int i = 0; i < MENU_VISIBLE_ROWS - 1; i++) {
            act(&m, &c, MENU_ACT_DOWN);
        }
        CHECK_INT("no se desplaza mientras el cursor entra", m.top, 0);
        act(&m, &c, MENU_ACT_DOWN);
        CHECK_INT("y recien ahi se desplaza UNA fila", m.top, 1);
    }

    /* --- Teclas del emulador: se remapean igual que los botones, y una
     * tecla no puede quedar siendo boton Y accion a la vez. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);

        char lab[64], val[64];
        menu_row_text(&m, &c, MENU_ROW_HOTKEY0 + CFG_HK_TURBO, lab, sizeof(lab),
                      val, sizeof(val));
        CHECK_STR("hay fila para el turbo", lab, "Turbo (mantener)");
        CHECK_STR("el turbo arranca en Tab", val, "Tab");

        check_true("las filas de tecla incluyen las del emulador",
                   menu_row_is_key(MENU_ROW_HOTKEY0 + CFG_HK_TURBO));
        check_true("las filas de opciones NO son de tecla",
                   !menu_row_is_key(MENU_ROW_VOLUME));

        /* Asignarle al turbo la tecla que hoy tiene el boton B. */
        goto_row(&m, &c, MENU_ROW_HOTKEY0 + CFG_HK_TURBO);
        act(&m, &c, MENU_ACT_ACCEPT);
        CHECK_INT("ENTER en una tecla del emulador pide tecla",
                  m.state, MENU_WAITING_KEY);
        CHECK_INT("se asigna", menu_assign_key(&m, &c, "X"), 1);
        CHECK_STR("el turbo quedo en X", c.hotkeys[CFG_HK_TURBO], "X");
        CHECK_STR("y el boton B se quedo sin tecla, no duplicada",
                  c.keys[CFG_BTN_B], "");

        /* Y al reves: un boton se queda con una tecla del emulador. */
        goto_row(&m, &c, CFG_BTN_L);
        act(&m, &c, MENU_ACT_ACCEPT);
        menu_assign_key(&m, &c, "P");
        CHECK_STR("L quedo en P", c.keys[CFG_BTN_L], "P");
        CHECK_STR("y la pausa se quedo sin tecla", c.hotkeys[CFG_HK_PAUSE], "");
    }

    /* --- Las opciones nuevas se mueven en su rango. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);

        goto_row(&m, &c, MENU_ROW_TURBO);
        for (int i = 0; i < 40; i++) { act(&m, &c, MENU_ACT_RIGHT); }
        CHECK_INT("turbo tope 16x", c.turbo_speed, 16);
        for (int i = 0; i < 40; i++) { act(&m, &c, MENU_ACT_LEFT); }
        CHECK_INT("turbo piso 2x", c.turbo_speed, 2);

        goto_row(&m, &c, MENU_ROW_FULLSCREEN);
        act(&m, &c, MENU_ACT_RIGHT);
        CHECK_INT("pantalla completa se prende", c.fullscreen, 1);
        goto_row(&m, &c, MENU_ROW_SMOOTH);
        act(&m, &c, MENU_ACT_RIGHT);
        CHECK_INT("escalado suave se prende", c.smooth_scaling, 1);
        goto_row(&m, &c, MENU_ROW_SHOWFPS);
        act(&m, &c, MENU_ACT_RIGHT);
        CHECK_INT("mostrar fps se prende", c.show_fps, 1);

        char lab[64], val[64];
        menu_row_text(&m, &c, MENU_ROW_SMOOTH, lab, sizeof(lab), val, sizeof(val));
        CHECK_STR("el escalado se describe en palabras", val, "suave");
    }

    /* --- Cheats: aparecen como filas al final, y se prenden desde el
     * menu. Sin proveedor, la seccion no existe. --- */
    {
        menu_set_cheats(NULL);
        CHECK_INT("sin proveedor: solo las filas fijas",
                  menu_row_count(), MENU_FIXED_ROWS);
        CHECK_INT("sin proveedor: ninguna fila es de cheat",
                  menu_row_is_cheat(MENU_ROW_CHEATS, NULL), 0);

        falso_activo[0] = falso_activo[1] = falso_activo[2] = 0;
        menu_set_cheats(&FALSO_PROVEEDOR);
        CHECK_INT("con 3 cheats, 3 filas mas",
                  menu_row_count(), MENU_FIXED_ROWS + 3);

        int ci = -1;
        CHECK_INT("la primera fila de cheat se reconoce",
                  menu_row_is_cheat(MENU_ROW_CHEATS, &ci), 1);
        CHECK_INT("y es el cheat 0", ci, 0);
        CHECK_INT("la fila de antes NO es de cheat",
                  menu_row_is_cheat(MENU_ROW_CHEATS - 1, NULL), 0);
        CHECK_INT("una fila pasada tampoco",
                  menu_row_is_cheat(MENU_ROW_CHEATS + 3, NULL), 0);

        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);

        char lab[64], val[64];
        menu_row_text(&m, &c, MENU_ROW_CHEATS + 1, lab, sizeof(lab), val, sizeof(val));
        CHECK_STR("la fila muestra el nombre del cheat", lab, "Necesidades llenas");
        CHECK_STR("y que esta apagado", val, "no");

        /* ENTER lo prende. */
        goto_row(&m, &c, MENU_ROW_CHEATS + 1);
        act(&m, &c, MENU_ACT_ACCEPT);
        CHECK_INT("ENTER prende el cheat", falso_activo[1], 1);
        CHECK_INT("y NO entra en modo de capturar tecla", m.state, MENU_OPEN);
        CHECK_INT("queda marcado para persistir", m.dirty, 1);
        menu_row_text(&m, &c, MENU_ROW_CHEATS + 1, lab, sizeof(lab), val, sizeof(val));
        CHECK_STR("y la fila lo muestra", val, "SI");

        /* ENTER de nuevo lo apaga. */
        act(&m, &c, MENU_ACT_ACCEPT);
        CHECK_INT("ENTER otra vez lo apaga", falso_activo[1], 0);

        /* Derecha prende, izquierda apaga, y no dan la vuelta. */
        act(&m, &c, MENU_ACT_RIGHT);
        CHECK_INT("derecha lo prende", falso_activo[1], 1);
        act(&m, &c, MENU_ACT_RIGHT);
        CHECK_INT("derecha de nuevo lo deja prendido", falso_activo[1], 1);
        act(&m, &c, MENU_ACT_LEFT);
        CHECK_INT("izquierda lo apaga", falso_activo[1], 0);
        act(&m, &c, MENU_ACT_LEFT);
        CHECK_INT("izquierda de nuevo lo deja apagado", falso_activo[1], 0);

        /* Los vecinos no se tocaron. */
        CHECK_INT("el cheat 0 sigue apagado", falso_activo[0], 0);
        CHECK_INT("el cheat 2 tambien", falso_activo[2], 0);

        /* Todas las filas, incluidas las de cheat, tienen texto y entran. */
        const int util = menu_panel_inner_width(240);
        for (int r = 0; r < menu_row_count(); r++) {
            char l2[64], v2[64];
            if (!menu_row_text(&m, &c, r, l2, sizeof(l2), v2, sizeof(v2))) {
                printf("FAIL: la fila %d no tiene texto\n", r);
                g_failures++;
                continue;
            }
            int juntos = font_text_width(l2) + font_text_width(v2) +
                         3 * FONT_ADVANCE;
            if (juntos > util) {
                printf("FAIL: la fila %d (\"%s\" + \"%s\") no entra en el panel\n",
                       r, l2, v2);
                g_failures++;
            }
        }

        /* Y el desplazamiento sigue al cursor tambien con las filas nuevas. */
        menu_open(&m);
        for (int i = 0; i < menu_row_count() * 2; i++) {
            act(&m, &c, MENU_ACT_DOWN);
            if (m.row < m.top || m.row >= m.top + MENU_VISIBLE_ROWS) {
                printf("FAIL: con cheats, la fila %d quedo fuera de la ventana\n", m.row);
                g_failures++;
                break;
            }
        }

        menu_set_cheats(NULL);
    }

    /* --- "Volver al juego" cierra. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);
        goto_row(&m, &c, menu_row_count() - 1);
        char lab[64], val[64];
        menu_row_text(&m, &c, m.row, lab, sizeof(lab), val, sizeof(val));
        CHECK_STR("la ultima fila es volver al juego", lab, "Volver al juego");
        check_true("y lo sigue siendo con cheats cargados",
                   menu_row_is_close(menu_row_count() - 1));
        act(&m, &c, MENU_ACT_ACCEPT);
        CHECK_INT("y cierra", menu_is_open(&m), 0);
    }

    /* --- Todas las filas tienen texto, y ninguna se desborda. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);
        for (int r = 0; r < menu_row_count(); r++) {
            char lab[64], val[64];
            if (!menu_row_text(&m, &c, r, lab, sizeof(lab), val, sizeof(val))) {
                printf("FAIL: la fila %d no tiene texto\n", r);
                g_failures++;
                continue;
            }
            if (lab[0] == '\0') {
                printf("FAIL: la fila %d tiene etiqueta vacia\n", r);
                g_failures++;
            }
        }
        char lab[64], val[64];
        CHECK_INT("fuera de rango: no devuelve texto",
                  menu_row_text(&m, &c, menu_row_count(), lab, sizeof(lab), val, sizeof(val)), 0);
        CHECK_INT("negativo: no devuelve texto",
                  menu_row_text(&m, &c, -1, lab, sizeof(lab), val, sizeof(val)), 0);
        check_true("hay linea de ayuda", menu_hint(&m) != NULL && menu_hint(&m)[0]);
    }

    /* --- Que NADA se salga del panel. Un texto mas largo que el ancho
     * util se dibuja igual y se corta contra el borde, y eso solo se
     * descubre mirando la pantalla: paso con la linea de ayuda, que se veia
     * "... - ESC: SA". --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);
        const int util = menu_panel_inner_width(240);
        check_true("el ancho util del panel es razonable", util > 150 && util < 240);

        /* Las lineas de ayuda de los tres estados posibles. */
        for (int estado = 0; estado < 2; estado++) {
            m.state = estado ? MENU_WAITING_KEY : MENU_OPEN;
            for (int r = 0; r < menu_row_count(); r++) {
                m.row = r;
                int anc = font_text_width(menu_hint(&m));
                if (anc > util) {
                    printf("FAIL: la ayuda de la fila %d mide %d px y el panel "
                           "da %d: se va a cortar -- \"%s\"\n",
                           r, anc, util, menu_hint(&m));
                    g_failures++;
                }
            }
        }

        /* Etiqueta + valor de cada fila, que se dibujan en los dos
         * extremos: lo que no puede pasar es que se superpongan. */
        m.state = MENU_OPEN;
        for (int r = 0; r < menu_row_count(); r++) {
            char lab[64], val[64];
            menu_row_text(&m, &c, r, lab, sizeof(lab), val, sizeof(val));
            int juntos = font_text_width(lab) + font_text_width(val) +
                         2 * FONT_ADVANCE /* la sangria del cursor */ +
                         FONT_ADVANCE     /* un espacio minimo entre los dos */;
            if (juntos > util) {
                printf("FAIL: la fila %d (\"%s\" + \"%s\") mide %d px y el "
                       "panel da %d: se van a superponer\n",
                       r, lab, val, juntos, util);
                g_failures++;
            }
        }
    }

    /* --- Qué necesita reiniciar y qué no. --- */
    {
        CHECK_INT("la escala YA no necesita reiniciar (se aplica en vivo)",
                  menu_row_needs_restart(MENU_ROW_SCALE), 0);
        CHECK_INT("prender/apagar audio necesita reiniciar",
                  menu_row_needs_restart(MENU_ROW_AUDIO), 1);
        CHECK_INT("el volumen NO necesita reiniciar",
                  menu_row_needs_restart(MENU_ROW_VOLUME), 0);
        CHECK_INT("remapear una tecla NO necesita reiniciar",
                  menu_row_needs_restart(CFG_BTN_A), 0);
    }

    /* --- La fuente: todo lo que el menu puede llegar a dibujar tiene
     * glifo. Un caracter sin glifo se dibuja como un bloque, asi que sin
     * este chequeo el agujero se descubre mirando la pantalla. --- */
    {
        Menu m; Config c;
        menu_init(&m); config_defaults(&c);
        menu_open(&m);

        static const uint8_t BLOQUE[FONT_H] = { 7, 7, 7, 7, 7 };
        int faltantes = 0;
        /* Todas las etiquetas, valores y lineas de ayuda de todas las filas
         * y de los dos estados. */
        for (int estado = 0; estado < 2; estado++) {
            m.state = estado ? MENU_WAITING_KEY : MENU_OPEN;
            for (int r = 0; r < menu_row_count(); r++) {
                m.row = r;
                char lab[64], val[64];
                menu_row_text(&m, &c, r, lab, sizeof(lab), val, sizeof(val));
                const char *textos[3] = { lab, val, menu_hint(&m) };
                for (int t = 0; t < 3; t++) {
                    for (const char *p = textos[t]; p && *p; p++) {
                        if (memcmp(font_glyph(*p), BLOQUE, FONT_H) == 0) {
                            printf("FAIL: la fuente no tiene glifo para '%c' "
                                   "(0x%02X), que el menu dibuja\n", *p, (unsigned char)*p);
                            faltantes++;
                        }
                    }
                }
            }
        }
        CHECK_INT("ningun caracter del menu queda sin glifo", faltantes, 0);

        CHECK_INT("ancho de texto vacio", font_text_width(""), 0);
        CHECK_INT("ancho de un caracter", font_text_width("A"), FONT_W);
        CHECK_INT("ancho de tres caracteres", font_text_width("ABC"),
                  3 * FONT_ADVANCE - 1);
        check_true("minusculas usan el glifo de la mayuscula",
                   memcmp(font_glyph('a'), font_glyph('A'), FONT_H) == 0);
    }

    if (g_failures == 0) {
        printf("OK: menu de configuracion -- navegacion circular, remapeo de "
               "teclas que no deja duplicados, cancelacion sin efectos, "
               "rangos numericos que no dan la vuelta, desplazamiento que "
               "sigue al cursor sin saltos, teclas del emulador que no "
               "chocan con los botones, texto en todas las filas, y la "
               "fuente cubre cada caracter que el menu dibuja\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
