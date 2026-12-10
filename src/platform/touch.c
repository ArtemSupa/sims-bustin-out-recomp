#include "touch.h"

#include <string.h>

#include "ui_draw.h"

/* Franja minima a cada lado para que los controles entren comodos. Por
 * debajo de esto se pasa a dibujarlos encima del juego. Sale de la
 * cuenta real: una cruceta usable necesita ~3 veces el lado de una de
 * sus teclas, y una tecla por debajo de ~45 px de lienzo (que en un
 * telefono de 1080 de alto son ~90 px reales) se falla seguido. */
#define FRANJA_MINIMA 150

static void zona_rect(TouchLayout *l, int x, int y, int w, int h,
                      uint16_t keys, const char *etiqueta, int es_dpad) {
    if (l->n >= TOUCH_MAX_ZONAS) {
        return;
    }
    TouchZona *z = &l->zonas[l->n++];
    memset(z, 0, sizeof(*z));
    z->x = x; z->y = y; z->w = w; z->h = h;
    z->dx = x; z->dy = y; z->dw = w; z->dh = h;
    z->keys = keys;
    z->etiqueta = etiqueta;
    z->es_dpad = (uint8_t)es_dpad;
}

/* Una celda de la cruceta. El area SENSIBLE es el rectangulo completo;
 * la DIBUJADA se achica `inset` pixeles por lado.
 *
 * Los dos no coinciden en las esquinas a proposito: dibujarlas enteras
 * convertiria la cruz en un cuadrado, pero achicar tambien el area
 * sensible dejaria huecos muertos entre las celdas, justo donde el dedo
 * pasa al caminar en diagonal. */
static void zona_dpad_rect(TouchLayout *l, int x, int y, int w, int h,
                           int inset, uint16_t keys) {
    if (l->n >= TOUCH_MAX_ZONAS) {
        return;
    }
    TouchZona *z = &l->zonas[l->n++];
    memset(z, 0, sizeof(*z));
    z->x = x; z->y = y; z->w = w; z->h = h;
    z->dx = x + inset; z->dy = y + inset;
    z->dw = w - 2 * inset; z->dh = h - 2 * inset;
    z->keys = keys;
    z->etiqueta = "";
    z->es_dpad = 1;
}

static void zona_circ(TouchLayout *l, int cx, int cy, int r,
                      uint16_t keys, TouchAccion accion, const char *etiqueta) {
    if (l->n >= TOUCH_MAX_ZONAS) {
        return;
    }
    TouchZona *z = &l->zonas[l->n++];
    memset(z, 0, sizeof(*z));
    z->cx = cx; z->cy = cy; z->r = r;
    z->x = cx - r; z->y = cy - r; z->w = 2 * r; z->h = 2 * r;
    z->dx = z->x; z->dy = z->y; z->dw = z->w; z->dh = z->h;
    z->keys = keys;
    z->accion = accion;
    z->etiqueta = etiqueta;
    z->redonda = 1;
}

