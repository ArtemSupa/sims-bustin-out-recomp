#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "sdl_platform.h"
#include "bg_render.h" /* GBA_SCREEN_WIDTH/HEIGHT */
#include "compositor.h"
#include "input.h"
#include "audio.h"
#include "audio_ring.h"
#include "bus.h"
#include "save.h"
#include "cheat.h"
#include "mod.h"
#include "config.h"
#include "menu.h"
#include "font.h"

/* Escala real del reloj del GBA (GBATEK): 16.78 MHz / 280896 ciclos
 * por frame = 59.7275 Hz -- de ahi el periodo real en milisegundos. */
#define GBA_FRAME_MS (1000.0 / 59.7275)

static SDL_Window *g_window = NULL;
static SDL_Renderer *g_renderer = NULL;
static SDL_Texture *g_texture = NULL;
static uint64_t g_perf_freq = 0;
static uint64_t g_next_frame_perf = 0;

/* ------------------------------------------------------------------ */
/* Configuracion (sims_config.ini)                                     */
/* ------------------------------------------------------------------ */
/* La logica de leer/escribir vive en src/platform/config.c, sin SDL, para
 * que se pueda probar. Aca solo se decide DONDE esta el archivo y se
 * traducen los nombres de tecla a codigos de SDL.
 *
 * Precedencia: las variables de entorno `SIMS_*` MANDAN sobre el archivo.
 * El archivo es la preferencia del usuario; las variables son el override
 * puntual para depurar (y varias ya existian antes que el archivo). Si
 * alguna esta puesta, la del archivo se ignora para ese campo. */
static Config g_cfg;
static char g_cfg_path[1024];

/* Directorio donde viven los archivos del jugador (configuracion, cheats).
 * Se deriva de la ruta de la ROM, igual que el .sav.
 *
 * POR QUE NO EL DIRECTORIO ACTUAL, que es lo que se hacia antes: dependia
 * de COMO se lanzara el juego. Abriendo con el .bat (que hace cd a la raiz
 * del repo) se leia un archivo, y con doble clic al .exe se leia otro, en
 * build/. El usuario configuro sus botones, cerro, volvio a abrir y estaban
 * los de fabrica -- y no era un bug de guardado, eran dos archivos
 * distintos (2026-12-08).
 *
 * Derivarlo de la ROM lo hace deterministico: la ROM esta donde esta, no
 * importa desde donde se lance. Y de paso los tres archivos del jugador
 * (.sav, configuracion y cheats) quedan juntos. */
static char g_data_dir[1024];

static SDL_Scancode g_binding[CFG_BUTTON_COUNT];
static SDL_Scancode g_hotkey[CFG_HOTKEY_COUNT];
static Menu g_menu;

/* Estado de las acciones del emulador. */
static int g_paused = 0;
static int g_turbo = 0;
static int g_shot_count = 0;

/* Mismo orden que el enum de config.h, traducido a las mascaras del
 * runtime. */
static const uint16_t BUTTON_MASKS[CFG_BUTTON_COUNT] = {
    KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
    KEY_A, KEY_B, KEY_L, KEY_R,
    KEY_SELECT, KEY_START,
};

static void config_apply_bindings(void) {
    for (int i = 0; i < CFG_BUTTON_COUNT; i++) {
        SDL_Scancode sc = SDL_GetScancodeFromName(g_cfg.keys[i]);
        if (sc == SDL_SCANCODE_UNKNOWN && g_cfg.keys[i][0]) {
            fprintf(stderr, "config: SDL no reconoce la tecla \"%s\" para %s"
                            " -- ese boton queda sin asignar\n",
                    g_cfg.keys[i], config_button_label(i));
        }
        g_binding[i] = sc;
    }
    for (int i = 0; i < CFG_HOTKEY_COUNT; i++) {
        g_hotkey[i] = SDL_GetScancodeFromName(g_cfg.hotkeys[i]);
    }
}

static void data_dir_from_rom(const char *rom_path) {
    snprintf(g_data_dir, sizeof(g_data_dir), "%s", rom_path ? rom_path : "");
    char *slash = strrchr(g_data_dir, '/');
    char *backslash = strrchr(g_data_dir, (char)92);
    char *sep = slash;
    if (!sep || (backslash && backslash > sep)) { sep = backslash; }
    if (sep) {
        sep[1] = 0;   /* se queda el separador: "rom/" */
    } else {
        g_data_dir[0] = 0;  /* la ROM esta en el directorio actual */
    }
}

/* Arma la ruta de un archivo del jugador, respetando el override. */
static void data_path(char *out, size_t out_size, const char *env_name,
                      const char *nombre) {
    const char *env = getenv(env_name);
    if (env && env[0]) {
        snprintf(out, out_size, "%s", env);
        return;
    }
    snprintf(out, out_size, "%s%s", g_data_dir, nombre);
}

/* Si el archivo no esta en el lugar nuevo pero SI en el directorio actual
 * (donde lo dejaban las versiones anteriores), se COPIA al lugar nuevo y se
 * sigue usando el nuevo.
 *
 * Copiar, y no "usar el viejo donde esta": si se usara el viejo, el
 * problema seguiria -- lanzando desde la raiz se leeria uno y desde otro
 * lado otro, que es justamente lo que el usuario sufrio. Migrar una vez
 * hace que los dos caminos converjan. El archivo viejo queda donde estaba
 * y se puede borrar. */
static void migrar_legado(const char *destino, const char *nombre) {
    FILE *f = fopen(destino, "rb");
    if (f) { fclose(f); return; }          /* ya existe en el lugar nuevo */
    FILE *viejo = fopen(nombre, "rb");
    if (!viejo) { return; }                /* no hay nada que migrar */

    FILE *nuevo = fopen(destino, "wb");
    if (!nuevo) {
        fclose(viejo);
        fprintf(stderr, "config: hay un %s viejo pero no se pudo copiar a %s\n",
                nombre, destino);
        return;
    }
    char buf[4096];
    size_t n;
    int bad = 0;
    while ((n = fread(buf, 1, sizeof(buf), viejo)) > 0) {
        if (fwrite(buf, 1, n, nuevo) != n) { bad = 1; break; }
    }
    if (ferror(viejo)) { bad = 1; }
    fclose(viejo);
    if (fflush(nuevo) != 0) { bad = 1; }
    if (fclose(nuevo) != 0) { bad = 1; }
    if (bad) {
        fprintf(stderr, "config: fallo al copiar %s a %s\n", nombre, destino);
        remove(destino);
        return;
    }
    fprintf(stderr, "config: se migro %s a %s (el viejo se puede borrar)\n",
            nombre, destino);
}

static void config_open(void) {
    data_path(g_cfg_path, sizeof(g_cfg_path), "SIMS_CONFIG", "sims_config.ini");
    migrar_legado(g_cfg_path, "sims_config.ini");

    config_defaults(&g_cfg);
    int r = config_load(&g_cfg, g_cfg_path);
    if (r == 0) {
        /* Primera vez: se escribe con los valores por defecto. Un archivo
         * que no existe es un archivo que el usuario no sabe que puede
         * editar, y el que se escribe lleva comentarios explicando cada
         * opcion. */
        if (config_save(&g_cfg, g_cfg_path) == 1) {
            fprintf(stderr, "config: creado %s con los valores por defecto\n",
                    g_cfg_path);
        }
    }
    if (r < 0) {
        fprintf(stderr, "config: %s existe pero no se pudo leer -- se usan "
                        "los valores por defecto\n", g_cfg_path);
    }
    config_apply_bindings();
    fprintf(stderr, "config: %s\n", g_cfg_path);
    fprintf(stderr, "config: ESC abre el menu, F9 prende/apaga los cheats\n");
}

