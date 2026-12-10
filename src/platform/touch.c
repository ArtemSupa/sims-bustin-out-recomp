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

/* Igual, pero con el area sensible mas grande que la dibujada. */
static void zona_dpad(TouchLayout *l, int dx, int dy, int dw, int dh,
                      int solape_x, int solape_y, uint16_t keys) {
    if (l->n >= TOUCH_MAX_ZONAS) {
        return;
    }
    TouchZona *z = &l->zonas[l->n++];
    memset(z, 0, sizeof(*z));
    z->dx = dx; z->dy = dy; z->dw = dw; z->dh = dh;
    z->x = dx - solape_x; z->y = dy - solape_y;
    z->w = dw + 2 * solape_x; z->h = dh + 2 * solape_y;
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
    int sobre = (izq_w < FRANJA_MINIMA || der_w < FRANJA_MINIMA);
    out->sobre_el_juego = sobre;

    int zi_x, zi_w, zd_x, zd_w, zona_y, zona_h;
    if (!sobre) {
        zi_x = 0;          zi_w = izq_w;
        zd_x = juego_x + juego_w; zd_w = der_w;
        zona_y = 0;        zona_h = h;
    } else {
        /* No hay franjas: los controles van ENCIMA del juego, en la
         * mitad de abajo y a los costados, que es donde menos estorban
         * (el HUD de este juego vive abajo al centro). */
        int ancho = w / 3;
        if (ancho > 320) { ancho = 320; }
        zi_x = 0;      zi_w = ancho;
        zd_x = w - ancho; zd_w = ancho;
        zona_y = juego_y + juego_h / 2;
        zona_h = (juego_y + juego_h) - zona_y;
    }
    out->lado_izq_w = zi_w;
    out->lado_der_x = zd_x;

    /* ---------------- cruceta, franja izquierda ---------------- */
    /* Se arma con 4 rectangulos en cruz y 4 diagonales implicitas: un
     * toque en una esquina cae en los DOS rectangulos vecinos porque se
     * solapan a proposito, y asi se puede caminar en diagonal. Sin ese
     * solape hay que acertar la cruz exacta y el personaje se traba en
     * las esquinas, que es la queja numero uno de los controles
     * tactiles. */
    /* La cruceta entera mide 3 teclas de lado, asi que la tecla sale de
     * dividir el ancho disponible MENOS un margen. Sin el margen la
     * cruceta toca el borde de la pantalla y el brazo izquierdo queda
     * cortado -- paso en el primer render. */
    int margen_d = zi_w / 10;
    int tecla = (zi_w - 2 * margen_d) / 3;
    if (tecla > zona_h / 5) { tecla = zona_h / 5; }
    if (tecla < 8) { tecla = 8; }
    int dcx = zi_x + zi_w / 2;
    int dcy = zona_y + zona_h - zona_h / 4 - tecla / 2;
    if (!sobre) { dcy = zona_y + zona_h * 3 / 5; }

    /* El solape va solo en el eje PERPENDICULAR al brazo: asi las cuatro
     * esquinas quedan cubiertas por dos brazos (las diagonales) sin que
     * arriba y abajo lleguen a tocarse nunca. */
    int solape = tecla / 3;
    zona_dpad(out, dcx - tecla / 2, dcy - tecla * 3 / 2, tecla, tecla,
              solape, 0, TOUCH_UP);
    zona_dpad(out, dcx - tecla / 2, dcy + tecla / 2, tecla, tecla,
              solape, 0, TOUCH_DOWN);
    zona_dpad(out, dcx - tecla * 3 / 2, dcy - tecla / 2, tecla, tecla,
              0, solape, TOUCH_LEFT);
    zona_dpad(out, dcx + tecla / 2, dcy - tecla / 2, tecla, tecla,
              0, solape, TOUCH_RIGHT);
    /* El centro, que no manda ninguna tecla pero cierra la cruz
     * visualmente: sin el, los cuatro brazos se ven sueltos. */
    zona_rect(out, dcx - tecla / 2, dcy - tecla / 2, tecla, tecla, 0, "", 1);

    /* L arriba a la izquierda. */
    int hombro_r = tecla / 2;
    zona_circ(out, zi_x + zi_w / 2, zona_y + zona_h / 6, hombro_r,
              TOUCH_L, TOUCH_ACCION_NINGUNA, "L");

    /* ---------------- A / B, franja derecha ---------------- */
    int br = tecla * 2 / 3;
    int bcx = zd_x + zd_w / 2;
    int bcy = dcy;
    /* A arriba-derecha y B abajo-izquierda, como en el GBA real. */
    zona_circ(out, bcx + br * 3 / 5, bcy - br * 3 / 5, br,
              TOUCH_A, TOUCH_ACCION_NINGUNA, "A");
    zona_circ(out, bcx - br * 3 / 5, bcy + br * 3 / 5, br,
              TOUCH_B, TOUCH_ACCION_NINGUNA, "B");
    zona_circ(out, zd_x + zd_w / 2, zona_y + zona_h / 6, hombro_r,
              TOUCH_R, TOUCH_ACCION_NINGUNA, "R");

    /* ---------------- START / SELECT y atajos ---------------- */
    int pw = zd_w * 3 / 4;
    int ph = tecla / 2;
    if (ph < 16) { ph = 16; }
    int px_ = zd_x + (zd_w - pw) / 2;
    int py = zona_y + zona_h - ph * 5 / 2;
    zona_rect(out, px_, py, pw, ph, TOUCH_START, "START", 0);

    int sx = zi_x + (zi_w - pw) / 2;
    zona_rect(out, sx, py, pw, ph, TOUCH_SELECT, "SELECT", 0);

    /* MENU y TURBO arriba del todo, chicos y lejos de los botones de
     * juego: se usan poco y tocarlos sin querer en medio de una partida
     * es molesto. */
    int ar = hombro_r * 3 / 4;
    zona_circ(out, zi_x + ar + ar / 2, zona_y + ar + ar / 2, ar,
              0, TOUCH_ACCION_MENU, "MENU");
    zona_circ(out, zd_x + zd_w - ar - ar / 2, zona_y + ar + ar / 2, ar,
              0, TOUCH_ACCION_TURBO, "FF");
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
        int activa = (z->keys && (apretados & z->keys)) ||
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
