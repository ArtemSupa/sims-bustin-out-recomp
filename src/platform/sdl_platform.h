#ifndef RECOMP_SDL_PLATFORM_H
#define RECOMP_SDL_PLATFORM_H

#include "cpu.h"

/* Capa de plataforma (Fase 6, adelantada parcialmente -- ver
 * docs/DECISIONS.md): primer main loop real, SDL2 como unica
 * dependencia externa (CLAUDE.md principio 4). Mapea el framebuffer
 * real (compositor_render_frame(), BGR555) a una ventana, lee el
 * teclado real del sistema operativo hacia input_set_keys(), y
 * mantiene el ritmo real de 59.7275 Hz del GBA (GBATEK: 16.78 MHz /
 * 280896 ciclos por frame) via un reloj de pared, no el reloj
 * simulado de hardware (que corre tan rapido como el CPU anfitrion
 * pueda, sin este freno quedaria imposible de jugar). */

/* Crea la ventana/renderer/textura real. Aborta el proceso con un
 * mensaje si SDL no pudo inicializarse -- no hay forma razonable de
 * seguir sin una ventana en un build pensado para jugar. */
/* `rom_path` se usa para derivar la ruta del .sav de la partida
 * (rom/baserom.gba -> rom/baserom.sav); `SIMS_SAVE` la cambia. */
void platform_init(const char *window_title, const char *rom_path);

/* Muestra la pantalla de inicio y no vuelve hasta que el usuario elige
 * JUGAR. Si elige salir, termina el proceso.
 *
 * Se llama DESPUES de platform_init() y ANTES de arrancar el juego: hay
 * opciones que solo tienen efecto al arrancar (la escala de ventana,
 * prender o apagar el audio, que mods se aplican), y en un telefono es
 * ademas la unica forma de llegar a la configuracion sin tener ya algo
 * en pantalla que tocar. */
void platform_run_launcher(void);

/* Firma exacta de SchedulerFrameHook (scheduler.h): se registra
 * directo con scheduler_set_frame_hook(), se llama una vez por cada
 * VBlank NATURAL real -- el mismo punto que ya usa test_boot.c para
 * sus volcados de traza, acá usado para presentar el frame real,
 * sondear input, y pausar hasta el próximo tick de reloj de pared. */
void platform_present_and_poll(CpuState *cpu);

/* Libera ventana/renderer/textura y hace SDL_Quit(). */
void platform_shutdown(void);

#endif /* RECOMP_SDL_PLATFORM_H */