static void config_persist(void) {
    if (config_save(&g_cfg, g_cfg_path) < 0) {
        fprintf(stderr, "config: no se pudo escribir %s\n", g_cfg_path);
    }
}

/* ------------------------------------------------------------------ */
/* Cheats (sims_cheats.txt)                                            */
/* ------------------------------------------------------------------ */
/* El motor vive en src/runtime/cheat.c, sin SDL y con tests propios. Aca
 * se decide donde esta el archivo, se aplican las escrituras una vez por
 * frame, y se le da al menu un proveedor para listarlos y prenderlos.
 *
 * Por que una vez por frame: es como funcionan los cheats de verdad. El
 * juego recalcula sus variables constantemente, asi que un valor escrito
 * una sola vez dura hasta que el juego vuelva a tocar esa direccion.
 *
 * Donde se aplican: justo ANTES de presentar el frame, que es el mismo
 * punto donde el runtime devuelve el control. */
static char g_cheats_path[1024];

static int   cheats_count(void)            { return cheat_count(); }
static const char *cheats_name(int i)      { const Cheat *c = cheat_at(i); return c ? c->name : ""; }
static int   cheats_is_enabled(int i)      { const Cheat *c = cheat_at(i); return c ? c->enabled : 0; }
static void  cheats_set_enabled(int i, int e) { cheat_set_enabled(i, e); }

static const MenuCheats CHEATS_PARA_EL_MENU = {
    cheats_count, cheats_name, cheats_is_enabled, cheats_set_enabled
};

static void cheats_open(void) {
    data_path(g_cheats_path, sizeof(g_cheats_path), "SIMS_CHEATS", "sims_cheats.txt");
    migrar_legado(g_cheats_path, "sims_cheats.txt");

    cheat_reset();
    int n = cheat_load_file(g_cheats_path);
    if (n > 0) {
        int activos = 0;
        for (int i = 0; i < cheat_count(); i++) {
            if (cheat_at(i)->enabled) { activos++; }
        }
        fprintf(stderr, "cheats: %d cargados de %s (%d activos)\n",
                n, g_cheats_path, activos);
    } else if (n < 0) {
        fprintf(stderr, "cheats: %s existe pero no se pudo leer\n", g_cheats_path);
    }
    else {
        /* No hay archivo: se escribe uno con solo los comentarios que
         * explican el formato. Un archivo que no existe es un archivo que
         * el usuario no sabe que puede escribir, y el formato de los
         * cheats no se adivina. */
        if (cheat_save_file(g_cheats_path) == 1) {
            fprintf(stderr, "cheats: creado %s (vacio, con el formato "
                            "explicado adentro)\n", g_cheats_path);
        }
    }
    menu_set_cheats(&CHEATS_PARA_EL_MENU);
}

/* ------------------------------------------------------------------ */
/* Mods                                                                */
/* ------------------------------------------------------------------ */
/* Los mods se aplican UNA vez, aca, porque cambian la ROM en memoria y
 * tienen que estar puestos antes de que el juego lea un solo byte. Para
 * eso este bloque corre dentro de platform_init(), que src/main_play.c
 * llama DESPUES de bus_init() (la ROM ya esta cargada) y ANTES del primer
 * frame.
 *
 * Es la diferencia de fondo con los cheats: un cheat se puede prender a
 * mitad de la partida porque pelea por una variable cada frame; un mod
 * cambia el contenido del juego y ya quedo leido. Prender o apagar uno se
 * nota en el proximo arranque, igual que en cualquier gestor de mods de
 * PC. */
static char g_mods_path[1024];

static void mods_open(void) {
    data_path(g_mods_path, sizeof(g_mods_path), "SIMS_MODS", "sims_mods.txt");

    /* Los limites del codigo que el lifter tradujo a C, para que el motor
     * pueda avisar que un parche sobre codigo no va a hacer nada (ver
     * src/runtime/mod.h). Los sabe la tabla generada, no nosotros. */
    int n_rangos = 0;
    const ModCodeRange *rangos = mod_lifted_code_ranges(&n_rangos);
    mod_set_code_ranges(rangos, n_rangos);

    mod_reset();
    int n = mod_load_file(g_mods_path);
    if (n > 0) {
        int activos = 0;
        for (int i = 0; i < mod_count(); i++) {
            if (mod_at(i)->enabled) { activos++; }
        }
        fprintf(stderr, "mods: %d cargados de %s (%d activos)\n",
                n, g_mods_path, activos);
        mod_apply_all();
    } else if (n < 0) {
        fprintf(stderr, "mods: %s existe pero no se pudo leer\n",
                g_mods_path);
    } else {
        /* Igual que con los cheats: un archivo que no existe es un archivo
         * que el usuario no sabe que puede escribir, y el formato no se
         * adivina. Se crea con los comentarios que lo explican. */
        if (mod_save_file(g_mods_path) == 1) {
            fprintf(stderr, "mods: creado %s (vacio, con el formato "
                            "explicado adentro)\n", g_mods_path);
        }
    }
}

/* Al cerrar, decir cuantas escrituras se hicieron. Sirve para la duda mas
 * comun con un cheat: "no funciona, por que". Si el contador es cero, el
 * cheat esta apagado o la direccion se rechazo al cargar; si es alto y
 * igual no pasa nada, la direccion esta mal y hay que buscar otra. */
static void cheats_report(void) {
    if (cheat_count() == 0) {
        return;
    }
    fprintf(stderr, "cheats: %llu escritura(s) aplicadas en total\n",
            (unsigned long long)cheat_pokes_applied());
}

static void cheats_persist(void);

/* Cuantos cheats estan activos ahora mismo. */
static int cheats_activos(void) {
    int n = 0;
    for (int i = 0; i < cheat_count(); i++) {
        if (cheat_at(i)->enabled) { n++; }
    }
    return n;
}

/* Prende o apaga TODOS de una. Existe porque el camino por el menu (ESC,
 * bajar hasta la fila, ENTER) no se encuentra solo: el usuario probo F11
 * creyendo que apagaba los cheats (2026-12-08). Con una tecla dedicada el
 * caso comun -- "quiero sacarlos" -- es inmediato.
 *
 * OJO con la expectativa, y por eso el aviso lo dice: apagar un cheat NO
 * devuelve el valor viejo. Deja de forzarlo, nada mas; el numero que ya
 * quedo escrito sigue ahi hasta que el juego lo cambie por su cuenta. */
static void cheats_toggle_all(void) {
    if (cheat_count() == 0) {
        return;
    }
    int prender = (cheats_activos() == 0);
    for (int i = 0; i < cheat_count(); i++) {
        cheat_set_enabled(i, prender);
    }
    cheats_persist();
    fprintf(stderr, "cheats: %s los %d%s\n",
            prender ? "PRENDIDOS" : "APAGADOS", cheat_count(),
            prender ? "" : " (el valor que ya quedo escrito no se deshace)");
}

static void cheats_persist(void) {
    if (cheat_save_file(g_cheats_path) < 0) {
        fprintf(stderr, "cheats: no se pudo escribir %s\n", g_cheats_path);
    }
}