void touch_layout(int w, int h, int juego_x, int juego_y,
                  int juego_w, int juego_h, TouchLayout *out) {
    memset(out, 0, sizeof(*out));
    if (w <= 0 || h <= 0) {
        return;
    }

    int izq_w = juego_x;
    int der_w = w - (juego_x + juego_w);
    int abajo_h = h - (juego_y + juego_h);

    /* Tres disposiciones, en orden de preferencia. La primera que entre
     * gana, y las dos primeras NO tapan el juego.
     *
     *  1. FRANJAS LATERALES (telefono acostado). El GBA es 3:2 y un
     *     telefono casi 2:1, asi que sobran ~340 px a cada lado.
     *  2. FRANJA DE ABAJO (telefono parado). Ahi no sobra nada a los
     *     costados pero sobra muchisimo arriba y abajo: en vertical el
     *     juego ocupa un tercio de la altura. Lo pidio el usuario
     *     despues de ver la primera version, que no miraba esta franja y
     *     mandaba todo encima del juego.
     *  3. ENCIMA DEL JUEGO, semitransparente. Ultimo recurso para una
     *     pantalla donde no sobre nada (una tablet 4:3).
     *
     * `vertical` distingue la forma de la zona, no la del telefono: una
     * franja ALTA Y ANGOSTA (los costados) y una BAJA Y ANCHA (la de
     * abajo) necesitan repartir los botones distinto. */
    int zi_x, zi_w, zd_x, zd_w, zona_y, zona_h;
    int vertical;   /* 1 = franja alta y angosta */
    if (izq_w >= FRANJA_MINIMA && der_w >= FRANJA_MINIMA) {
        zi_x = 0;                 zi_w = izq_w;
        zd_x = juego_x + juego_w; zd_w = der_w;
        zona_y = 0;               zona_h = h;
        vertical = 1;
        out->sobre_el_juego = 0;
    } else if (abajo_h >= FRANJA_MINIMA) {
        zi_x = 0;      zi_w = w / 2;
        zd_x = w / 2;  zd_w = w - w / 2;
        zona_y = juego_y + juego_h;
        zona_h = abajo_h;
        vertical = 0;
        out->sobre_el_juego = 0;
    } else {
        int ancho = w / 3;
        if (ancho > 320) { ancho = 320; }
        zi_x = 0;         zi_w = ancho;
        zd_x = w - ancho; zd_w = ancho;
        zona_y = juego_y + juego_h / 2;
        zona_h = (juego_y + juego_h) - zona_y;
        vertical = 1;
        out->sobre_el_juego = 1;
    }
    out->lado_izq_w = zi_w;
    out->lado_der_x = zd_x;

    /* START y SELECT se reservan PRIMERO, y el resto de los botones se
     * reparte lo que queda. Hacerlo al reves fue el bug: la cruceta se
     * quedaba con toda la franja y despues SELECT se dibujaba encima.
     * Lo encontro el test del caso vertical. */
    int ph = zona_h / 7;
    if (ph < 14) { ph = 14; }
    int pw = (zi_w < zd_w ? zi_w : zd_w) * 3 / 4;
    int margen = zona_h / 20;
    if (margen < 4) { margen = 4; }

    int py;          /* donde va la fila de START/SELECT */
    int libre_y;     /* la sub-zona que queda para cruceta y botones */
    int libre_h;
    if (vertical) {
        /* Franja alta: START/SELECT abajo del todo, el resto arriba. */
        py = zona_y + zona_h - ph - margen;
        libre_y = zona_y;
        libre_h = py - margen - zona_y;
    } else {
        /* Franja baja: tambien abajo, pero queda poco arriba y hay que
         * contarlo bien. */
        py = zona_y + zona_h - ph - margen;
        libre_y = zona_y + margen;
        libre_h = py - margen - libre_y;
    }
    if (libre_h < 24) { libre_h = 24; }

    /* ---------------- cruceta, lado izquierdo ---------------- */
    /* La cruceta entera mide 3 teclas de lado. Sale de dividir lo que hay
     * MENOS un margen: sin el, toca el borde de la pantalla y el brazo
     * izquierdo queda cortado (paso en el primer render). */
    int tecla = (zi_w - 2 * (zi_w / 10)) / 3;
    if (tecla > libre_h / 3) { tecla = libre_h / 3; }
    if (tecla < 8) { tecla = 8; }
    int dcx = zi_x + zi_w / 2;
    int dcy = libre_y + libre_h - libre_h / 3;
    if (dcy + tecla * 3 / 2 > py - margen) {
        dcy = py - margen - tecla * 3 / 2;
    }

    /* Cruceta de 8 direcciones: una cuadricula de 3x3 donde las cuatro
     * esquinas mandan las DOS teclas de su diagonal.
     *
     * Antes las diagonales existian pero eran invisibles: salian de
     * agrandar el area sensible de cada brazo para que se solaparan en
     * las esquinas. Funcionaba, pero nadie puede adivinar que ese hueco
     * entre dos brazos camina en diagonal. El usuario pidio verlas, y
     * tiene razon: un control tactil tiene que mostrar donde tocar,
     * porque no hay relieve que lo diga.
     *
     * Con las esquinas como piezas propias ya no hace falta ningun
     * solape -- las nueve celdas se tocan sin huecos --, y eso ademas
     * saca una fuente de sorpresas: el area sensible y la dibujada
     * vuelven a coincidir en los brazos. Las esquinas se dibujan un poco
     * mas chicas que su area sensible (ver abajo) para que la cruz se
     * siga leyendo como una cruz y no como un cuadrado. */
    int esq_inset = tecla / 5;
    for (int fy = -1; fy <= 1; fy++) {
        for (int fx = -1; fx <= 1; fx++) {
            uint16_t k = 0;
            if (fy < 0) { k |= TOUCH_UP; }
            if (fy > 0) { k |= TOUCH_DOWN; }
            if (fx < 0) { k |= TOUCH_LEFT; }
            if (fx > 0) { k |= TOUCH_RIGHT; }
            int x = dcx - tecla / 2 + fx * tecla;
            int y = dcy - tecla / 2 + fy * tecla;
            int diagonal = (fx != 0 && fy != 0);
            int in = diagonal ? esq_inset : 0;
            zona_dpad_rect(out, x, y, tecla, tecla, in, k);
        }
    }

    /* ---------------- A / B, lado derecho ---------------- */
    /* 5/6 de la tecla de la cruceta y no 2/3: el usuario los pidio mas
     * grandes despues de probarlos en el telefono, y son los dos botones
     * que mas se usan. El tope de abajo evita que se salgan de la franja
     * cuando es angosta -- a mayor radio, mas lejos quedan del centro
     * tambien, porque la separacion se mide EN radios (ver abajo). */
    int br = tecla * 5 / 6;
    int mitad = zd_w / 2;
    while (br > 8 && br * 9 / 5 > mitad) {
        br--;
    }
    int bcx = zd_x + zd_w / 2;
    int bcy = dcy;
    /* A arriba-derecha y B abajo-izquierda, como en el GBA real.
     *
     * El desplazamiento es 4/5 del radio y no 3/5 por una razon que no
     * es estetica: con 3/5 los dos CIRCULOS SENSIBLES se solapan (la
     * distancia entre centros queda en 1,70 radios y hacen falta 2), y
     * un dedo apoyado entre los dos apretaria A y B A LA VEZ. Con 4/5 la
     * distancia es 2,26 radios y no se tocan. Lo encontro el test que
     * compara todas las zonas entre si. */
    zona_circ(out, bcx + br * 4 / 5, bcy - br * 4 / 5, br,
              TOUCH_A, TOUCH_ACCION_NINGUNA, "A");
    zona_circ(out, bcx - br * 4 / 5, bcy + br * 4 / 5, br,
              TOUCH_B, TOUCH_ACCION_NINGUNA, "B");

    /* ---------------- L, R, MENU y turbo ---------------- */
    /* Los cuatro chicos van JUNTOS y lejos de la cruceta y de A/B. Al
     * agrandar los botones (pedido del usuario) los que estaban cerca
     * empezaron a pisarse: en vertical L se metia dentro de la cruceta y
     * MENU dentro de L. Lo encontro el barrido del test, no el ojo.
     *
     * Si hay una franja libre ARRIBA del juego -- que es lo que pasa con
     * el telefono parado -- los cuatro van ahi, que es el lugar mas
     * lejos posible de donde caen los pulgares jugando. Si no la hay
     * (telefono acostado), van arriba de cada franja lateral, con MENU y
     * el turbo en el borde y los hombros debajo. */
    int hombro_r = tecla * 2 / 3;   /* antes tecla/2 */
    int ar = hombro_r;              /* antes hombro_r*3/4 */
    if (ar < 10) { ar = 10; }
    int sep = hombro_r + ar + margen;

    if (juego_y >= 3 * hombro_r) {
        int ay = juego_y / 2;
        zona_circ(out, ar + margen, ay, ar, 0, TOUCH_ACCION_MENU, "MENU");
        zona_circ(out, ar + margen + sep, ay, hombro_r,
                  TOUCH_L, TOUCH_ACCION_NINGUNA, "L");
        zona_circ(out, w - ar - margen, ay, ar, 0, TOUCH_ACCION_TURBO, "FF");
        zona_circ(out, w - ar - margen - sep, ay, hombro_r,
                  TOUCH_R, TOUCH_ACCION_NINGUNA, "R");
    } else {
        int ay = zona_y + ar + margen;
        int hy = ay + sep;
        zona_circ(out, zi_x + ar + margen, ay, ar,
                  0, TOUCH_ACCION_MENU, "MENU");
        zona_circ(out, zd_x + zd_w - ar - margen, ay, ar,
                  0, TOUCH_ACCION_TURBO, "FF");
        zona_circ(out, dcx, hy, hombro_r, TOUCH_L, TOUCH_ACCION_NINGUNA, "L");
        zona_circ(out, bcx, hy, hombro_r, TOUCH_R, TOUCH_ACCION_NINGUNA, "R");
    }

    /* ---------------- START / SELECT ---------------- */
    zona_rect(out, zd_x + (zd_w - pw) / 2, py, pw, ph, TOUCH_START, "START", 0);
    zona_rect(out, zi_x + (zi_w - pw) / 2, py, pw, ph, TOUCH_SELECT, "SELECT", 0);
}

