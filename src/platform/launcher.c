#include "launcher.h"

#include <stdio.h>
#include <string.h>

#include "ui_draw.h"

/* Medidas, en fracciones del alto del lienzo. Relativas y no en pixeles
 * fijos porque el mismo codigo dibuja en una ventana de escritorio de
 * 720x480 y en un telefono de 2340x1080.
 *
 * Los numeros salen de MIRAR el render, no de estimarlos. El primer
 * intento tenia el titulo al doble de este tamanio y el boton de JUGAR
 * le caia encima; y con filas de h/11 entraban seis opciones de treinta
 * y pico, o sea que casi todo quedaba detras de un desplazamiento.
 *
 * FILA_ALTO en h/18 es un compromiso medido: en el telefono (lienzo de
 * 540 de alto sobre una pantalla de 1080) son 30 pixeles de lienzo = 60
 * reales, que es un blanco comodo para un dedo, y entran nueve filas. */
#define MARGEN(h)        ((h) / 24)
#define BANDA_TITULO(h)  ((h) / 5)
#define JUGAR_ALTO(h)    ((h) / 9)
#define FILA_ALTO(h)     ((h) / 18)
#define FILA_SEP(h)      ((h) / 135 < 2 ? 2 : (h) / 135)
#define AYUDA_ALTO(h)    ((h) / 11)

/* Donde empieza la lista de opciones: debajo del titulo y del boton. */
static int lista_y(int h) {
    return BANDA_TITULO(h) + JUGAR_ALTO(h) + MARGEN(h);
}

int launcher_filas_visibles(int h) {
    int alto_util = h - lista_y(h) - AYUDA_ALTO(h);
    int paso = FILA_ALTO(h) + FILA_SEP(h);
    int n = (paso > 0) ? alto_util / paso : 0;
    if (n < 1) { n = 1; }
    if (n > 32) { n = 32; }   /* el tope de filas_rect */
    return n;
}

void launcher_init(Launcher *l) {
    memset(l, 0, sizeof(*l));
    menu_init(&l->menu);
    /* El menu se abre para que menu_handle() procese acciones: su estado
     * CERRADO significa "el juego recibe el input", que aca no aplica. */
    menu_open(&l->menu);
    l->modo = LAUNCHER_MODO_INICIO;
    l->tactil = 0;
    l->fila = LAUNCHER_FILA_JUGAR;
    l->resultado = LAUNCHER_EN_PANTALLA;
}

void launcher_set_modo(Launcher *l, LauncherModo modo) {
    if (l) { l->modo = modo; }
}

void launcher_set_tactil(Launcher *l, int tactil) {
    if (!l) { return; }
    l->tactil = tactil ? 1 : 0;
    /* El cursor puede estar parado en una fila que acaba de
     * desaparecer. Volver arriba es lo unico sensato: dejarlo donde
     * estaba lo pondria sobre una fila invisible y las flechas se
     * moverian sin que nada se vea. */
    l->fila = LAUNCHER_FILA_JUGAR;
    l->top = 0;
}

/* Las filas de opciones son las del menu MENOS la ultima ("volver al
 * juego"), que aca no tiene sentido: todavia no se entro a ninguna
 * partida, y para eso esta el boton de JUGAR. Y menos las de asignar
 * teclas, si estan ocultas (ver mostrar_teclas en launcher.h). */
static int lista_filas(const Launcher *l, int *out, int max) {
    int n = 0;
    int total = menu_row_count() - 1;
    for (int row = 0; row < total && n < max; row++) {
        if (l->tactil &&
            (menu_row_is_key(row) ||
             row == MENU_ROW_SCALE || row == MENU_ROW_FULLSCREEN)) {
            continue;
        }
        out[n++] = row;
    }
    return n;
}

int launcher_filas_total(const Launcher *l) {
    int filas[LAUNCHER_MAX_FILAS];
    return l ? lista_filas(l, filas, LAUNCHER_MAX_FILAS) : 0;
}

int launcher_fila_modelo(const Launcher *l, int i) {
    int filas[LAUNCHER_MAX_FILAS];
    int n = l ? lista_filas(l, filas, LAUNCHER_MAX_FILAS) : 0;
    return (i >= 0 && i < n) ? filas[i] : -1;
}