/* ------------------------------------------------------------------ */
/* Volcado de RAM (para buscar direcciones de cheat)                   */
/* ------------------------------------------------------------------ */
/* El problema de los cheats no es aplicarlos, es SABER QUE DIRECCION
 * tocar. La forma clasica de averiguarlo es la de Cheat Engine: volcar la
 * RAM, hacer que el valor cambie dentro del juego, volcar de nuevo, y
 * quedarse con las direcciones que cambiaron como corresponde. Repitiendo
 * eso tres o cuatro veces quedan una o dos candidatas.
 *
 * Aca esta la mitad que necesita estar en el juego: una tecla que escribe
 * la RAM entera a un archivo. La otra mitad -- comparar volcados y filtrar
 * -- vive en tools/analysis/buscar_memoria.py, porque es analisis y asi
 * queda reproducible y fuera del binario.
 *
 * Formato, a proposito lo mas tonto posible para que cualquier script
 * pueda leerlo: los 256 KB de EWRAM seguidos de los 32 KB de IWRAM, sin
 * encabezado. Son las dos regiones donde un juego guarda sus variables.
 * 288 KB por volcado es nada. */
#define RAMDUMP_EWRAM_BASE UINT32_C(0x02000000)
#define RAMDUMP_EWRAM_SIZE UINT32_C(0x00040000)
#define RAMDUMP_IWRAM_BASE UINT32_C(0x03000000)
#define RAMDUMP_IWRAM_SIZE UINT32_C(0x00008000)

static int g_dump_count = 0;

static void ramdump_save(void) {
    char nombre[64];
    snprintf(nombre, sizeof(nombre), "volcado_%03d.bin", ++g_dump_count);
    FILE *f = fopen(nombre, "wb");
    if (!f) {
        fprintf(stderr, "volcado: no se pudo crear %s\n", nombre);
        return;
    }
    /* Se lee por el bus, igual que el juego: asi lo que se vuelca es
     * exactamente lo que el juego ve, incluidos los espejos. */
    for (uint32_t i = 0; i < RAMDUMP_EWRAM_SIZE; i++) {
        fputc(mem_read8(RAMDUMP_EWRAM_BASE + i), f);
    }
    for (uint32_t i = 0; i < RAMDUMP_IWRAM_SIZE; i++) {
        fputc(mem_read8(RAMDUMP_IWRAM_BASE + i), f);
    }
    int bad = (fflush(f) != 0);
    if (fclose(f) != 0) { bad = 1; }
    if (bad) {
        fprintf(stderr, "volcado: fallo al escribir %s\n", nombre);
    } else {
        fprintf(stderr, "volcado: %s  (EWRAM+IWRAM; comparalos con "
                        "tools/analysis/buscar_memoria.py)\n", nombre);
    }
}

/* ------------------------------------------------------------------ */
/* Salida de audio                                                     */
/* ------------------------------------------------------------------ */
/* El runtime emula el audio del GBA entero (FIFO, timers, DMA -- ver
 * src/runtime/audio.c) y `audio_set_sample_hook()` entrega un cuadro
 * estereo por tick real del reloj de muestreo del juego. Aca solo se
 * conecta eso con SDL.
 *
 * Todo el control de RITMO (colchon, cebado, correccion de deriva,
 * re-cebado) vive en src/platform/audio_ring.c, aparte y sin depender de
 * SDL, para que se pueda PROBAR: es logica chica pero facil de
 * equivocar, y equivocarla se OYE y no se ve. El porque de cada pieza
 * esta documentado ahi; los tests estan en
 * tests/platform/test_audio_ring.c.
 *
 * SIMS_AUDIO=0 lo apaga, SIMS_AUDIO_LATENCY=<ms> cambia el colchon, y
 * SIMS_AUDIO_STATS=1 imprime al salir cuanto hubo que corregir -- para
 * que "no suena limpio" sea medible en vez de impresionista. */
static AudioRing g_audio;
static SDL_AudioDeviceID g_audio_device = 0;
static uint32_t g_audio_block_frames = 512; /* lo que concedio la placa */

/* Frecuencia real del juego: TM0 con reload 0xFC00 desborda cada 1024
 * ciclos, y 16777216/1024 = 16384 Hz exactos (medido en hardware real,
 * ver docs/HARDWARE.md). Si el dispositivo no la soporta, SDL convierte
 * por su cuenta (no se pasa ALLOW_FREQUENCY_CHANGE justamente para que
 * lo haga el). */
#define AUDIO_HZ 16384

static void audio_sample_from_emulator(uint16_t left, uint16_t right) {
    /* Los dos lados vienen como el valor de 10 bits SIN signo del DAC
     * real (0..0x3FF, con 0x200 como punto medio por SOUNDBIAS). Se
     * centran en cero y se escalan a 16 bits con signo. */
    /* El volumen se aplica aca, sobre la muestra ya centrada, y NO dentro
     * del anillo: el anillo es logica de ritmo y se prueba aparte; meterle
     * una ganancia lo volveria otra cosa. */
    int32_t gain = g_cfg.audio_volume; /* 0..100 */
    audio_ring_push(&g_audio,
                    (int16_t)((((int32_t)left  - 0x200) * 64 * gain) / 100),
                    (int16_t)((((int32_t)right - 0x200) * 64 * gain) / 100));
}

static void SDLCALL audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    audio_ring_pull(&g_audio, (int16_t *)stream,
                    (uint32_t)(len / (int)(2 * sizeof(int16_t))));
}

static uint64_t g_frame_count = 0;
static uint64_t g_frames_late = 0;

static void audio_report_stats(void) {
    const char *env = getenv("SIMS_AUDIO_STATS");
    if (!env || env[0] != '1' || g_audio.out == 0) { return; }
    fprintf(stderr,
            "audio[frame %llu]: %llu frames que el host no llego a tiempo\n",
            (unsigned long long)g_frame_count, (unsigned long long)g_frames_late);
    fprintf(stderr,
            "audio: %llu cuadros a la placa; deriva: %llu repetidos / %llu "
            "salteados; %llu sostenidos sin datos; %llu re-cebados; %llu "
            "descartados por techo de latencia; %llu resincronizaciones; "
            "colchon objetivo %u cuadros (%.0f ms)\n",
            (unsigned long long)g_audio.out,
            (unsigned long long)g_audio.dup,
            (unsigned long long)g_audio.skip,
            (unsigned long long)g_audio.held,
            (unsigned long long)g_audio.refills,
            (unsigned long long)g_audio.dropped,
            (unsigned long long)g_audio.resyncs,
            g_audio.target, (double)g_audio.target * 1000.0 / AUDIO_HZ);
}

