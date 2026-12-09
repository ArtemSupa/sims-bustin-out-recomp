#include "menu.h"
#include "font.h"

#include <stdio.h>
#include <string.h>

/* Las 5 filas que vienen despues de los 10 botones. */
#define ROW_SCALE    (CFG_BUTTON_COUNT + 0)
#define ROW_AUDIO    (CFG_BUTTON_COUNT + 1)
#define ROW_VOLUME   (CFG_BUTTON_COUNT + 2)
#define ROW_LATENCY  (CFG_BUTTON_COUNT + 3)
#define ROW_CLOSE    (CFG_BUTTON_COUNT + 4)

void menu_init(Menu *m) {
    m->state = MENU_CLOSED;
    m->row = 0;
    m->dirty = 0;
}

void menu_open(Menu *m) {
    m->state = MENU_OPEN;
    m->row = 0;
}

void menu_close(Menu *m) {
    m->state = MENU_CLOSED;
}

int menu_is_open(const Menu *m) {
    return m->state != MENU_CLOSED;
}

int menu_row_needs_restart(int row) {
    return row == ROW_SCALE || row == ROW_AUDIO;
}

/* Suma `delta` a `*v` dentro de [lo,hi] SIN dar la vuelta. Para estos
 * valores envolver es molesto: pasar de volumen 100 a 0 de un flechazo es
 * un sobresalto, no una comodidad. */
static int bump(int *v, int delta, int lo, int hi) {
    int nv = *v + delta;
    if (nv < lo) { nv = lo; }
    if (nv > hi) { nv = hi; }
    if (nv == *v) {
        return 0;
    }
    *v = nv;
    return 1;
}

int menu_handle(Menu *m, Config *c, MenuAction a) {
    if (m->state == MENU_CLOSED) {
        return 0;
    }

    if (m->state == MENU_WAITING_KEY) {
        /* Esperando una tecla: lo unico que se atiende aca es cancelar. La
         * tecla en si llega por menu_assign_key(), porque cualquier tecla
         * vale y no se puede expresar como MenuAction. */
        if (a == MENU_ACT_CANCEL) {
            m->state = MENU_OPEN;
        }
        return 1;
    }

    switch (a) {
    case MENU_ACT_UP:
        m->row = (m->row + MENU_ROW_COUNT - 1) % MENU_ROW_COUNT;
        break;
    case MENU_ACT_DOWN:
        m->row = (m->row + 1) % MENU_ROW_COUNT;
        break;
    case MENU_ACT_LEFT:
    case MENU_ACT_RIGHT: {
        int d = (a == MENU_ACT_RIGHT) ? 1 : -1;
        int changed = 0;
        switch (m->row) {
        case ROW_SCALE:   changed = bump(&c->scale, d, 1, 6); break;
        case ROW_AUDIO:   changed = bump(&c->audio_enabled, d, 0, 1); break;
        case ROW_VOLUME:  changed = bump(&c->audio_volume, d * 5, 0, 100); break;
        case ROW_LATENCY: changed = bump(&c->audio_latency_ms, d * 5, 15, 500); break;
        default: break; /* en una fila de boton, izq/der no hacen nada */
        }
        if (changed) {
            m->dirty = 1;
        }
        break;
    }
    case MENU_ACT_ACCEPT:
        if (m->row == ROW_CLOSE) {
            m->state = MENU_CLOSED;
        } else if (m->row < CFG_BUTTON_COUNT) {
            m->state = MENU_WAITING_KEY;
        }
        break;
    case MENU_ACT_CANCEL:
        m->state = MENU_CLOSED;
        break;
    }
    return 1;
}

int menu_assign_key(Menu *m, Config *c, const char *key_name) {
    if (m->state != MENU_WAITING_KEY) {
        return 0;
    }
    if (m->row < 0 || m->row >= CFG_BUTTON_COUNT) {
        m->state = MENU_OPEN;
        return 0;
    }
    if (!key_name || !key_name[0]) {
        m->state = MENU_OPEN; /* cancelado */
        return 0;
    }
    /* Si esa tecla ya estaba en otro boton, se le saca: dos botones con la
     * misma tecla hace que el juego responda a las dos cosas a la vez y es
     * muy confuso de diagnosticar jugando. */
    for (int i = 0; i < CFG_BUTTON_COUNT; i++) {
        if (i != m->row && strcmp(c->keys[i], key_name) == 0) {
            snprintf(c->keys[i], CFG_KEYNAME_MAX, "%s", "");
        }
    }
    snprintf(c->keys[m->row], CFG_KEYNAME_MAX, "%s", key_name);
    m->dirty = 1;
    m->state = MENU_OPEN;
    return 1;
}

