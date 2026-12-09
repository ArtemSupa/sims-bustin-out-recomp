#include "menu.h"
#include "font.h"

#include <stdio.h>
#include <string.h>

/* Geometria del panel. MENU_PANEL_W y _H dependen del tamanio de pantalla,
 * asi que son macros que usan las variables `w` y `h` del que dibuja. */
#define MENU_PANEL_X 6
#define MENU_PANEL_Y 4
#define MENU_PANEL_W (w - 2 * MENU_PANEL_X)
#define MENU_PANEL_H (h - 2 * MENU_PANEL_Y)
#define MENU_LINE_H  (FONT_H + 3)

/* Nombres cortos para el layout, que vive en menu.h. */
#define ROW_HOTKEY0    MENU_ROW_HOTKEY0
#define ROW_OPTIONS    MENU_ROW_OPTIONS
#define ROW_SCALE      MENU_ROW_SCALE
#define ROW_FULLSCREEN MENU_ROW_FULLSCREEN
#define ROW_SMOOTH     MENU_ROW_SMOOTH
#define ROW_SHOWFPS    MENU_ROW_SHOWFPS
#define ROW_TURBO      MENU_ROW_TURBO
#define ROW_AUDIO      MENU_ROW_AUDIO
#define ROW_VOLUME     MENU_ROW_VOLUME
#define ROW_LATENCY    MENU_ROW_LATENCY
#define ROW_CHEATS     MENU_ROW_CHEATS

/* Proveedor de cheats. Sin el, la seccion simplemente no existe. */
static const MenuCheats *g_cheats = NULL;

void menu_set_cheats(const MenuCheats *c) {
    g_cheats = (c && c->count) ? c : NULL;
}

static int cheat_rows(void) {
    return g_cheats ? g_cheats->count() : 0;
}

int menu_row_count(void) {
    return MENU_FIXED_ROWS + cheat_rows();
}

int menu_row_is_cheat(int row, int *out_index) {
    int n = cheat_rows();
    if (n <= 0 || row < ROW_CHEATS || row >= ROW_CHEATS + n) {
        return 0;
    }
    if (out_index) {
        *out_index = row - ROW_CHEATS;
    }
    return 1;
}

int menu_row_is_close(int row) {
    return row == menu_row_count() - 1;
}

int menu_row_is_key(int row) {
    return row >= 0 && row < ROW_OPTIONS;
}

/* Mantiene la fila seleccionada dentro de la ventana visible. Se desplaza
 * lo MINIMO necesario: saltar la lista entera cuando el cursor sale por un
 * borde hace perder la referencia de donde estaba uno. */
static void scroll_to_cursor(Menu *m) {
    if (m->row < m->top) {
        m->top = m->row;
    } else if (m->row >= m->top + MENU_VISIBLE_ROWS) {
        m->top = m->row - MENU_VISIBLE_ROWS + 1;
    }
    if (m->top > menu_row_count() - MENU_VISIBLE_ROWS) {
        m->top = menu_row_count() - MENU_VISIBLE_ROWS;
    }
    if (m->top < 0) {
        m->top = 0;
    }
}

void menu_init(Menu *m) {
    m->state = MENU_CLOSED;
    m->row = 0;
    m->top = 0;
    m->dirty = 0;
}

void menu_open(Menu *m) {
    m->state = MENU_OPEN;
    m->row = 0;
    m->top = 0;
}

void menu_close(Menu *m) {
    m->state = MENU_CLOSED;
}

int menu_is_open(const Menu *m) {
    return m->state != MENU_CLOSED;
}