static void audio_open(void) {
    /* PRENDIDO por defecto; `SIMS_AUDIO=0` lo apaga.
     *
     * Estuvo apagado entre el 2026-12-08 y el arreglo de esa misma
     * fecha, porque lo que se oia era "pitidos, interferencias,
     * silencios" en vez del juego. La causa estaba medida y era real, y
     * no tenia nada que ver con la mezcla: la rutina de IWRAM que el
     * motor de sonido usa para REBOBINAR el DMA al principio de su
     * buffer (0x03000004) estaba lifteada con el cuerpo truncado justo
     * despues del `strh` que APAGA el canal, por una entrada espuria en
     * symbols/functions.csv que arrancaba a mitad de ella. Nunca se
     * volvia a prender, el origen del DMA trepaba por la EWRAM, y el 94%
     * de las muestras salian en silencio. Ver docs/DECISIONS.md.
     *
     * Lo que SI queda sin verificar contra audio real capturado es la
     * escala absoluta del volumen por canal (la relacion 100%/50% es la
     * documentada, 2:1; cuanto vale cada una en el DAC, no). Afecta cuan
     * fuerte suena, no la forma de onda. */
    const char *env = getenv("SIMS_AUDIO");
    if (env ? (env[0] == '0') : !g_cfg.audio_enabled) {
        return;
    }
    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq = AUDIO_HZ;
    want.format = AUDIO_S16SYS;
    want.channels = 2; /* el GBA es estereo de verdad, ver audio_mix_output_lr */
    /* Bloque chico: el colchon tiene que cubrir un bloque entero, asi que
     * cuanto mas chico el bloque, menos latencia hace falta. 512 cuadros
     * son 31 ms a 16384 Hz. */
    want.samples = 512;
    want.callback = audio_callback;

    SDL_AudioSpec have;
    g_audio_device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_audio_device == 0) {
        fprintf(stderr, "sin audio: SDL_OpenAudioDevice fallo (%s) -- el juego "
                        "corre igual, mudo\n", SDL_GetError());
        return;
    }

    /* Colchon objetivo. El minimo util es un bloque de SDL (que se
     * consume de una) mas una rafaga del productor (~274 cuadros, el
     * trabajo de un frame del emulador) mas margen. 60 ms cubre eso con
     * holgura; se puede subir si el sistema del usuario hace hipos, o
     * bajar si prefiere menos retardo. */
    long latency_ms = g_cfg.audio_latency_ms;
    const char *lat = getenv("SIMS_AUDIO_LATENCY");
    if (lat && lat[0]) {
        long v = strtol(lat, NULL, 10);
        if (v >= 15 && v <= 500) { latency_ms = v; }
    }
    g_audio_block_frames = (uint32_t)have.samples;
    audio_ring_init(&g_audio,
                    (uint32_t)((long)AUDIO_HZ * latency_ms / 1000),
                    g_audio_block_frames);

    /* Que concedio la placa, SIEMPRE a la vista. No es ruido de debug:
     * si `freq` no es la que se pidio, SDL esta resampleando por su
     * cuenta y metiendo su propio buffering, y entonces el bloque que
     * llega al callback ya no es el que dice `samples`. Eso invalida el
     * calculo del colchon, y es la clase de cosa que de otro modo se
     * investiga a ciegas preguntandole al usuario como suena. */
    fprintf(stderr, "audio: %s -- pedido %d Hz/%d canales/%d cuadros por bloque; "
                    "concedido %d Hz/%d canales/%d cuadros; colchon %u cuadros (%.0f ms)\n",
            SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "?",
            want.freq, want.channels, want.samples,
            have.freq, have.channels, have.samples,
            g_audio.target, (double)g_audio.target * 1000.0 / AUDIO_HZ);
    if (have.freq != want.freq || have.channels != want.channels) {
        fprintf(stderr, "audio: OJO, la placa no concedio lo pedido -- SDL esta "
                        "convirtiendo por su cuenta\n");
    }

    audio_set_sample_hook(audio_sample_from_emulator);
    /* Se despausa YA, pero el anillo no deja consumir hasta que el
     * productor junte el colchon: hasta entonces sale silencio sostenido,
     * que son unas pocas decenas de ms al arrancar. */
    SDL_PauseAudioDevice(g_audio_device, 0);
}

/* ------------------------------------------------------------------ */
/* Partida guardada en disco (.sav)                                    */
/* ------------------------------------------------------------------ */
/* El juego guarda bien en su chip EEPROM desde la Fase 4, pero el chip
 * vivia solo en memoria: al cerrar la ventana se perdia todo. El usuario
 * lo reporto tal cual (2026-12-08): "se cierra el juego y no hay nada
 * guardado".
 *
 * El runtime (src/runtime/save.c) sabe QUE hay que guardar; aca se
 * deciden las dos cosas que son de plataforma:
 *
 * DONDE. Al lado de la ROM, con la extension cambiada por .sav
 * (rom/baserom.gba -> rom/baserom.sav). Es la convencion de los
 * emuladores, y tiene una ventaja concreta para este proyecto: el formato
 * son los 8 KB crudos del chip, asi que el .sav es intercambiable con uno
 * de mGBA/BizHawk y se puede comparar una partida nuestra contra hardware
 * de referencia. `SIMS_SAVE=<ruta>` lo cambia, y `SIMS_SAVE=` (vacio)
 * desactiva la persistencia.
 *
 * CUANDO. No en cada frame: son 8 KB y el juego escribe el chip de a
 * rafagas (una partida son decenas de escrituras de 8 bytes seguidas). Se
 * espera a que la rafaga TERMINE -- medio segundo sin escrituras nuevas --
 * y recien entonces se vuelca una sola vez. Y siempre al cerrar.
 *
 * Por que la espera y no "al cerrar nomas": si el proceso muere de golpe
 * (un crash, o el usuario matando la ventana) un volcado solo-al-cerrar no
 * ocurre nunca y se pierde la partida igual. Asi, a lo sumo se pierde
 * medio segundo de escrituras. */
#define SAVE_FLUSH_DELAY_FRAMES 30 /* ~0,5 s a 59,73 Hz */

static char g_save_path[1024];
static int g_save_enabled = 0;
static int g_save_idle_frames = 0;
static uint64_t g_save_seen_writes = 0;

/* Deriva la ruta del .sav de la de la ROM. Si la ROM no tiene extension,
 * se le agrega ".sav" en vez de inventar una. */
static void save_path_from_rom(const char *rom_path) {
    size_t n = strlen(rom_path);
    if (n + 5 >= sizeof(g_save_path)) {
        g_save_path[0] = '\0';
        return;
    }
    memcpy(g_save_path, rom_path, n + 1);
    /* Se corta en el ultimo '.', pero solo si esta DESPUES del ultimo
     * separador de directorio: una ruta como "./rom/baserom" no tiene
     * extension y el '.' de "./" no es una. */
    char *dot = strrchr(g_save_path, '.');
    char *slash = strrchr(g_save_path, '/');
    char *backslash = strrchr(g_save_path, '\\');
    char *last_sep = slash;
    if (!last_sep || (backslash && backslash > last_sep)) {
        last_sep = backslash;
    }
    if (dot && (!last_sep || dot > last_sep)) {
        *dot = '\0';
    }
    strcat(g_save_path, ".sav");
}

static void save_open(const char *rom_path) {
    const char *env = getenv("SIMS_SAVE");
    if (env) {
        if (!env[0]) {
            fprintf(stderr, "partida: persistencia DESACTIVADA (SIMS_SAVE vacio)\n");
            return;
        }
        if (strlen(env) >= sizeof(g_save_path)) {
            fprintf(stderr, "partida: la ruta de SIMS_SAVE es demasiado larga\n");
            return;
        }
        strcpy(g_save_path, env);
    } else {
        save_path_from_rom(rom_path);
    }
    if (!g_save_path[0]) {
        fprintf(stderr, "partida: no se pudo derivar la ruta del .sav\n");
        return;
    }
    g_save_enabled = 1;

    int r = save_load_file(g_save_path);
    if (r == 1) {
        fprintf(stderr, "partida: cargada de %s\n", g_save_path);
    } else if (r == 0) {
        fprintf(stderr, "partida: no hay %s todavia -- cartucho nuevo\n", g_save_path);
    } else {
        /* Hay archivo pero no se pudo leer: eso SI hay que gritarlo, puede
         * ser la partida del usuario. Se sigue con el chip limpio en vez de
         * abortar, pero NO se vuelca nada encima hasta que el juego
         * escriba: pisar un .sav ilegible con uno vacio seria perderlo. */
        fprintf(stderr, "partida: AVISO -- %s existe pero no se pudo leer; se "
                        "arranca con el cartucho limpio\n", g_save_path);
    }
}