/* ------------------------------------------------------------------ */
/* Acierto                                                             */
/* ------------------------------------------------------------------ */
static int zona_contiene(const TouchZona *z, int x, int y) {
    if (z->redonda) {
        int dx = x - z->cx;
        int dy = y - z->cy;
        return (dx * dx + dy * dy) <= (z->r * z->r);
    }
    return (x >= z->x && x < z->x + z->w && y >= z->y && y < z->y + z->h);
}

uint16_t touch_keys(const TouchLayout *l, const int *puntos, int n) {
    uint16_t m = 0;
    if (!l || !puntos) {
        return 0;
    }
    for (int p = 0; p < n; p++) {
        int x = puntos[2 * p];
        int y = puntos[2 * p + 1];
        for (int i = 0; i < l->n; i++) {
            if (l->zonas[i].keys && zona_contiene(&l->zonas[i], x, y)) {
                m |= l->zonas[i].keys;
            }
        }
    }
    return m;
}

TouchAccion touch_accion(const TouchLayout *l, const int *puntos, int n) {
    if (!l || !puntos) {
        return TOUCH_ACCION_NINGUNA;
    }
    for (int p = 0; p < n; p++) {
        int x = puntos[2 * p];
        int y = puntos[2 * p + 1];
        for (int i = 0; i < l->n; i++) {
            if (l->zonas[i].accion != TOUCH_ACCION_NINGUNA &&
                    zona_contiene(&l->zonas[i], x, y)) {
                return l->zonas[i].accion;
            }
        }
    }
    return TOUCH_ACCION_NINGUNA;
}