/* Posicion de `fila` (indice del MODELO) dentro de la lista visible, o
 * -1 si no esta. */
static int pos_de_fila(const Launcher *l, int fila) {
    int filas[LAUNCHER_MAX_FILAS];
    int n = lista_filas(l, filas, LAUNCHER_MAX_FILAS);
    for (int i = 0; i < n; i++) {
        if (filas[i] == fila) { return i; }
    }
    return -1;
}

/* `top` es una posicion en la LISTA VISIBLE, no un indice del modelo:
 * con las teclas ocultas los indices del modelo tienen agujeros y usarlos
 * para desplazar dejaria huecos en blanco. */
static void asegurar_visible(Launcher *l, int visibles) {
    if (l->fila < 0) {
        l->top = 0;
        return;
    }
    int pos = pos_de_fila(l, l->fila);
    if (pos < 0) {
        l->top = 0;
        return;
    }
    if (pos < l->top) {
        l->top = pos;
    } else if (pos >= l->top + visibles) {
        l->top = pos - visibles + 1;
    }
    int max_top = launcher_filas_total(l) - visibles;
    if (max_top < 0) { max_top = 0; }
    if (l->top > max_top) { l->top = max_top; }
    if (l->top < 0) { l->top = 0; }
}

static void activar_fila(Launcher *l, Config *c);

int launcher_handle(Launcher *l, Config *c, MenuAction a) {
    if (!l || l->resultado != LAUNCHER_EN_PANTALLA) {
        return 0;
    }
    int filas[LAUNCHER_MAX_FILAS];
    int n = lista_filas(l, filas, LAUNCHER_MAX_FILAS);

    /* Mientras se espera una tecla para reasignar un boton, el menu se
     * queda con TODO: si no, una flecha movería el cursor en vez de
     * asignarse como la tecla pedida. */
    if (l->menu.state == MENU_WAITING_KEY) {
        return menu_handle(&l->menu, c, a);
    }

    switch (a) {
    case MENU_ACT_UP: {
        int pos = pos_de_fila(l, l->fila);
        if (pos > 0) { l->fila = filas[pos - 1]; }
        else         { l->fila = LAUNCHER_FILA_JUGAR; }
        break;
    }
    case MENU_ACT_DOWN: {
        if (l->fila == LAUNCHER_FILA_JUGAR) {
            if (n > 0) { l->fila = filas[0]; }
        } else {
            int pos = pos_de_fila(l, l->fila);
            if (pos >= 0 && pos < n - 1) { l->fila = filas[pos + 1]; }
        }
        break;
    }
    case MENU_ACT_ACCEPT:
        if (l->fila == LAUNCHER_FILA_JUGAR) {
            l->resultado = LAUNCHER_JUGAR;
            return 1;
        }
        activar_fila(l, c);
        break;
    case MENU_ACT_CANCEL:
        /* En la pantalla de inicio, cancelar es salir de la app: no hay
         * partida atras a la que volver. En pausa, en cambio, es
         * justamente volver a ella. */
        l->resultado = (l->modo == LAUNCHER_MODO_PAUSA) ? LAUNCHER_JUGAR
                                                        : LAUNCHER_SALIR;
        return 1;
    case MENU_ACT_LEFT:
    case MENU_ACT_RIGHT:
        if (l->fila != LAUNCHER_FILA_JUGAR) {
            l->menu.row = l->fila;
            menu_handle(&l->menu, c, a);
            l->dirty |= l->menu.dirty;
        }
        break;
    default:
        return 0;
    }
    return 1;
}

/* Activar una fila: que significa "elegirla".
 *
 * El menu de ESC distingue dos gestos -- ENTER para las filas que hacen
 * algo (asignar una tecla, prender un cheat) e IZQUIERDA/DERECHA para
 * cambiar un valor (la escala, el volumen). Eso funciona con teclado.
 *
 * En una pantalla tactil no hay izquierda ni derecha: solo se puede
 * tocar. Si tocar una fila de valor no hiciera nada, la mitad de las
 * opciones serian inalcanzables en un telefono -- y justamente las que
 * mas se quieren tocar antes de jugar (volumen, latencia, escala).
 *
 * Asi que aca "activar" es: ENTER para las filas que lo entienden, y
 * DERECHA (pasar al siguiente valor) para las de valor. Y vale igual
 * para el teclado, para que las dos formas de usarlo coincidan: tocar
 * una fila y apretar ENTER encima de ella hacen lo mismo. */