/* Llamada una vez por frame. Vuelca cuando la rafaga de escrituras del
 * juego termino, no durante. */
static void save_tick(void) {
    if (!g_save_enabled) {
        return;
    }
    uint64_t writes = save_write_count();
    if (writes != g_save_seen_writes) {
        /* El juego acaba de escribir: la rafaga sigue, reiniciar la espera. */
        g_save_seen_writes = writes;
        g_save_idle_frames = 0;
        return;
    }
    if (!save_is_dirty()) {
        return;
    }
    if (++g_save_idle_frames < SAVE_FLUSH_DELAY_FRAMES) {
        return;
    }
    g_save_idle_frames = 0;
    if (save_flush_file(g_save_path) < 0) {
        fprintf(stderr, "partida: no se pudo escribir %s\n", g_save_path);
        /* Desactivar para no repetir el aviso en cada frame; el juego sigue
         * andando y el chip sigue funcionando en memoria. */
        g_save_enabled = 0;
    }
}

static void save_close(void) {
    if (!g_save_enabled) {
        return;
    }
    if (save_flush_file(g_save_path) == 1) {
        fprintf(stderr, "partida: guardada en %s\n", g_save_path);
    }
}

/* ------------------------------------------------------------------ */
/* Grabacion de input (SIMS_RECORD_INPUT=<ruta.csv>)                   */
/* ------------------------------------------------------------------ */
/* Convierte una partida real en una secuencia de input REPRODUCIBLE, en
 * el mismo formato que consumen los CSV de tools/trace/inputs/, el arnes
 * de BizHawk y BOOT_INPUT_CSV de tests/runtime/test_boot.c.
 *
 * Por que existe: este proyecto depende de que el usuario pruebe con
 * teclado fisico -- es la unica confirmacion que vale -- pero hasta ahora
 * lo que el usuario encontraba no se podia reproducir. Las secuencias de
 * input se armaban a ciegas, a fuerza de prueba y error, y navegar tres
 * pantallas de menu asi cuesta decenas de corridas. Con esto, una sola
 * partida del usuario queda como repro determinista para siempre, y
 * ademas se puede alimentar IGUAL a BizHawk para comparar contra
 * hardware real.
 *
 * Solo se escribe una fila cuando hay alguna tecla apretada: el formato
 * trata la ausencia de fila como "ningun boton ese frame". */
static FILE *g_record_file = NULL;
static uint32_t g_record_frame = 0;

static void record_open(void) {
    const char *path = getenv("SIMS_RECORD_INPUT");
    if (!path || !path[0]) { return; }
    g_record_file = fopen(path, "w");
    if (!g_record_file) {
        fprintf(stderr, "No se pudo abrir %s para grabar el input\n", path);
        return;
    }
    fprintf(g_record_file, "frame,Up,Down,Left,Right,A,B,L,R,Select,Start\n");
    fflush(g_record_file);
    fprintf(stderr, "Grabando el input en %s\n", path);
}

static void record_frame(uint16_t mask) {
    uint32_t frame = g_record_frame++;
    if (!g_record_file || mask == 0u) { return; }
    fprintf(g_record_file, "%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", frame,
            (mask & KEY_UP)     ? 1 : 0, (mask & KEY_DOWN)  ? 1 : 0,
            (mask & KEY_LEFT)   ? 1 : 0, (mask & KEY_RIGHT) ? 1 : 0,
            (mask & KEY_A)      ? 1 : 0, (mask & KEY_B)     ? 1 : 0,
            (mask & KEY_L)      ? 1 : 0, (mask & KEY_R)     ? 1 : 0,
            (mask & KEY_SELECT) ? 1 : 0, (mask & KEY_START) ? 1 : 0);
    /* fflush por fila a proposito: lo que mas interesa grabar es
     * justamente la partida que termina en un crash, y un buffer sin
     * vaciar se pierde entero cuando el proceso muere. */
    fflush(g_record_file);
}

void platform_init(const char *window_title, const char *rom_path) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "platform_init: SDL_Init fallo: %s\n", SDL_GetError());
        exit(1);
    }
    data_dir_from_rom(rom_path);
    config_open();
    menu_init(&g_menu);
    cheats_open();
    mods_open();
    record_open();
    save_open(rom_path);
    audio_open();
    g_window = SDL_CreateWindow(window_title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        GBA_SCREEN_WIDTH * g_cfg.scale, GBA_SCREEN_HEIGHT * g_cfg.scale,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!g_window) {
        fprintf(stderr, "platform_init: SDL_CreateWindow fallo: %s\n", SDL_GetError());
        exit(1);
    }
    if (g_cfg.fullscreen) {
        SDL_SetWindowFullscreen(g_window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,
                g_cfg.smooth_scaling ? "linear" : "nearest");
    g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_ACCELERATED);
    if (!g_renderer) {
        fprintf(stderr, "platform_init: SDL_CreateRenderer fallo: %s\n", SDL_GetError());
        exit(1);
    }
    /* La ventana se puede redimensionar; esto hace que al estirarla el
     * juego mantenga su proporcion con bandas, en vez de deformarse. */
    SDL_RenderSetLogicalSize(g_renderer, GBA_SCREEN_WIDTH, GBA_SCREEN_HEIGHT);

    g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING,
        GBA_SCREEN_WIDTH, GBA_SCREEN_HEIGHT);
    if (!g_texture) {
        fprintf(stderr, "platform_init: SDL_CreateTexture fallo: %s\n", SDL_GetError());
        exit(1);
    }
    /* Bug real reportado por el usuario: la ventana a veces se abre
     * SIN foco real de teclado del SO (tipico al lanzar un proceso
     * GUI desde una terminal en Windows -- el foco se lo queda la
     * terminal) -- SDL_GetKeyboardState() refleja el estado interno
     * de SDL, que solo se actualiza con eventos de teclado REALES del
     * SO, así que sin foco, ninguna tecla real llega aunque el
     * usuario la este apretando de verdad. SDL_RaiseWindow() fuerza
     * el pedido de foco (en Windows, vía SetForegroundWindow) justo
     * después de crear la ventana. */
    SDL_RaiseWindow(g_window);
    g_perf_freq = SDL_GetPerformanceFrequency();
    g_next_frame_perf = SDL_GetPerformanceCounter();
}

/* Conversion de un pixel real de hardware (BGR555, GBATEK "LCD Color
 * Palettes": bits0-4=R, 5-9=G, 10-14=B, bit15 sin uso) a RGB888 --
 * misma replicacion de bits de 5 a 8 ya usada en dump_screen()
 * (tests/runtime/test_boot.c), para que lo que se ve en pantalla sea
 * el mismo color que ya se verifico contra la traza golden. */