/* ------------------------------------------------------------------ */
/* Dibujo                                                              */
/* ------------------------------------------------------------------ */
/* 1 si (x,y) cae dentro del dibujo de ALGUNA pieza de la cruceta. */
static int en_la_cruz(const TouchLayout *l, int x, int y) {
    for (int i = 0; i < l->n; i++) {
        const TouchZona *z = &l->zonas[i];
        if (!z->es_dpad) { continue; }
        if (x >= z->dx && x < z->dx + z->dw &&
            y >= z->dy && y < z->dy + z->dh) {
            return 1;
        }
    }
    return 0;
}

/* Contorno de la cruceta COMO UNA SOLA PIEZA.
 *
 * Dibujar el borde de cada rectangulo por separado deja lineas en las
 * junturas y la cruz se ve como cinco botones pegados. Recorriendo el
 * perimetro de la union (un pixel que esta en la cruz y tiene un vecino
 * que no) sale el contorno de la silueta entera. */
static void contorno_cruz(uint32_t *px, int w, int h, const TouchLayout *l,
                          uint32_t color) {
    int x0 = w, y0 = h, x1 = 0, y1 = 0;
    for (int i = 0; i < l->n; i++) {
        const TouchZona *z = &l->zonas[i];
        if (!z->es_dpad) { continue; }
        if (z->dx < x0) { x0 = z->dx; }
        if (z->dy < y0) { y0 = z->dy; }
        if (z->dx + z->dw > x1) { x1 = z->dx + z->dw; }
        if (z->dy + z->dh > y1) { y1 = z->dy + z->dh; }
    }
    if (x0 >= x1) { return; }
    for (int y = y0 - 1; y <= y1; y++) {
        for (int x = x0 - 1; x <= x1; x++) {
            if (!en_la_cruz(l, x, y)) { continue; }
            if (en_la_cruz(l, x - 1, y) && en_la_cruz(l, x + 1, y) &&
                en_la_cruz(l, x, y - 1) && en_la_cruz(l, x, y + 1)) {
                continue;   /* interior */
            }
            ui_blend_px(px, w, h, x, y, color);
        }
    }
}