int menu_row_text(const Menu *m, const Config *c, int row,
                  char *out_label, int label_size,
                  char *out_value, int value_size) {
    if (row < 0 || row >= MENU_ROW_COUNT || label_size <= 0 || value_size <= 0) {
        return 0;
    }
    out_value[0] = '\0';

    if (row < CFG_BUTTON_COUNT) {
        snprintf(out_label, (size_t)label_size, "%s", config_button_label(row));
        if (m->state == MENU_WAITING_KEY && m->row == row) {
            snprintf(out_value, (size_t)value_size, "<aprieta una tecla>");
        } else if (!c->keys[row][0]) {
            snprintf(out_value, (size_t)value_size, "(sin asignar)");
        } else {
            snprintf(out_value, (size_t)value_size, "%s", c->keys[row]);
        }
        return 1;
    }

    switch (row) {
    case ROW_SCALE:
        snprintf(out_label, (size_t)label_size, "Tamanio de ventana");
        snprintf(out_value, (size_t)value_size, "%dx (%dx%d)",
                 c->scale, 240 * c->scale, 160 * c->scale);
        return 1;
    case ROW_AUDIO:
        snprintf(out_label, (size_t)label_size, "Audio");
        snprintf(out_value, (size_t)value_size, "%s",
                 c->audio_enabled ? "prendido" : "apagado");
        return 1;
    case ROW_VOLUME:
        snprintf(out_label, (size_t)label_size, "Volumen");
        snprintf(out_value, (size_t)value_size, "%d%%", c->audio_volume);
        return 1;
    case ROW_LATENCY:
        snprintf(out_label, (size_t)label_size, "Colchon de audio");
        snprintf(out_value, (size_t)value_size, "%d ms", c->audio_latency_ms);
        return 1;
    case ROW_CLOSE:
        snprintf(out_label, (size_t)label_size, "Volver al juego");
        return 1;
    default:
        return 0;
    }
}

const char *menu_hint(const Menu *m) {
    if (m->state == MENU_WAITING_KEY) {
        return "Aprieta la tecla para ese boton - ESC cancela";
    }
    if (m->row < CFG_BUTTON_COUNT) {
        return "Flechas: moverse - ENTER: cambiar tecla - ESC: salir";
    }
    if (m->row == MENU_ROW_COUNT - 1) {
        return "ENTER: volver al juego - ESC: salir";
    }
    return "Flechas arriba/abajo: moverse - izq/der: cambiar - ESC: salir";
}

/* ------------------------------------------------------------------ */
/* Dibujo                                                              */
/* ------------------------------------------------------------------ */
/* Esta aca y no en la capa de SDL por dos razones. Una: no necesita SDL
 * para nada -- escribe pixeles ARGB en un buffer plano. Dos, la que
 * importa: asi se puede RENDERIZAR EN UN TEST y mirar el resultado, en vez
 * de descubrir un menu ilegible apretando ESC en el juego. */
#define MENU_PANEL_X 6
#define MENU_PANEL_Y 4
#define MENU_PANEL_W (w - 2 * MENU_PANEL_X)
#define MENU_PANEL_H (h - 2 * MENU_PANEL_Y)
#define MENU_LINE_H  (FONT_H + 3)

/* Oscurece el juego sin taparlo del todo: deja ver que la partida sigue
 * ahi, detenida. */
static uint32_t menu_dim(uint32_t rgb) {
    uint32_t r = ((rgb >> 16) & 0xFFu) / 4u;
    uint32_t g = ((rgb >> 8) & 0xFFu) / 4u;
    uint32_t b = (rgb & 0xFFu) / 4u;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static void draw_text(uint32_t *px, int w, int h, int x, int y,
                      const char *text, uint32_t color) {
    for (const char *p = text; *p; p++, x += FONT_ADVANCE) {
        const uint8_t *rows = font_glyph(*p);
        for (int ry = 0; ry < FONT_H; ry++) {
            int sy = y + ry;
            if (sy < 0 || sy >= h) { continue; }
            for (int rx = 0; rx < FONT_W; rx++) {
                if (!(rows[ry] & (1u << (FONT_W - 1 - rx)))) { continue; }
                int sx = x + rx;
                if (sx < 0 || sx >= w) { continue; }
                px[sy * w + sx] = color;
            }
        }
    }
}

void menu_render(const Menu *m, const Config *c, uint32_t *px, int w, int h) {
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            px[y * w + x] = menu_dim(px[y * w + x]);
        }
    }
    /* Marco del panel. */
    for (int x = MENU_PANEL_X; x < MENU_PANEL_X + MENU_PANEL_W; x++) {
        px[MENU_PANEL_Y * w + x] = 0xFF4080C0u;
        px[(MENU_PANEL_Y + MENU_PANEL_H - 1) * w + x] = 0xFF4080C0u;
    }
    for (int y = MENU_PANEL_Y; y < MENU_PANEL_Y + MENU_PANEL_H; y++) {
        px[y * w + MENU_PANEL_X] = 0xFF4080C0u;
        px[y * w + MENU_PANEL_X + MENU_PANEL_W - 1] = 0xFF4080C0u;
    }

    int x0 = MENU_PANEL_X + 4;
    int y = MENU_PANEL_Y + 3;
    draw_text(px, w, h, x0, y, "CONFIGURACION", 0xFFFFD040u);
    y += MENU_LINE_H + 1;

    for (int r = 0; r < MENU_ROW_COUNT; r++) {
        char label[48], value[48];
        if (!menu_row_text(m, c, r, label, sizeof(label),
                           value, sizeof(value))) {
            continue;
        }
        int seleccionada = (r == m->row);
        uint32_t color = seleccionada ? 0xFFFFFFFFu : 0xFFA0A0A0u;
        if (seleccionada) {
            draw_text(px, w, h, x0, y, ">", 0xFFFFD040u);
        }
        draw_text(px, w, h, x0 + 2 * FONT_ADVANCE, y, label, color);
        if (value[0]) {
            /* Alineado a la derecha del panel. */
            int vx = MENU_PANEL_X + MENU_PANEL_W - 4 - font_text_width(value);
            draw_text(px, w, h, vx, y, value, color);
        }
        y += MENU_LINE_H;
    }

    const char *hint = menu_hint(m);
    draw_text(px, w, h, x0, MENU_PANEL_Y + MENU_PANEL_H - FONT_H - 3, hint,
                   0xFF80C080u);
}

