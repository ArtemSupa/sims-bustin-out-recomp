#include <stdio.h>
#include <stdlib.h>

#include <SDL.h>

#include "sdl_platform.h"
#include "bg_render.h" /* GBA_SCREEN_WIDTH/HEIGHT */
#include "compositor.h"
#include "input.h"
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

void platform_init(const char *window_title) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "platform_init: SDL_Init fallo: %s\n", SDL_GetError());
        exit(1);
    }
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

    input_set_keys(read_keys_from_keyboard());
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
    if (g_texture) { SDL_DestroyTexture(g_texture); g_texture = NULL; }
    if (g_renderer) { SDL_DestroyRenderer(g_renderer); g_renderer = NULL; }
    if (g_window) { SDL_DestroyWindow(g_window); g_window = NULL; }
    SDL_Quit();
}
