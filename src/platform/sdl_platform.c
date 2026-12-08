#include <stdio.h>
#include <stdlib.h>

#include <SDL.h>

#include "sdl_platform.h"
#include "bg_render.h" /* GBA_SCREEN_WIDTH/HEIGHT */
#include "compositor.h"
#include "input.h"
#include "audio.h"
#include "bus.h"

#define SCALE 3

/* Escala real del reloj del GBA (GBATEK): 16.78 MHz / 280896 ciclos
 * por frame = 59.7275 Hz -- de ahi el periodo real en milisegundos. */
#define GBA_FRAME_MS (1000.0 / 59.7275)

static SDL_Window *g_window = NULL;
static SDL_Renderer *g_renderer = NULL;
static SDL_Texture *g_texture = NULL;
static uint64_t g_perf_freq = 0;
static uint64_t g_next_frame_perf = 0;

/* ------------------------------------------------------------------ */
/* Salida de audio                                                     */
/* ------------------------------------------------------------------ */
/* El runtime YA emulaba el audio del GBA entero (FIFO, timers, DMA --
 * ver src/runtime/audio.c, cerrado en la Fase 4) y producia muestras
 * correctas: medido, ~16.274 Hz durante el juego, practicamente la
 * frecuencia estandar de 16.384 Hz del motor de sonido. Lo que faltaba
 * era que alguien las escuchara: `SDL_Init` pedia solo SDL_INIT_VIDEO y
 * no habia ningun dispositivo de audio abierto en todo el proyecto, asi
 * que cada muestra se calculaba y se tiraba. De ahi que nunca se oyera
 * nada.
 *
 * `audio_set_sample_hook()` entrega una muestra por tick real del reloj
 * de muestreo del juego. Esto las guarda en un buffer circular que el
 * callback de SDL (que corre en OTRO hilo) va consumiendo.
 *
 * Sobre el desfase de ritmo: la frecuencia la fija el juego con su
 * timer, no nosotros, y ademas el emulador no corre exactamente al
 * ritmo del dispositivo de audio. Eso hace que el buffer tienda a
 * llenarse o vaciarse despacio. Se maneja de la forma simple y honesta:
 * si se llena, se descarta la muestra mas vieja; si se vacia, el
 * callback repite la ultima muestra en vez de meter silencio (un cero
 * de golpe suena como un chasquido). No es resampleo de verdad -- es el
 * minimo para que se escuche, y queda anotado como tal. */
#define AUDIO_RING_SIZE 16384u  /* potencia de 2: el modulo es un AND */
#define AUDIO_RING_MASK (AUDIO_RING_SIZE - 1u)

/* Dos muestras por posicion: el GBA es estereo de verdad (ver
 * audio_mix_output_lr en src/runtime/audio.h). Los indices cuentan
 * CUADROS estereo, no muestras sueltas. */
static int16_t g_audio_ring[AUDIO_RING_SIZE][2];
static volatile uint32_t g_audio_write = 0; /* lo mueve el hilo del emulador */
static volatile uint32_t g_audio_read  = 0; /* lo mueve el hilo de SDL */
static SDL_AudioDeviceID g_audio_device = 0;
static int16_t g_audio_last[2] = {0, 0};

/* Frecuencia pedida: la real medida del juego. Si el dispositivo no la
 * soporta, SDL convierte por su cuenta (no se pasa
 * ALLOW_FREQUENCY_CHANGE justamente para que lo haga el). */
#define AUDIO_HZ 16384

static void audio_sample_from_emulator(uint16_t left, uint16_t right) {
    /* Los dos lados vienen como el valor de 10 bits SIN signo del DAC
     * real (0..0x3FF, con 0x200 como punto medio por SOUNDBIAS). Se
     * centran en cero y se escalan a 16 bits con signo. */
    int16_t pcm_l = (int16_t)(((int32_t)left - 0x200) * 64);
    int16_t pcm_r = (int16_t)(((int32_t)right - 0x200) * 64);

    uint32_t w = g_audio_write;
    uint32_t next = (w + 1u) & AUDIO_RING_MASK;
    if (next == g_audio_read) {
        /* Buffer lleno: el emulador va mas rapido que el dispositivo.
         * Se descarta la muestra mas vieja para no bloquear nunca el
         * hilo del juego. */
        g_audio_read = (g_audio_read + 1u) & AUDIO_RING_MASK;
    }
    g_audio_ring[w][0] = pcm_l;
    g_audio_ring[w][1] = pcm_r;
    g_audio_write = next;
}