static void activar_fila(Launcher *l, Config *c) {
    int ci;
    l->menu.row = l->fila;
    if (menu_row_is_key(l->fila) || menu_row_is_cheat(l->fila, &ci)) {
        menu_handle(&l->menu, c, MENU_ACT_ACCEPT);
    } else {
        menu_handle(&l->menu, c, MENU_ACT_RIGHT);
    }
    l->dirty |= l->menu.dirty;
}

static int dentro(const int *r, int x, int y) {
    return x >= r[0] && x < r[0] + r[2] && y >= r[1] && y < r[1] + r[3];
}

int launcher_tocar(Launcher *l, Config *c, int x, int y) {
    if (!l || l->resultado != LAUNCHER_EN_PANTALLA) {
        return 0;
    }
    if (l->menu.state == MENU_WAITING_KEY) {
        /* Esperando una tecla: un toque cancela la captura, porque en un
         * telefono no hay teclado con que completarla y quedarse
         * atrapado ahi seria un callejon sin salida. */
        menu_assign_key(&l->menu, c, NULL);
        return 1;
    }
    if (dentro(l->boton_jugar, x, y)) {
        l->fila = LAUNCHER_FILA_JUGAR;
        l->resultado = LAUNCHER_JUGAR;
        return 1;
    }
    for (int i = 0; i < l->filas_n; i++) {
        if (dentro(l->filas_rect[i], x, y)) {
            l->fila = l->filas_idx[i];
            activar_fila(l, c);
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Dibujo                                                              */
/* ------------------------------------------------------------------ */
static void fondo(const Launcher *l, uint32_t *px, int w, int h) {
    /* El degradado de la pantalla de titulo del juego: rojo oscuro
     * arriba, azul profundo abajo. Es lo que hace que esto se lea como
     * una pantalla mas del juego y no como un cuadro de dialogo.
     *
     * En PAUSA el mismo degradado va semitransparente: deja ver la
     * partida detenida atras, que es la forma de decir "esto no es otra
     * pantalla, el juego sigue ahi". */
    uint32_t a = (uint32_t)(l->modo == LAUNCHER_MODO_PAUSA ? 0xE4 : 0xFF);
    ui_vgradient(px, w, h, 0, 0, w, h,
                 (a << 24) | (UI_FONDO_ARRIBA & 0x00FFFFFFu),
                 (a << 24) | (UI_FONDO_ABAJO & 0x00FFFFFFu));

    /* Un par de bandas diagonales tenues, que es el patron del fondo del
     * menu principal real. Baratas y rompen el degradado plano. */
    int paso = h / 7;
    if (paso < 8) { paso = 8; }
    for (int d = -h; d < w; d += paso) {
        for (int j = 0; j < h; j++) {
            int xx = d + j / 2;
            ui_blend_px(px, w, h, xx, j, 0x10FFFFFFu);
            ui_blend_px(px, w, h, xx + 1, j, 0x10FFFFFFu);
        }
    }
}

/* Margen seguro de arriba.
 *
 * En un telefono la barra de estado del sistema se dibuja ENCIMA de la
 * ventana, y el titulo quedaba cortado por la mitad (se vio en el
 * telefono real). SDL2 no expone las "safe areas" de Android, asi que se
 * reserva una franja proporcional: alcanza para la barra de estado y en
 * escritorio solo baja el titulo un poco. */
#define MARGEN_SUPERIOR(h) ((h) / 12)

static void titulo(uint32_t *px, int w, int h) {
    const char *l1 = "LOS SIMS";
    const char *l2 = "TOMAN LA CALLE";

    /* La escala se ajusta hasta que las DOS lineas entren en la banda y
     * en el ancho. Fijarla por una fraccion del alto sola no alcanza: en
     * una ventana ancha y baja el titulo entra de alto y se sale de
     * ancho, y al reves en una vertical. */
    int esc = h / 54;
    if (esc < 2) { esc = 2; }
    while (esc > 1 &&
           (ui_text_width(l1, esc) > w - 4 * MARGEN(h) ||
            ui_text_height(esc) + ui_text_height((esc + 1) / 2) + esc
                > BANDA_TITULO(h) - MARGEN_SUPERIOR(h) - MARGEN(h))) {
        esc--;
    }
    int esc2 = (esc + 1) / 2;
    if (esc2 < 1) { esc2 = 1; }
    while (esc2 > 1 && ui_text_width(l2, esc2) > w - 4 * MARGEN(h)) { esc2--; }

    int alto = ui_text_height(esc) + esc + ui_text_height(esc2);
    int y = MARGEN_SUPERIOR(h) + (BANDA_TITULO(h) - MARGEN_SUPERIOR(h) - alto) / 2;
    if (y < MARGEN_SUPERIOR(h)) { y = MARGEN_SUPERIOR(h); }
    ui_text(px, w, h, (w - ui_text_width(l1, esc)) / 2, y, l1, esc,
            UI_TEXTO, 1);
    ui_text(px, w, h, (w - ui_text_width(l2, esc2)) / 2,
            y + ui_text_height(esc) + esc, l2, esc2, UI_ACENTO, 1);
}

void launcher_render(Launcher *l, const Config *c, uint32_t *px, int w, int h) {
    if (!l || !c || !px || w <= 0 || h <= 0) {
        return;
    }
    l->filas_n = 0;

    fondo(l, px, w, h);
    titulo(px, w, h);

    int margen = MARGEN(h);
    int fila_h = FILA_ALTO(h);
    int sep = FILA_SEP(h);
    int panel_x = w / 8;
    int panel_w = w - 2 * panel_x;

    /* ---------------- JUGAR ---------------- */
    int jug_h = JUGAR_ALTO(h);
    int jug_w = panel_w / 2;
    int jug_x = panel_x + (panel_w - jug_w) / 2;
    int jug_y = BANDA_TITULO(h);
    int sel_jugar = (l->fila == LAUNCHER_FILA_JUGAR);
    ui_round_rect(px, w, h, jug_x + 3, jug_y + 4, jug_w, jug_h, jug_h / 3,
                  UI_SOMBRA);
    ui_round_rect(px, w, h, jug_x, jug_y, jug_w, jug_h, jug_h / 3,
                  sel_jugar ? UI_SEL_FONDO : UI_PANEL);
    ui_round_rect_border(px, w, h, jug_x, jug_y, jug_w, jug_h, jug_h / 3, 3,
                         sel_jugar ? UI_SEL_BORDE : UI_PANEL_BORDE);
    {
        const char *texto = (l->modo == LAUNCHER_MODO_PAUSA)
                            ? "VOLVER AL JUEGO" : "JUGAR";
        int esc = jug_h / 8;
        if (esc < 2) { esc = 2; }
        while (esc > 1 && ui_text_width(texto, esc) > jug_w - jug_h) { esc--; }
        int tw = ui_text_width(texto, esc);
        ui_text(px, w, h, jug_x + (jug_w - tw) / 2,
                jug_y + (jug_h - ui_text_height(esc)) / 2, texto, esc,
                sel_jugar ? UI_TEXTO_SEL : UI_TEXTO, 1);
    }
    l->boton_jugar[0] = jug_x; l->boton_jugar[1] = jug_y;
    l->boton_jugar[2] = jug_w; l->boton_jugar[3] = jug_h;

    int y = lista_y(h);

    /* ---------------- opciones ---------------- */
    int visibles = launcher_filas_visibles(h);
    asegurar_visible(l, visibles);
    int filas[LAUNCHER_MAX_FILAS];
    int n = lista_filas(l, filas, LAUNCHER_MAX_FILAS);

    /* UNA sola escala para todas las filas, la que hace entrar a la mas
     * larga.
     *
     * El primer intento la calculaba por fila, y el resultado en el
     * telefono fue una lista con cada renglon de un tamanio distinto:
     * "ESCALADO NITIDO" enorme y "TAMANIO DE VENTANA" chiquito, porque
     * cada uno se agrandaba hasta llenar su propio ancho. Se veia
     * desprolijo y ademas hacia dificil leerla de un vistazo. */
    int pad = fila_h / 2;
    int esc = fila_h / 8;
    if (esc < 1) { esc = 1; }
    for (int k = 0; k < visibles && l->top + k < n; k++) {
        char e2[64], v2[64];
        if (!menu_row_text(&l->menu, c, filas[l->top + k], e2, sizeof(e2),
                           v2, sizeof(v2))) {
            continue;
        }
        while (esc > 1 &&
               ui_text_width(e2, esc) + ui_text_width(v2, esc) + pad * 3
                   > panel_w) {
            esc--;
        }
    }

    for (int k = 0; k < visibles && l->top + k < n; k++) {
        int row = filas[l->top + k];
        char etiqueta[64], valor[64];
        if (!menu_row_text(&l->menu, c, row, etiqueta, sizeof(etiqueta),
                           valor, sizeof(valor))) {
            continue;
        }
        int sel = (row == l->fila);
        ui_round_rect(px, w, h, panel_x, y, panel_w, fila_h, fila_h / 4,
                      sel ? UI_SEL_FONDO : UI_PANEL);
        ui_round_rect_border(px, w, h, panel_x, y, panel_w, fila_h, fila_h / 4,
                             2, sel ? UI_SEL_BORDE : UI_PANEL_BORDE);

        int ty = y + (fila_h - ui_text_height(esc)) / 2;
        ui_text(px, w, h, panel_x + pad, ty, etiqueta, esc,
                sel ? UI_TEXTO_SEL : UI_TEXTO, 0);
        if (valor[0]) {
            int vw = ui_text_width(valor, esc);
            ui_text(px, w, h, panel_x + panel_w - pad - vw, ty, valor,
                    esc, sel ? UI_TEXTO_SEL : UI_TEXTO_TENUE, 0);
        }

        if (l->filas_n < 32) {
            l->filas_rect[l->filas_n][0] = panel_x;
            l->filas_rect[l->filas_n][1] = y;
            l->filas_rect[l->filas_n][2] = panel_w;
            l->filas_rect[l->filas_n][3] = fila_h;
            l->filas_idx[l->filas_n] = row;
            l->filas_n++;
        }
        y += fila_h + sep;
    }

    /* Marcadores de "hay mas". Van FUERA del panel, en el margen que
     * queda libre a la derecha, y nunca encima de la columna de valores:
     * ese error ya se cometio una vez en el menu de ESC y solo se vio
     * mirando el render. Se chequea que haya lugar antes de dibujarlos;
     * si el panel ocupa casi todo el ancho, no se dibujan. */
    int esc_h = (fila_h / 8) < 1 ? 1 : (fila_h / 8);
    int mx = panel_x + panel_w + sep * 2;
    int hay_lugar = (mx + ui_text_width("V", esc_h) < w);
    if (hay_lugar && l->top > 0) {
        ui_text(px, w, h, mx, lista_y(h), "^", esc_h, UI_TEXTO_TENUE, 1);
    }
    if (hay_lugar && l->top + visibles < n) {
        ui_text(px, w, h, mx, y - fila_h, "V", esc_h, UI_TEXTO_TENUE, 1);
    }

    /* ---------------- ayuda ---------------- */
    const char *ayuda;
    if (l->menu.state == MENU_WAITING_KEY) {
        ayuda = menu_hint(&l->menu);
    } else if (l->modo == LAUNCHER_MODO_PAUSA) {
        ayuda = l->tactil ? "TOCA UNA FILA PARA CAMBIARLA. EL JUEGO ESTA EN PAUSA."
                          : "FLECHAS PARA MOVERSE, ENTER PARA CAMBIAR, ESC PARA VOLVER.";
    } else {
        ayuda = l->tactil ? "TOCA UNA FILA PARA CAMBIARLA. JUGAR PARA EMPEZAR."
                          : "FLECHAS PARA MOVERSE, ENTER PARA CAMBIAR. JUGAR PARA EMPEZAR.";
    }
    int esc_a = h / 180;
    if (esc_a < 1) { esc_a = 1; }
    while (esc_a > 1 && ui_text_width(ayuda, esc_a) > w - 2 * margen) { esc_a--; }
    int aw = ui_text_width(ayuda, esc_a);
    ui_text(px, w, h, (w - aw) / 2,
            h - AYUDA_ALTO(h) / 2 - ui_text_height(esc_a) / 2,
            ayuda, esc_a, UI_TEXTO_TENUE, 1);
}
