#ifndef RECOMP_CONFIG_H
#define RECOMP_CONFIG_H

/* Configuracion del juego, persistida en un archivo de texto.
 *
 * Esto NO depende de SDL a proposito, para que se pueda probar de verdad
 * (tests/platform/test_config.c). Las teclas se guardan por NOMBRE, no por
 * codigo: un archivo con `boton_a = Z` se entiende y se edita a mano, y uno
 * con `boton_a = 29` no. La traduccion nombre <-> codigo la hace la capa de
 * SDL, que es la que sabe de teclados.
 *
 * Criterio de robustez: un archivo de configuracion lo edita una persona, y
 * una persona se equivoca. Una clave desconocida, un valor fuera de rango o
 * una linea sin `=` se IGNORAN y el resto del archivo se sigue leyendo; el
 * campo afectado se queda con su valor por defecto. Nunca se rechaza el
 * archivo entero ni se aborta: perder la configuracion por un typo seria
 * peor que el typo.
 */

#define CFG_BUTTON_COUNT 10
#define CFG_KEYNAME_MAX  32

/* Orden de los botones. Coincide a proposito con el orden de las columnas
 * de los CSV de input (tools/trace/inputs/, SIMS_RECORD_INPUT y
 * BOOT_INPUT_CSV), para que no haya dos ordenes distintos dando vueltas. */
enum {
    CFG_BTN_UP = 0, CFG_BTN_DOWN, CFG_BTN_LEFT, CFG_BTN_RIGHT,
    CFG_BTN_A, CFG_BTN_B, CFG_BTN_L, CFG_BTN_R,
    CFG_BTN_SELECT, CFG_BTN_START
};

/* Teclas que NO son botones del GBA: acciones del emulador. Van aparte de
 * los botones a proposito, para que la lista de botones siga siendo
 * exactamente la del GBA y en el mismo orden que los CSV de input. */
#define CFG_HOTKEY_COUNT 6
enum {
    CFG_HK_MENU = 0,    /* abrir el menu */
    CFG_HK_TURBO,       /* mantener apretada para acelerar */
    CFG_HK_PAUSE,       /* pausar / reanudar */
    CFG_HK_SCREENSHOT,  /* guardar una captura */
    CFG_HK_RAMDUMP,     /* volcar la RAM, para buscar direcciones de cheat */
    CFG_HK_CHEATS       /* prender/apagar TODOS los cheats de una */
};

typedef struct {
    char keys[CFG_BUTTON_COUNT][CFG_KEYNAME_MAX];
    char hotkeys[CFG_HOTKEY_COUNT][CFG_KEYNAME_MAX];
    int  scale;             /* 1..6; tamanio de la ventana = 240x160 * scale */
    int  fullscreen;        /* 0 o 1 */
    int  smooth_scaling;    /* 0 = nitido (pixel), 1 = suavizado */
    int  show_fps;          /* 0 o 1; contador en pantalla */
    /* Controles tactiles en pantalla: 0 nunca, 1 siempre, 2 automatico.
     *
     * AUTOMATICO ES EL DEFECTO, y quiere decir "si el sistema dice que
     * hay una pantalla tactil". Sin esa distincion no hay un valor que
     * sirva para los dos lados: en un telefono sin controles la app
     * arranca y no responde a nada, y en una PC los botones se dibujan
     * encima del juego sin que nadie los pueda usar. Lo decide la capa
     * de SDL, que es la unica que sabe si hay tactil. */
    int  touch_controls;    /* 0 nunca, 1 siempre, 2 auto */
    int  turbo_speed;       /* 2..16; cuantas veces mas rapido con turbo */
    int  audio_enabled;     /* 0 o 1 */
    int  audio_latency_ms;  /* 15..500; colchon del anillo de audio */
    int  audio_volume;      /* 0..100 */
} Config;

/* Los valores por defecto son los que el juego venia usando hasta ahora,
 * para que estrenar la configuracion no cambie como se siente el juego. */
void config_defaults(Config *c);

/* Nombre legible del boton `i` ("A", "Start", "Arriba"...), para el menu y
 * para las claves del archivo. Devuelve NULL si `i` esta fuera de rango. */
const char *config_button_label(int i);

/* Idem para las teclas de accion del emulador. */
const char *config_hotkey_label(int i);

/* Carga `path` sobre `c`. `c` tiene que venir ya con los valores por
 * defecto (config_defaults): lo que el archivo no diga, o diga mal, queda
 * como estaba. Devuelve 1 si leyo un archivo, 0 si no existia (no es
 * error: es la primera vez), -1 si existia pero no se pudo abrir. */
int config_load(Config *c, const char *path);

/* Escribe `path`. Devuelve 1 si escribio, -1 si fallo. El archivo que sale
 * lleva comentarios: es la unica documentacion que el usuario va a tener a
 * mano. */
int config_save(const Config *c, const char *path);

#endif /* RECOMP_CONFIG_H */
