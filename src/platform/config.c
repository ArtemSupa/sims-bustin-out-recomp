#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Clave en el archivo y etiqueta para el menu, en el orden del enum. */
static const struct {
    const char *key;
    const char *label;
} BUTTONS[CFG_BUTTON_COUNT] = {
    { "boton_arriba",  "Arriba" },
    { "boton_abajo",   "Abajo"  },
    { "boton_izq",     "Izquierda" },
    { "boton_der",     "Derecha" },
    { "boton_a",       "A" },
    { "boton_b",       "B" },
    { "boton_l",       "L" },
    { "boton_r",       "R" },
    { "boton_select",  "Select" },
    { "boton_start",   "Start" },
};

static const struct {
    const char *key;
    const char *label;
} HOTKEYS[CFG_HOTKEY_COUNT] = {
    { "tecla_menu",     "Abrir el menu" },
    { "tecla_turbo",    "Turbo (mantener)" },
    { "tecla_pausa",    "Pausa" },
    { "tecla_captura",  "Captura de pantalla" },
    { "tecla_volcado",  "Volcar RAM (cheats)" },
    { "tecla_cheats",   "Prender/apagar cheats" },
};

/* Por defecto: Escape para el menu (ademas, Escape SIEMPRE abre el menu
 * aunque se reasigne, para no quedarse sin salida), Tab para turbo como en
 * casi todos los emuladores, P de pausa y F12 de captura. */
static const char *DEFAULT_HOTKEYS[CFG_HOTKEY_COUNT] = {
    "Escape", "Tab", "P", "F12", "F11", "F9",
};

/* Teclas por defecto: las que el juego venia usando desde el primer build
 * jugable. Son nombres de SDL (SDL_GetScancodeName). */
static const char *DEFAULT_KEYS[CFG_BUTTON_COUNT] = {
    "Up", "Down", "Left", "Right",
    "Z", "X", "A", "S",
    "Backspace", "Return",
};

void config_defaults(Config *c) {
    memset(c, 0, sizeof(*c));
    for (int i = 0; i < CFG_BUTTON_COUNT; i++) {
        snprintf(c->keys[i], CFG_KEYNAME_MAX, "%s", DEFAULT_KEYS[i]);
    }
    for (int i = 0; i < CFG_HOTKEY_COUNT; i++) {
        snprintf(c->hotkeys[i], CFG_KEYNAME_MAX, "%s", DEFAULT_HOTKEYS[i]);
    }
    c->scale = 3;
    c->fullscreen = 0;
    c->smooth_scaling = 0;  /* nitido: es un juego de pixeles */
    c->show_fps = 0;
    c->touch_controls = 2;   /* automatico */
    c->turbo_speed = 4;
    c->audio_enabled = 1;
    c->audio_latency_ms = 60;
    c->audio_volume = 100;
}

const char *config_hotkey_label(int i) {
    if (i < 0 || i >= CFG_HOTKEY_COUNT) {
        return NULL;
    }
    return HOTKEYS[i].label;
}

const char *config_button_label(int i) {
    if (i < 0 || i >= CFG_BUTTON_COUNT) {
        return NULL;
    }
    return BUTTONS[i].label;
}

static void trim(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\r' || s[n - 1] == '\n')) {
        s[--n] = '\0';
    }
    size_t lead = 0;
    while (s[lead] == ' ' || s[lead] == '\t') {
        lead++;
    }
    if (lead > 0) {
        memmove(s, s + lead, n - lead + 1);
    }
}

/* Entero dentro de rango, o `fallback` si el texto no es un entero limpio o
 * se sale. No se recorta al rango a proposito: un `scale = 99` es mas
 * probable que sea un error de tipeo que un pedido de ventana gigante, y
 * dejarlo en el valor por defecto es mas facil de entender que verlo
 * convertido en otro numero. */
static int parse_int_range(const char *text, int lo, int hi, int fallback) {
    char *end = NULL;
    long v = strtol(text, &end, 10);
    if (end == text) {
        return fallback;
    }
    while (*end == ' ' || *end == '\t') {
        end++;
    }
    if (*end != '\0') {
        return fallback;
    }
    if (v < lo || v > hi) {
        return fallback;
    }
    return (int)v;
}