static uint32_t bgr555_to_rgb888(uint16_t v) {
    uint8_t r5 = (uint8_t)(v & 0x1Fu);
    uint8_t g5 = (uint8_t)((v >> 5) & 0x1Fu);
    uint8_t b5 = (uint8_t)((v >> 10) & 0x1Fu);
    uint8_t r8 = (uint8_t)((r5 << 3) | (r5 >> 2));
    uint8_t g8 = (uint8_t)((g5 << 3) | (g5 >> 2));
    uint8_t b8 = (uint8_t)((b5 << 3) | (b5 >> 2));
    return ((uint32_t)r8 << 16) | ((uint32_t)g8 << 8) | (uint32_t)b8;
}

/* Mapa de teclado real -> botones reales del GBA (ver input.h) --
 * convencion clasica de emuladores de GBA/SNES en PC: flechas para el
 * d-pad, Z/X para A/B, Enter para Start, Backspace para Select, A/S
 * para L/R. No hay ninguna convencion "oficial" que replicar (esto es
 * decision de la capa de plataforma, no de hardware), documentado acá
 * en vez de en docs/DECISIONS.md porque no es una decision de
 * arquitectura del recomp -- es solo un mapeo de teclas. */
static uint16_t read_keys_from_keyboard(void) {
    const uint8_t *keys = SDL_GetKeyboardState(NULL);
    uint16_t mask = 0;
    for (int i = 0; i < CFG_BUTTON_COUNT; i++) {
        if (g_binding[i] != SDL_SCANCODE_UNKNOWN && keys[g_binding[i]]) {
            mask |= BUTTON_MASKS[i];
        }
    }
    return mask;
}

/* ------------------------------------------------------------------ */
/* Menu de configuracion en pantalla (ESC)                             */
/* ------------------------------------------------------------------ */
/* La logica vive en src/platform/menu.c y la fuente en font.c, las dos sin
 * SDL y con tests propios. Aca solo se traducen teclas a acciones y se
 * dibuja.
 *
 * Donde se dibuja: DENTRO del framebuffer de 240x160, antes de que SDL lo
 * escale. Asi el menu se ve a la misma escala que el juego y no hay dos
 * sistemas de coordenadas dando vueltas.
 *
 * Como se pausa el juego: no hace falta nada especial. El juego avanza solo
 * cuando el runtime le devuelve el control desde el hook de VBlank, y
 * mientras el menu esta abierto ese hook no vuelve. El juego queda detenido
 * exactamente donde estaba, sin tocar una sola parte de su estado. */

/* Aplica al instante todo lo que se puede aplicar sin reabrir nada.
 *
 * El usuario reporto que el tamanio de ventana solo tomaba efecto al
 * reiniciar el .exe (2026-12-08). No habia motivo: SDL_SetWindowSize y
 * SDL_SetWindowFullscreen lo hacen en el momento, y como el renderer tiene
 * un tamanio logico fijo de 240x160, el juego se reescala solo. Lo unico
 * que todavia pide reiniciar es prender o apagar el audio, porque hay que
 * abrir o cerrar el dispositivo de la placa. */
static void menu_apply_live(void) {
    config_apply_bindings();

    if (g_window) {
        int fs_ahora = (SDL_GetWindowFlags(g_window) &
                        SDL_WINDOW_FULLSCREEN_DESKTOP) ? 1 : 0;
        if (fs_ahora != g_cfg.fullscreen) {
            SDL_SetWindowFullscreen(g_window,
                g_cfg.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
        }
        if (!g_cfg.fullscreen) {
            /* Solo se toca la ventana si la escala CAMBIO de verdad. Antes
             * se la redimensionaba y recentraba en cada salida del menu,
             * aunque no se hubiera cambiado nada.
             *
             * Y recentrar era peor: SDL_WINDOWPOS_CENTERED significa
             * "centrada en el monitor 0", no en el que uno esta usando, asi
             * que con dos pantallas la ventana SE IBA A LA OTRA cada vez que
             * se cerraba el menu. El usuario lo reporto (2026-12-08).
             *
             * Ahora, cuando hay que redimensionar, se centra en el monitor
             * donde la ventana ya esta; y si no hay que redimensionar, no se
             * la mueve en absoluto -- donde la puso el usuario es donde
             * tiene que quedarse. */
            int w = 0, h = 0;
            SDL_GetWindowSize(g_window, &w, &h);
            int w_quiere = GBA_SCREEN_WIDTH * g_cfg.scale;
            int h_quiere = GBA_SCREEN_HEIGHT * g_cfg.scale;
            if (w != w_quiere || h != h_quiere) {
                SDL_SetWindowSize(g_window, w_quiere, h_quiere);
                int disp = SDL_GetWindowDisplayIndex(g_window);
                if (disp < 0) { disp = 0; }
                SDL_SetWindowPosition(g_window,
                                      SDL_WINDOWPOS_CENTERED_DISPLAY(disp),
                                      SDL_WINDOWPOS_CENTERED_DISPLAY(disp));
            }
        }
    }

    /* El filtro de escalado es propiedad de la TEXTURA, asi que cambiarlo
     * obliga a recrearla. Es barato y pasa solo al salir del menu. */
    if (g_renderer) {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,
                    g_cfg.smooth_scaling ? "linear" : "nearest");
        if (g_texture) {
            /* La nueva PRIMERO: si SDL_CreateTexture falla y la vieja ya se
             * destruyo, el proximo SDL_UpdateTexture escribe sobre NULL y
             * el juego se cae por un cambio de configuracion. */
            SDL_Texture *nueva = SDL_CreateTexture(
                g_renderer, SDL_PIXELFORMAT_ARGB8888,
                SDL_TEXTUREACCESS_STREAMING, GBA_SCREEN_WIDTH, GBA_SCREEN_HEIGHT);
            if (nueva) {
                SDL_DestroyTexture(g_texture);
                g_texture = nueva;
            } else {
                fprintf(stderr, "config: no se pudo cambiar el filtro de "
                                "escalado (%s) -- queda el anterior\n",
                        SDL_GetError());
            }
        }
    }

    if (g_audio_device) {
        audio_ring_set_target(&g_audio,
                              (uint32_t)((long)AUDIO_HZ * g_cfg.audio_latency_ms / 1000),
                              g_audio_block_frames);
    }
}

/* ------------------------------------------------------------------ */
/* Contador de FPS                                                     */
/* ------------------------------------------------------------------ */
/* Mide los frames REALES por segundo, no los simulados: sirve para saber
 * si la maquina llega a los 59,73 Hz del GBA. Se promedia sobre un segundo
 * entero porque un valor instantaneo salta tanto que no se puede leer. */
static double g_fps = 0.0;
static uint64_t g_fps_mark = 0;
static int g_fps_frames = 0;