static void SDLCALL audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    int16_t *out = (int16_t *)stream;
    int frames = len / (int)(2 * sizeof(int16_t));
    for (int i = 0; i < frames; i++) {
        uint32_t r = g_audio_read;
        if (r != g_audio_write) {
            g_audio_last[0] = g_audio_ring[r][0];
            g_audio_last[1] = g_audio_ring[r][1];
            g_audio_read = (r + 1u) & AUDIO_RING_MASK;
        }
        /* Sin datos: sostener el ultimo cuadro, no chasquear con un cero. */
        out[i * 2 + 0] = g_audio_last[0];
        out[i * 2 + 1] = g_audio_last[1];
    }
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
    if (env && env[0] == '0') {
        return;
    }
    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq = AUDIO_HZ;
    want.format = AUDIO_S16SYS;
    want.channels = 2; /* el GBA es estereo de verdad, ver audio_mix_output_lr */
    want.samples = 1024;
    want.callback = audio_callback;

    SDL_AudioSpec have;
    g_audio_device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_audio_device == 0) {
        fprintf(stderr, "sin audio: SDL_OpenAudioDevice fallo (%s) -- el juego "
                        "corre igual, mudo\n", SDL_GetError());
        return;
    }
    audio_set_sample_hook(audio_sample_from_emulator);
    SDL_PauseAudioDevice(g_audio_device, 0);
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

void platform_init(const char *window_title) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "platform_init: SDL_Init fallo: %s\n", SDL_GetError());
        exit(1);
    }
    record_open();
    audio_open();
    g_window = SDL_CreateWindow(window_title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        GBA_SCREEN_WIDTH * SCALE, GBA_SCREEN_HEIGHT * SCALE, SDL_WINDOW_SHOWN);
    if (!g_window) {
        fprintf(stderr, "platform_init: SDL_CreateWindow fallo: %s\n", SDL_GetError());
        exit(1);
    }
    g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_ACCELERATED);
    if (!g_renderer) {
        fprintf(stderr, "platform_init: SDL_CreateRenderer fallo: %s\n", SDL_GetError());
        exit(1);
    }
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
    if (keys[SDL_SCANCODE_UP])        mask |= KEY_UP;
    if (keys[SDL_SCANCODE_DOWN])      mask |= KEY_DOWN;
    if (keys[SDL_SCANCODE_LEFT])      mask |= KEY_LEFT;
    if (keys[SDL_SCANCODE_RIGHT])     mask |= KEY_RIGHT;
    if (keys[SDL_SCANCODE_Z])         mask |= KEY_A;
    if (keys[SDL_SCANCODE_X])         mask |= KEY_B;
    if (keys[SDL_SCANCODE_RETURN])    mask |= KEY_START;
    if (keys[SDL_SCANCODE_BACKSPACE]) mask |= KEY_SELECT;
    if (keys[SDL_SCANCODE_A])         mask |= KEY_L;
    if (keys[SDL_SCANCODE_S])         mask |= KEY_R;
    return mask;
}

void platform_present_and_poll(CpuState *cpu) {
    (void)cpu;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            platform_shutdown();
            bus_shutdown();
            exit(0);
        }
    }

    static uint16_t fb[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
    compositor_render_frame(fb);

    static uint32_t rgb[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            rgb[y][x] = bgr555_to_rgb888(fb[y][x]);
        }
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
    g_next_frame_perf += (uint64_t)(GBA_FRAME_MS * (double)g_perf_freq / 1000.0);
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
    }
}

void platform_shutdown(void) {
    if (g_audio_device) {
        /* Desenganchar ANTES de cerrar: si el emulador siguiera
         * empujando muestras a un dispositivo cerrado, escribiria sobre
         * un buffer que ya no le pertenece a nadie. */
        audio_set_sample_hook(NULL);
        SDL_CloseAudioDevice(g_audio_device);
        g_audio_device = 0;
    }
    if (g_texture) { SDL_DestroyTexture(g_texture); g_texture = NULL; }
    if (g_renderer) { SDL_DestroyRenderer(g_renderer); g_renderer = NULL; }
    if (g_window) { SDL_DestroyWindow(g_window); g_window = NULL; }
    SDL_Quit();
}
