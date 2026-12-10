#include "ui_draw.h"

#include <string.h>

#include "font.h"

/* ------------------------------------------------------------------ */
/* Mezcla                                                              */
/* ------------------------------------------------------------------ */
void ui_blend_px(uint32_t *px, int w, int h, int x, int y, uint32_t color) {
    if (!px || x < 0 || y < 0 || x >= w || y >= h) {
        return;
    }
    uint32_t a = (color >> 24) & 0xFFu;
    if (a == 0u) {
        return;
    }
    uint32_t *dst = &px[(size_t)y * (size_t)w + (size_t)x];
    if (a == 255u) {
        *dst = color | 0xFF000000u;
        return;
    }
    uint32_t d = *dst;
    uint32_t inv = 255u - a;
    /* Por canal, redondeando: (src*a + dst*(255-a) + 127) / 255. El +127
     * importa -- sin el, una pila de capas semitransparentes se va
     * oscureciendo de a un nivel por capa y el panel termina mas oscuro
     * de lo pedido. */
    uint32_t r = ((((color >> 16) & 0xFFu) * a) + (((d >> 16) & 0xFFu) * inv) + 127u) / 255u;
    uint32_t g = ((((color >>  8) & 0xFFu) * a) + (((d >>  8) & 0xFFu) * inv) + 127u) / 255u;
    uint32_t b = ((((color      ) & 0xFFu) * a) + (((d      ) & 0xFFu) * inv) + 127u) / 255u;
    *dst = 0xFF000000u | (r << 16) | (g << 8) | b;
}