static void fps_tick(void) {
    g_fps_frames++;
    uint64_t now = SDL_GetPerformanceCounter();
    if (g_fps_mark == 0) {
        g_fps_mark = now;
        return;
    }
    uint64_t elapsed = now - g_fps_mark;
    if (elapsed >= g_perf_freq) {
        g_fps = (double)g_fps_frames * (double)g_perf_freq / (double)elapsed;
        g_fps_frames = 0;
        g_fps_mark = now;

        /* Ademas de dibujarlo, imprimirlo cada 5 segundos.
         *
         * POR QUE: en un telefono el contador en pantalla es ilegible
         * desde afuera. Para medir el rendimiento hay que sacar una
         * captura, recortar la esquina y agrandarla -- y aun asi un
         * numero de 3 pixeles de alto escalado no se lee con confianza.
         * Por stderr va a logcat (ver src/platform/android_entry.c), que
         * se lee con `adb logcat -s sims` y da un numero exacto.
         *
         * Cada 5 segundos y no cada uno: alcanza para ver si el ritmo se
         * sostiene, y no llena la consola de escritorio, donde el
         * contador en pantalla ya se lee bien. */
        static int segundos = 0;
        if (++segundos >= 5) {
            segundos = 0;
            if (g_cfg.show_fps) {
                fprintf(stderr, "fps: %.1f%s\n", g_fps, g_turbo ? " (turbo)" : "");
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Captura de pantalla                                                 */
/* ------------------------------------------------------------------ */
/* Guarda el framebuffer del GBA tal cual, 240x160, sin la escala de la
 * ventana: una captura tiene que servir para mirar PIXELES (comparar
 * contra hardware real, documentar un mod), y la ventana agrandada no
 * agrega informacion.
 *
 * Formato BMP y no PNG porque SDL lo escribe con una sola llamada, sin
 * dependencias nuevas. 115 KB por captura es irrelevante hoy. */
static void screenshot_save(const uint32_t *px) {
    char nombre[64];
    snprintf(nombre, sizeof(nombre), "captura_%03d.bmp", ++g_shot_count);
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormatFrom(
        (void *)px, GBA_SCREEN_WIDTH, GBA_SCREEN_HEIGHT, 32,
        GBA_SCREEN_WIDTH * (int)sizeof(uint32_t), SDL_PIXELFORMAT_ARGB8888);
    if (!surf) {
        fprintf(stderr, "captura: no se pudo armar la imagen (%s)\n", SDL_GetError());
        return;
    }
    if (SDL_SaveBMP(surf, nombre) != 0) {
        fprintf(stderr, "captura: no se pudo escribir %s (%s)\n", nombre, SDL_GetError());
    } else {
        fprintf(stderr, "captura: %s\n", nombre);
    }
    SDL_FreeSurface(surf);
}

/* Traduce una tecla a accion del menu. Devuelve 0 si esa tecla no es una
 * accion (en estado de captura, cualquier otra tecla es la que se asigna). */
static int menu_action_from_key(SDL_Keycode key, MenuAction *out) {
    switch (key) {
    case SDLK_UP:     *out = MENU_ACT_UP; return 1;
    case SDLK_DOWN:   *out = MENU_ACT_DOWN; return 1;
    case SDLK_LEFT:   *out = MENU_ACT_LEFT; return 1;
    case SDLK_RIGHT:  *out = MENU_ACT_RIGHT; return 1;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:  *out = MENU_ACT_ACCEPT; return 1;
    case SDLK_ESCAPE: *out = MENU_ACT_CANCEL; return 1;
    default: return 0;
    }
}

/* Procesa un KEYDOWN con el menu abierto. */
static void menu_on_keydown(const SDL_KeyboardEvent *kb) {
    SDL_Keycode key = kb->keysym.sym;

    if (g_menu.state == MENU_WAITING_KEY) {
        if (key == SDLK_ESCAPE) {
            menu_handle(&g_menu, &g_cfg, MENU_ACT_CANCEL);
            return;
        }
        /* Cualquier otra tecla es la que se quiere asignar. Se guarda por
         * NOMBRE (ver config.h): asi el .ini se entiende y se edita. */
        const char *name = SDL_GetScancodeName(kb->keysym.scancode);
        if (name && name[0]) {
            menu_assign_key(&g_menu, &g_cfg, name);
        }
        return;
    }

    MenuAction a;
    if (menu_action_from_key(key, &a)) {
        menu_handle(&g_menu, &g_cfg, a);
        if (!menu_is_open(&g_menu) && g_menu.dirty) {
            config_persist();
            cheats_persist();
            g_menu.dirty = 0;
            menu_apply_live();
        }
    }
}

/* Corre el menu hasta que se cierre, dibujando sobre `px`. El juego no
 * avanza mientras esto no vuelva. */
static void menu_run(uint32_t (*px)[GBA_SCREEN_WIDTH]) {
    static uint32_t frame[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
    memcpy(frame, px, sizeof(frame));

    while (menu_is_open(&g_menu)) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                /* La partida primero, igual que en el camino normal. */
                if (g_menu.dirty) { config_persist(); cheats_persist(); }
                save_close();
                platform_shutdown();
                bus_shutdown();
                exit(0);
            }
            if (ev.type == SDL_KEYDOWN && ev.key.repeat == 0) {
                menu_on_keydown(&ev.key);
            }
        }

        static uint32_t dibujo[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
        memcpy(dibujo, frame, sizeof(dibujo));
        menu_render(&g_menu, &g_cfg, (uint32_t *)dibujo,
                    GBA_SCREEN_WIDTH, GBA_SCREEN_HEIGHT);
        SDL_UpdateTexture(g_texture, NULL, dibujo,
                          GBA_SCREEN_WIDTH * (int)sizeof(uint32_t));
        SDL_RenderClear(g_renderer);
        SDL_RenderCopy(g_renderer, g_texture, NULL, NULL);
        SDL_RenderPresent(g_renderer);
        SDL_Delay(16);
    }

    /* El juego no tiene que ver las teclas que se apretaron en el menu. */
    input_set_keys(0);
}

void platform_present_and_poll(CpuState *cpu) {
    (void)cpu;

    SDL_Event event;
    int abrir_menu = 0;
    int pedir_captura = 0;
    int pedir_volcado = 0;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            /* La partida PRIMERO: si algo de abajo falla, lo que no se
             * puede perder es lo que el jugador jugo. */
            save_close();
            platform_shutdown();
            bus_shutdown();
            exit(0);
        }
        if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
            SDL_Scancode sc = event.key.keysym.scancode;
            /* Escape SIEMPRE abre el menu, ademas de la tecla configurada:
             * si alguien se reasigna la tecla del menu a algo raro, no se
             * queda sin forma de entrar. */
            if (sc == SDL_SCANCODE_ESCAPE || sc == g_hotkey[CFG_HK_MENU]) {
                abrir_menu = 1;
            } else if (sc == g_hotkey[CFG_HK_PAUSE]) {
                g_paused = !g_paused;
            } else if (sc == g_hotkey[CFG_HK_SCREENSHOT]) {
                pedir_captura = 1;
            } else if (sc == g_hotkey[CFG_HK_RAMDUMP]) {
                pedir_volcado = 1;
            } else if (sc == g_hotkey[CFG_HK_CHEATS]) {
                cheats_toggle_all();
            }
        }
    }

    /* Turbo: se mira el estado SOSTENIDO de la tecla, no el evento, para
     * que funcione mientras se la mantiene apretada. */
    {
        const uint8_t *ks = SDL_GetKeyboardState(NULL);
        int antes = g_turbo;
        g_turbo = (g_hotkey[CFG_HK_TURBO] != SDL_SCANCODE_UNKNOWN &&
                   ks[g_hotkey[CFG_HK_TURBO]]) ? 1 : 0;
        if (antes && !g_turbo) {
            /* Al SOLTAR el turbo hay audio acumulado de mas: con el techo
             * del anillo son ~130 ms, pero corregirlos de a un cuadro por
             * bloque tardaria segundos y mientras tanto el sonido va
             * atrasado respecto de lo que se ve. Se tira el exceso de una.
             * Cuesta un salto audible, una vez. */
            audio_ring_request_resync(&g_audio);
        }
    }

    /* Los cheats se aplican una vez por frame, antes de componer la
     * imagen: asi lo que se ve ya refleja los valores forzados. */
    cheat_apply();

    static uint16_t fb[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
    compositor_render_frame(fb);

    static uint32_t rgb[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            rgb[y][x] = bgr555_to_rgb888(fb[y][x]);
        }
    }
    if (pedir_captura) {
        screenshot_save((const uint32_t *)rgb);
    }
    if (pedir_volcado) {
        ramdump_save();
    }

    /* Pausa: se queda dando vueltas presentando el mismo frame. El juego no
     * avanza porque este hook no vuelve, igual que con el menu. */
    while (g_paused && !abrir_menu) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                save_close();
                platform_shutdown();
                bus_shutdown();
                exit(0);
            }
            if (ev.type == SDL_KEYDOWN && ev.key.repeat == 0) {
                SDL_Scancode sc = ev.key.keysym.scancode;
                if (sc == g_hotkey[CFG_HK_PAUSE]) {
                    g_paused = 0;
                } else if (sc == SDL_SCANCODE_ESCAPE || sc == g_hotkey[CFG_HK_MENU]) {
                    abrir_menu = 1;
                } else if (sc == g_hotkey[CFG_HK_SCREENSHOT]) {
                    screenshot_save((const uint32_t *)rgb);
                } else if (sc == g_hotkey[CFG_HK_RAMDUMP]) {
                    /* Volcar EN PAUSA es lo mas util: el valor que se ve en
                     * pantalla es exactamente el que esta en la RAM. */
                    ramdump_save();
                }
            }
        }
        static uint32_t pausa[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
        memcpy(pausa, rgb, sizeof(pausa));
        font_draw((uint32_t *)pausa, GBA_SCREEN_WIDTH, GBA_SCREEN_HEIGHT,
                  4, 4, "PAUSA", 0xFFFFD040u, 1);
        SDL_UpdateTexture(g_texture, NULL, pausa,
                          GBA_SCREEN_WIDTH * (int)sizeof(uint32_t));
        SDL_RenderClear(g_renderer);
        SDL_RenderCopy(g_renderer, g_texture, NULL, NULL);
        SDL_RenderPresent(g_renderer);
        SDL_Delay(16);
    }

    if (abrir_menu) {
        /* El menu corre sobre ESTE frame y no vuelve hasta cerrarse: el
         * juego queda detenido donde estaba. */
        menu_open(&g_menu);
        menu_run(rgb);
        if (g_menu.dirty) {
            config_persist();
            cheats_persist();
            g_menu.dirty = 0;
            menu_apply_live();
        }
    }

    /* Aviso en pantalla mientras haya cheats activos. Solo aparece si los
     * hay, asi que a quien no los usa no le molesta nunca -- y a quien si,
     * le contesta de un vistazo la pregunta "estan puestos o no". */
    {
        int na = cheats_activos();
        if (na > 0) {
            char t[32];
            snprintf(t, sizeof(t), "CHEATS %d", na);
            font_draw((uint32_t *)rgb, GBA_SCREEN_WIDTH, GBA_SCREEN_HEIGHT,
                      4, GBA_SCREEN_HEIGHT - FONT_H - 4, t, 0xFFFF4040u, 1);
        }
    }

    fps_tick();
    if (g_cfg.show_fps) {
        char texto[32];
        snprintf(texto, sizeof(texto), "%.0f FPS%s", g_fps, g_turbo ? " TURBO" : "");
        font_draw((uint32_t *)rgb, GBA_SCREEN_WIDTH, GBA_SCREEN_HEIGHT,
                  4, 4, texto, 0xFF40FF40u, 1);
    }

    SDL_UpdateTexture(g_texture, NULL, rgb, GBA_SCREEN_WIDTH * (int)sizeof(uint32_t));
    SDL_RenderClear(g_renderer);
    SDL_RenderCopy(g_renderer, g_texture, NULL, NULL);
    SDL_RenderPresent(g_renderer);

    uint16_t keys = read_keys_from_keyboard();
    record_frame(keys);
    input_set_keys(keys);
    input_check_irq();

    /* Ritmo real: dormir hasta el proximo tick de 59.7275 Hz de pared,
     * no del reloj simulado de hardware (ese corre tan rapido como el
     * host pueda, sin este freno el juego pasaria frames en una
     * fraccion de segundo real). */
    /* Con turbo, el objetivo del proximo frame se acerca: el emulador corre
     * tantas veces mas rapido como diga la configuracion. El audio sigue
     * saliendo (acelerado); el anillo descarta lo que sobra, que es
     * exactamente para lo que esta esa rama. */
    double periodo = GBA_FRAME_MS;
    if (g_turbo && g_cfg.turbo_speed > 1) {
        periodo /= (double)g_cfg.turbo_speed;
    }
    g_next_frame_perf += (uint64_t)(periodo * (double)g_perf_freq / 1000.0);
    uint64_t now = SDL_GetPerformanceCounter();
    if (now < g_next_frame_perf) {
        uint64_t remaining_ticks = g_next_frame_perf - now;
        uint32_t ms = (uint32_t)(remaining_ticks * 1000 / g_perf_freq);
        if (ms > 0) {
            SDL_Delay(ms);
        }
    } else {
        /* Nos atrasamos (el host no llego a tiempo) -- no intentar
         * "ponerse al dia" saltando frames, solo resincronizar el
         * proximo objetivo al ahora real para no acumular atraso. */
        g_next_frame_perf = now;
        g_frames_late++;
    }

    /* Informe PERIODICO, no solo al salir: una partida se cierra con la X
     * de la ventana y el cierre ordenado puede no llegar a correr, asi
     * que un informe final solo no sirve de nada. Cada ~10 segundos
     * alcanza para ver si el problema es el colchon, la deriva o el
     * contenido, sin inundar el log. */
    if (++g_frame_count % 600u == 0u) {
        audio_report_stats();
    }
    /* Una sola vez, a los ~10 segundos: cuantas escrituras llevan hechas
     * los cheats. Responde la duda mas comun ("no me funciona") sin tener
     * que cerrar el juego para verlo: si el contador es cero, el cheat
     * esta apagado o su direccion se rechazo al cargar. */
    if (g_frame_count == 600u) {
        cheats_report();
    }

    /* Vuelca la partida cuando la rafaga de escrituras del juego termino. */
    save_tick();
}

void platform_shutdown(void) {
    /* Idempotente: save_flush_file() no hace nada si no quedo nada sucio,
     * asi que llamarlo aca ademas de en el SDL_QUIT es gratis y cubre
     * cualquier otra via de salida. */
    save_close();
    cheats_report();
    if (g_audio_device) {
        /* Desenganchar ANTES de cerrar: si el emulador siguiera
         * empujando muestras a un dispositivo cerrado, escribiria sobre
         * un buffer que ya no le pertenece a nadie. */
        audio_set_sample_hook(NULL);
        SDL_CloseAudioDevice(g_audio_device);
        g_audio_device = 0;
        audio_report_stats();
    }
    if (g_texture) { SDL_DestroyTexture(g_texture); g_texture = NULL; }
    if (g_renderer) { SDL_DestroyRenderer(g_renderer); g_renderer = NULL; }
    if (g_window) { SDL_DestroyWindow(g_window); g_window = NULL; }
    SDL_Quit();
}