void touch_render(uint32_t *px, int w, int h, const TouchLayout *l,
                  uint16_t apretados, TouchAccion accion_activa) {
    if (!px || !l) {
        return;
    }
    /* Mas transparente cuando va encima del juego: ahi cada pixel que se
     * tapa es informacion que se pierde. En las franjas negras no tapa
     * nada y conviene que se vea bien. */
    uint32_t alfa_base = l->sobre_el_juego ? 0x70000000u : 0xC0000000u;

    for (int i = 0; i < l->n; i++) {
        const TouchZona *z = &l->zonas[i];
        /* Se resalta solo si estan TODAS las teclas de la celda, no
         * alguna. Con "alguna", apretar izquierda encendia tambien las
         * dos diagonales que la contienen, y la cruceta parecia tener
         * tres direcciones apretadas a la vez. */
        int activa = (z->keys && (apretados & z->keys) == z->keys) ||
                     (z->accion != TOUCH_ACCION_NINGUNA && z->accion == accion_activa);

        uint32_t relleno = activa ? UI_SEL_FONDO
                                  : (alfa_base | (UI_PANEL & 0x00FFFFFFu));
        uint32_t borde = activa ? UI_SEL_BORDE : UI_PANEL_BORDE;

        if (z->redonda) {
            ui_circle(px, w, h, z->cx, z->cy, z->r, relleno);
            ui_ring(px, w, h, z->cx, z->cy, z->r, 2, borde);
        } else if (z->es_dpad) {
            /* Se dibuja el rectangulo de DIBUJO, no el sensible: el
             * solape existe para acertar las diagonales, no para verse.
             * Sin esquinas redondeadas y sin borde entre piezas, para
             * que los cinco rectangulos se lean como UNA cruz y no como
             * cinco botones sueltos. */
            ui_fill_rect(px, w, h, z->dx, z->dy, z->dw, z->dh, relleno);
        } else {
            ui_round_rect(px, w, h, z->x, z->y, z->w, z->h, z->h / 2, relleno);
            ui_round_rect_border(px, w, h, z->x, z->y, z->w, z->h,
                                 z->h / 2, 2, borde);
        }

        if (z->etiqueta && z->etiqueta[0]) {
            /* La escala se elige por el tamanio del boton, no fija: el
             * mismo layout corre en una ventana de escritorio de 720x480
             * y en un telefono de 2340x1080, y una escala fija quedaria
             * ilegible en uno o desbordada en el otro. */
            int escala = z->h / 14;
            if (escala < 1) { escala = 1; }
            while (escala > 1 && ui_text_width(z->etiqueta, escala) > z->w - 8) {
                escala--;
            }
            int tw = ui_text_width(z->etiqueta, escala);
            int th = ui_text_height(escala);
            int cx = z->redonda ? z->cx : (z->x + z->w / 2);
            int cy = z->redonda ? z->cy : (z->y + z->h / 2);
            ui_text(px, w, h, cx - tw / 2, cy - th / 2, z->etiqueta, escala,
                    activa ? UI_TEXTO_SEL : UI_TEXTO, 0);
        }
    }

    contorno_cruz(px, w, h, l, UI_PANEL_BORDE);
}