void ui_fill_rect(uint32_t *px, int w, int h, int x, int y, int rw, int rh,
                  uint32_t color) {
    for (int j = 0; j < rh; j++) {
        for (int i = 0; i < rw; i++) {
            ui_blend_px(px, w, h, x + i, y + j, color);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Esquinas redondeadas                                                */
/* ------------------------------------------------------------------ */
/* Cobertura de un pixel en una esquina redondeada, de 0 a 255.
 *
 * Se mide la distancia del centro del pixel al centro del arco y se
 * compara con el radio, suavizando en una banda de un pixel. Es
 * antialiasing barato pero alcanza: sin el, los bordes quedan escalonados
 * y en una pantalla de telefono, donde todo esto se escala otra vez, los
 * escalones se ven el doble. */
static uint32_t cobertura_esquina(int dx, int dy, int r) {
    /* dx,dy son la distancia al centro del arco, en pixeles enteros. Se
     * usa el centro del pixel (+0.5) trabajando en medios. */
    int ex = 2 * dx + 1;
    int ey = 2 * dy + 1;
    int d2 = ex * ex + ey * ey;          /* (2*dist)^2 */
    int r2 = (2 * r) * (2 * r);
    int borde = (2 * r - 2) * (2 * r - 2);
    if (d2 <= borde) {
        return 255u;
    }
    if (d2 >= r2) {
        return 0u;
    }
    /* Interpolacion lineal entre el borde interno y el externo. */
    return (uint32_t)(255 * (r2 - d2) / (r2 - borde));
}

static uint32_t con_alfa(uint32_t color, uint32_t cobertura) {
    uint32_t a = ((color >> 24) & 0xFFu) * cobertura / 255u;
    return (a << 24) | (color & 0x00FFFFFFu);
}

/* Cobertura (0..255) del pixel (i,j) dentro de un rectangulo
 * redondeado de rw x rh con radio r. Fuera da 0. */
static uint32_t cobertura_rrect(int i, int j, int rw, int rh, int r) {
    if (i < 0 || j < 0 || i >= rw || j >= rh) {
        return 0u;
    }
    if (r <= 0) {
        return 255u;
    }
    int dx = 0, dy = 0;
    int esq_x = 0, esq_y = 0;
    if (i < r)            { dx = r - 1 - i; esq_x = 1; }
    else if (i >= rw - r) { dx = i - (rw - r); esq_x = 1; }
    if (j < r)            { dy = r - 1 - j; esq_y = 1; }
    else if (j >= rh - r) { dy = j - (rh - r); esq_y = 1; }
    if (esq_x && esq_y) {
        return cobertura_esquina(dx, dy, r);
    }
    return 255u;
}

void ui_round_rect(uint32_t *px, int w, int h, int x, int y, int rw, int rh,
                   int r, uint32_t color) {
    if (rw <= 0 || rh <= 0) {
        return;
    }
    if (r > rw / 2) { r = rw / 2; }
    if (r > rh / 2) { r = rh / 2; }
    for (int j = 0; j < rh; j++) {
        for (int i = 0; i < rw; i++) {
            uint32_t cob = cobertura_rrect(i, j, rw, rh, r);
            if (cob) {
                ui_blend_px(px, w, h, x + i, y + j, con_alfa(color, cob));
            }
        }
    }
}

/* El contorno es la DIFERENCIA entre la cobertura del rectangulo de
 * afuera y la del de adentro.
 *
 * El primer intento lo hacia saltandose un rectangulo RECTO interior, y
 * eso deja marcas: en los extremos de una pastilla (r = alto/2) el corte
 * recto no sigue la curva, y quedan dos barritas verticales sueltas a
 * los costados. Solo se vieron renderizando los controles y mirandolos.
 * Restando coberturas el contorno sigue la curva en todo el perimetro. */
void ui_round_rect_border(uint32_t *px, int w, int h, int x, int y,
                          int rw, int rh, int r, int grosor, uint32_t color) {
    if (grosor <= 0 || rw <= 0 || rh <= 0) {
        return;
    }
    if (r > rw / 2) { r = rw / 2; }
    if (r > rh / 2) { r = rh / 2; }
    int irw = rw - 2 * grosor;
    int irh = rh - 2 * grosor;
    int ir = r - grosor;
    if (ir < 0) { ir = 0; }
    for (int j = 0; j < rh; j++) {
        for (int i = 0; i < rw; i++) {
            uint32_t fuera = cobertura_rrect(i, j, rw, rh, r);
            if (!fuera) { continue; }
            uint32_t dentro = (irw > 0 && irh > 0)
                              ? cobertura_rrect(i - grosor, j - grosor,
                                                irw, irh, ir)
                              : 0u;
            uint32_t cob = (fuera > dentro) ? (fuera - dentro) : 0u;
            if (cob) {
                ui_blend_px(px, w, h, x + i, y + j, con_alfa(color, cob));
            }
        }
    }
}

void ui_vgradient(uint32_t *px, int w, int h, int x, int y, int rw, int rh,
                  uint32_t arriba, uint32_t abajo) {
    if (rh <= 0) {
        return;
    }
    for (int j = 0; j < rh; j++) {
        uint32_t t = (rh == 1) ? 0u : (uint32_t)(255 * j / (rh - 1));
        uint32_t a = ((arriba >> 24) & 0xFFu) + ((((abajo >> 24) & 0xFFu) - ((arriba >> 24) & 0xFFu)) * t) / 255u;
        uint32_t r = ((arriba >> 16) & 0xFFu) + ((((abajo >> 16) & 0xFFu) - ((arriba >> 16) & 0xFFu)) * t) / 255u;
        uint32_t g = ((arriba >>  8) & 0xFFu) + ((((abajo >>  8) & 0xFFu) - ((arriba >>  8) & 0xFFu)) * t) / 255u;
        uint32_t b = ((arriba       ) & 0xFFu) + ((((abajo       ) & 0xFFu) - ((arriba       ) & 0xFFu)) * t) / 255u;
        uint32_t c = (a << 24) | (r << 16) | (g << 8) | b;
        for (int i = 0; i < rw; i++) {
            ui_blend_px(px, w, h, x + i, y + j, c);
        }
    }
}

/* Cobertura (0..255) de un pixel a distancia (i,j) del centro de un
 * circulo de radio r. */
static uint32_t cobertura_circ(int i, int j, int r) {
    if (r <= 0) {
        return 0u;
    }
    int d2 = (2 * i) * (2 * i) + (2 * j) * (2 * j);
    int r2 = (2 * r) * (2 * r);
    int borde = (2 * r - 2) * (2 * r - 2);
    if (d2 <= borde) { return 255u; }
    if (d2 >= r2)    { return 0u; }
    return (uint32_t)(255 * (r2 - d2) / (r2 - borde));
}

void ui_circle(uint32_t *px, int w, int h, int cx, int cy, int r,
               uint32_t color) {
    if (r <= 0) {
        return;
    }
    for (int j = -r; j <= r; j++) {
        for (int i = -r; i <= r; i++) {
            uint32_t cob = cobertura_circ(i, j, r);
            if (cob) {
                ui_blend_px(px, w, h, cx + i, cy + j, con_alfa(color, cob));
            }
        }
    }
}

void ui_ring(uint32_t *px, int w, int h, int cx, int cy, int r, int grosor,
             uint32_t color) {
    if (r <= 0 || grosor <= 0) {
        return;
    }
    int ri = r - grosor;
    for (int j = -r; j <= r; j++) {
        for (int i = -r; i <= r; i++) {
            uint32_t fuera = cobertura_circ(i, j, r);
            if (!fuera) { continue; }
            uint32_t dentro = (ri > 0) ? cobertura_circ(i, j, ri) : 0u;
            uint32_t cob = (fuera > dentro) ? (fuera - dentro) : 0u;
            if (cob) {
                ui_blend_px(px, w, h, cx + i, cy + j, con_alfa(color, cob));
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Texto                                                               */
/* ------------------------------------------------------------------ */
int ui_text_width(const char *texto, int escala) {
    if (!texto || escala < 1) {
        return 0;
    }
    int n = (int)strlen(texto);
    if (n == 0) {
        return 0;
    }
    return (n * FONT_ADVANCE - 1) * escala;
}

int ui_text_height(int escala) {
    return (escala < 1) ? 0 : FONT_H * escala;
}

int ui_text(uint32_t *px, int w, int h, int x, int y, const char *texto,
            int escala, uint32_t color, int outline) {
    if (!px || !texto || escala < 1) {
        return 0;
    }
    /* El contorno se dibuja en una pasada COMPLETA antes del texto, no
     * glifo por glifo. Si se hiciera por glifo, el contorno del siguiente
     * caracter pisaria el relleno del anterior donde se tocan, y a escala
     * grande eso se ve como mordiscos en las letras. */
    if (outline) {
        for (const char *p = texto; *p; p++) {
            int gx = x + (int)(p - texto) * FONT_ADVANCE * escala;
            const uint8_t *filas = font_glyph(*p);
            for (int ry = 0; ry < FONT_H; ry++) {
                for (int rx = 0; rx < FONT_W; rx++) {
                    if (!(filas[ry] & (1u << (FONT_W - 1 - rx)))) { continue; }
                    ui_fill_rect(px, w, h,
                                 gx + rx * escala - escala,
                                 y + ry * escala - escala,
                                 escala * 3, escala * 3, 0xFF000000u);
                }
            }
        }
    }
    for (const char *p = texto; *p; p++) {
        int gx = x + (int)(p - texto) * FONT_ADVANCE * escala;
        const uint8_t *filas = font_glyph(*p);
        for (int ry = 0; ry < FONT_H; ry++) {
            for (int rx = 0; rx < FONT_W; rx++) {
                if (!(filas[ry] & (1u << (FONT_W - 1 - rx)))) { continue; }
                ui_fill_rect(px, w, h, gx + rx * escala, y + ry * escala,
                             escala, escala, color);
            }
        }
    }
    return ui_text_width(texto, escala);
}