int menu_row_needs_restart(int row) {
    /* El tamanio de ventana y la pantalla completa YA se aplican al
     * instante. Lo unico que todavia pide reiniciar es prender o apagar el
     * audio, porque hay que abrir o cerrar el dispositivo de la placa. */
    return row == ROW_AUDIO;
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
        m->row = (m->row + menu_row_count() - 1) % menu_row_count();
        scroll_to_cursor(m);
        break;
    case MENU_ACT_DOWN:
        m->row = (m->row + 1) % menu_row_count();
        scroll_to_cursor(m);
        break;
    case MENU_ACT_LEFT:
    case MENU_ACT_RIGHT: {
        int d = (a == MENU_ACT_RIGHT) ? 1 : -1;
        int changed = 0;
        switch (m->row) {
        case ROW_SCALE:      changed = bump(&c->scale, d, 1, 6); break;
        case ROW_FULLSCREEN: changed = bump(&c->fullscreen, d, 0, 1); break;
        case ROW_SMOOTH:     changed = bump(&c->smooth_scaling, d, 0, 1); break;
        case ROW_SHOWFPS:    changed = bump(&c->show_fps, d, 0, 1); break;
        case ROW_TURBO:      changed = bump(&c->turbo_speed, d, 2, 16); break;
        case ROW_AUDIO:      changed = bump(&c->audio_enabled, d, 0, 1); break;
        case ROW_VOLUME:     changed = bump(&c->audio_volume, d * 5, 0, 100); break;
        case ROW_LATENCY:    changed = bump(&c->audio_latency_ms, d * 5, 15, 500); break;
        default: {
            /* En una fila de cheat, izquierda/derecha lo prenden y apagan,
             * igual que ENTER. En una fila de tecla no hacen nada. */
            int ci;
            if (menu_row_is_cheat(m->row, &ci)) {
                int ahora = g_cheats->is_enabled(ci);
                int quiero = (d > 0) ? 1 : 0;
                if (ahora != quiero) {
                    g_cheats->set_enabled(ci, quiero);
                    changed = 1;
                }
            }
            break;
        }
        }
        if (changed) {
            m->dirty = 1;
        }
        break;
    }
    case MENU_ACT_ACCEPT:
        if (menu_row_is_close(m->row)) {
            m->state = MENU_CLOSED;
        } else if (menu_row_is_key(m->row)) {
            m->state = MENU_WAITING_KEY;
        } else {
            int ci;
            if (menu_row_is_cheat(m->row, &ci)) {
                g_cheats->set_enabled(ci, !g_cheats->is_enabled(ci));
                m->dirty = 1;
            }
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
    if (!menu_row_is_key(m->row)) {
        m->state = MENU_OPEN;
        return 0;
    }
    if (!key_name || !key_name[0]) {
        m->state = MENU_OPEN; /* cancelado */
        return 0;
    }
    /* Si esa tecla ya estaba asignada en otro lado, se le saca -- y se mira
     * en las DOS listas, botones y teclas del emulador. Una tecla que sea a
     * la vez "B" y "turbo" responde a las dos cosas a la vez, y eso jugando
     * es muy dificil de entender. */
    for (int i = 0; i < CFG_BUTTON_COUNT; i++) {
        if (!(menu_row_is_key(m->row) && m->row == i) &&
            strcmp(c->keys[i], key_name) == 0) {
            snprintf(c->keys[i], CFG_KEYNAME_MAX, "%s", "");
        }
    }
    for (int i = 0; i < CFG_HOTKEY_COUNT; i++) {
        if (m->row != ROW_HOTKEY0 + i && strcmp(c->hotkeys[i], key_name) == 0) {
            snprintf(c->hotkeys[i], CFG_KEYNAME_MAX, "%s", "");
        }
    }
    if (m->row < CFG_BUTTON_COUNT) {
        snprintf(c->keys[m->row], CFG_KEYNAME_MAX, "%s", key_name);
    } else {
        snprintf(c->hotkeys[m->row - ROW_HOTKEY0], CFG_KEYNAME_MAX, "%s", key_name);
    }
    m->dirty = 1;
    m->state = MENU_OPEN;
    return 1;
}

int menu_row_text(const Menu *m, const Config *c, int row,
                  char *out_label, int label_size,
                  char *out_value, int value_size) {
    if (row < 0 || row >= menu_row_count() || label_size <= 0 || value_size <= 0) {
        return 0;
    }
    out_value[0] = '\0';

    if (menu_row_is_close(row)) {
        snprintf(out_label, (size_t)label_size, "Volver al juego");
        return 1;
    }

    {
        int ci;
        if (menu_row_is_cheat(row, &ci)) {
            const char *n = g_cheats->name(ci);
            snprintf(out_label, (size_t)label_size, "%s", (n && n[0]) ? n : "(sin nombre)");
            snprintf(out_value, (size_t)value_size, "%s",
                     g_cheats->is_enabled(ci) ? "SI" : "no");
            return 1;
        }
    }

    if (menu_row_is_key(row)) {
        const char *asignada;
        if (row < CFG_BUTTON_COUNT) {
            snprintf(out_label, (size_t)label_size, "%s", config_button_label(row));
            asignada = c->keys[row];
        } else {
            snprintf(out_label, (size_t)label_size, "%s",
                     config_hotkey_label(row - ROW_HOTKEY0));
            asignada = c->hotkeys[row - ROW_HOTKEY0];
        }
        if (m->state == MENU_WAITING_KEY && m->row == row) {
            snprintf(out_value, (size_t)value_size, "<aprieta una tecla>");
        } else if (!asignada[0]) {
            snprintf(out_value, (size_t)value_size, "(sin asignar)");
        } else {
            snprintf(out_value, (size_t)value_size, "%s", asignada);
        }
        return 1;
    }

    switch (row) {
    case ROW_SCALE:
        snprintf(out_label, (size_t)label_size, "Tamanio de ventana");
        snprintf(out_value, (size_t)value_size, "%dx (%dx%d)",
                 c->scale, 240 * c->scale, 160 * c->scale);
        return 1;
    case ROW_FULLSCREEN:
        snprintf(out_label, (size_t)label_size, "Pantalla completa");
        snprintf(out_value, (size_t)value_size, "%s", c->fullscreen ? "si" : "no");
        return 1;
    case ROW_SMOOTH:
        snprintf(out_label, (size_t)label_size, "Escalado");
        snprintf(out_value, (size_t)value_size, "%s",
                 c->smooth_scaling ? "suave" : "nitido");
        return 1;
    case ROW_SHOWFPS:
        snprintf(out_label, (size_t)label_size, "Mostrar FPS");
        snprintf(out_value, (size_t)value_size, "%s", c->show_fps ? "si" : "no");
        return 1;
    case ROW_TURBO:
        snprintf(out_label, (size_t)label_size, "Velocidad del turbo");
        snprintf(out_value, (size_t)value_size, "%dx", c->turbo_speed);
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

    default:
        return 0;
    }
}

int menu_panel_inner_width(int w) {
    /* El panel menos sus margenes internos, menos el lugar que se reserva
     * a la derecha para la marca de desplazamiento. */
    return (w - 2 * MENU_PANEL_X) - 4 - 3 - FONT_W - 1;
}

const char *menu_hint(const Menu *m) {
    if (m->state == MENU_WAITING_KEY) {
        return "Aprieta la tecla para ese boton - ESC cancela";
    }
    if (menu_row_is_key(m->row)) {
        return "Flechas: moverse - ENTER: cambiar tecla - ESC: salir";
    }
    if (menu_row_is_close(m->row)) {
        return "ENTER: volver al juego - ESC: salir";
    }
    if (menu_row_is_cheat(m->row, NULL)) {
        return "ENTER o izq/der: prender o apagar - ESC: salir";
    }
    return "Arriba/abajo: moverse - izq/der: cambiar - ESC: salir";
}

/* ------------------------------------------------------------------ */
/* Dibujo                                                              */
/* ------------------------------------------------------------------ */
/* Esta aca y no en la capa de SDL por dos razones. Una: no necesita SDL
 * para nada -- escribe pixeles ARGB en un buffer plano. Dos, la que
 * importa: asi se puede RENDERIZAR EN UN TEST y mirar el resultado, en vez
 * de descubrir un menu ilegible apretando ESC en el juego. */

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

    int first = m->top;
    int last = first + MENU_VISIBLE_ROWS;
    if (last > menu_row_count()) { last = menu_row_count(); }
    for (int r = first; r < last; r++) {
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

    /* Marcas de que hay mas arriba o mas abajo. Van en la linea del titulo
     * y en la de ayuda, NO al lado de las filas: ahi chocaban con la
     * columna de valores (se veia "3X (720X480)>"). */
    int marca_x = MENU_PANEL_X + MENU_PANEL_W - 3 - FONT_W;
    int hint_y = MENU_PANEL_Y + MENU_PANEL_H - FONT_H - 3;
    if (first > 0) {
        draw_text(px, w, h, marca_x, MENU_PANEL_Y + 3, "[", 0xFFFFD040u);
    }
    if (last < menu_row_count()) {
        draw_text(px, w, h, marca_x, hint_y, "]", 0xFFFFD040u);
    }

    draw_text(px, w, h, x0, hint_y, menu_hint(m), 0xFF80C080u);
}