int config_load(Config *c, const char *path) {
    if (!path || !path[0]) {
        return 0;
    }
    FILE *f = fopen(path, "r");
    if (!f) {
        return 0; /* primera vez: no es un error */
    }
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        /* Comentarios: '#' o ';' al principio de la linea (ya sin espacios). */
        trim(line);
        if (line[0] == '\0' || line[0] == '#' || line[0] == ';') {
            continue;
        }
        char *eq = strchr(line, '=');
        if (!eq) {
            continue; /* linea sin '=': se ignora */
        }
        *eq = '\0';
        char *key = line;
        char *val = eq + 1;
        trim(key);
        trim(val);
        if (key[0] == '\0' || val[0] == '\0') {
            continue;
        }

        int matched = 0;
        for (int i = 0; i < CFG_BUTTON_COUNT; i++) {
            if (strcmp(key, BUTTONS[i].key) == 0) {
                snprintf(c->keys[i], CFG_KEYNAME_MAX, "%s", val);
                matched = 1;
                break;
            }
        }
        for (int i = 0; i < CFG_HOTKEY_COUNT && !matched; i++) {
            if (strcmp(key, HOTKEYS[i].key) == 0) {
                snprintf(c->hotkeys[i], CFG_KEYNAME_MAX, "%s", val);
                matched = 1;
            }
        }
        if (matched) {
            continue;
        }
        if (strcmp(key, "escala") == 0) {
            c->scale = parse_int_range(val, 1, 6, c->scale);
        } else if (strcmp(key, "audio") == 0) {
            c->audio_enabled = parse_int_range(val, 0, 1, c->audio_enabled);
        } else if (strcmp(key, "audio_latencia_ms") == 0) {
            c->audio_latency_ms = parse_int_range(val, 15, 500, c->audio_latency_ms);
        } else if (strcmp(key, "audio_volumen") == 0) {
            c->audio_volume = parse_int_range(val, 0, 100, c->audio_volume);
        } else if (strcmp(key, "pantalla_completa") == 0) {
            c->fullscreen = parse_int_range(val, 0, 1, c->fullscreen);
        } else if (strcmp(key, "escalado_suave") == 0) {
            c->smooth_scaling = parse_int_range(val, 0, 1, c->smooth_scaling);
        } else if (strcmp(key, "mostrar_fps") == 0) {
            c->show_fps = parse_int_range(val, 0, 1, c->show_fps);
        } else if (strcmp(key, "controles_tactiles") == 0) {
            c->touch_controls = parse_int_range(val, 0, 2, c->touch_controls);
        } else if (strcmp(key, "turbo_velocidad") == 0) {
            c->turbo_speed = parse_int_range(val, 2, 16, c->turbo_speed);
        }
        /* Clave desconocida: se ignora en silencio. Puede ser de una version
         * mas nueva, y borrarla seria peor. */
    }
    int bad = ferror(f) != 0;
    fclose(f);
    return bad ? -1 : 1;
}

int config_save(const Config *c, const char *path) {
    if (!path || !path[0]) {
        return -1;
    }
    FILE *f = fopen(path, "w");
    if (!f) {
        return -1;
    }
    fprintf(f, "# Configuracion de The Sims: Bustin' Out (recomp).\n");
    fprintf(f, "#\n");
    fprintf(f, "# Se puede editar a mano. El juego lo reescribe cuando se\n");
    fprintf(f, "# cambia algo desde su menu (Esc durante el juego), asi que\n");
    fprintf(f, "# los comentarios propios que se agreguen aca se pierden.\n");
    fprintf(f, "#\n");
    fprintf(f, "# Los nombres de tecla son los de SDL: Z, X, Space, Return,\n");
    fprintf(f, "# Left Shift, Keypad 0, etc. Un nombre que SDL no reconozca\n");
    fprintf(f, "# deja ese boton sin asignar.\n");
    fprintf(f, "\n");
    for (int i = 0; i < CFG_BUTTON_COUNT; i++) {
        fprintf(f, "%-17s = %s\n", BUTTONS[i].key, c->keys[i]);
    }
    fprintf(f, "\n");
    fprintf(f, "# Teclas del emulador (no son botones del juego).\n");
    fprintf(f, "# Escape SIEMPRE abre el menu, aunque se reasigne: asi\n");
    fprintf(f, "# nunca se queda uno sin forma de entrar.\n");
    for (int i = 0; i < CFG_HOTKEY_COUNT; i++) {
        fprintf(f, "%-17s = %s\n", HOTKEYS[i].key, c->hotkeys[i]);
    }
    fprintf(f, "\n");
    fprintf(f, "# Tamanio de la ventana: 240x160 multiplicado por esto (1 a 6).\n");
    fprintf(f, "escala            = %d\n", c->scale);
    fprintf(f, "# 1 = pantalla completa.\n");
    fprintf(f, "pantalla_completa = %d\n", c->fullscreen);
    fprintf(f, "# 0 = pixeles nitidos, 1 = suavizado al agrandar.\n");
    fprintf(f, "escalado_suave    = %d\n", c->smooth_scaling);
    fprintf(f, "# 1 = muestra los cuadros por segundo en pantalla.\n");
    fprintf(f, "mostrar_fps       = %d\n", c->show_fps);
    fprintf(f, "# Controles tactiles en pantalla: 0 nunca, 1 siempre,\n"
               "# 2 automatico (solo si hay pantalla tactil).\n");
    fprintf(f, "controles_tactiles = %d\n", c->touch_controls);
    fprintf(f, "# Cuantas veces mas rapido corre con la tecla de turbo (2 a 16).\n");
    fprintf(f, "turbo_velocidad   = %d\n", c->turbo_speed);
    fprintf(f, "\n");
    fprintf(f, "# audio: 1 prendido, 0 apagado.\n");
    fprintf(f, "audio             = %d\n", c->audio_enabled);
    fprintf(f, "# Volumen, 0 a 100.\n");
    fprintf(f, "audio_volumen     = %d\n", c->audio_volume);
    fprintf(f, "# Colchon de audio en milisegundos (15 a 500). Mas alto\n");
    fprintf(f, "# aguanta mejor un sistema cargado; mas bajo responde antes.\n");
    fprintf(f, "audio_latencia_ms = %d\n", c->audio_latency_ms);

    int bad = (fflush(f) != 0);
    if (fclose(f) != 0) {
        bad = 1;
    }
    return bad ? -1 : 1;
}
