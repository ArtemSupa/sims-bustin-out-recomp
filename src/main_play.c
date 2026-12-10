/* Primer build jugable (Fase 6 adelantada parcialmente -- ver
 * docs/DECISIONS.md): arranca func_08000000 (entry point real) sobre
 * el runtime completo (bus/DMA/IRQ/timers/PPU/BIOS/save/audio), con
 * una ventana SDL2 real en vez del arnes de tests de Fase 5
 * (tests/runtime/test_boot.c). Mismo patron de inicializacion que ese
 * arnes (scheduler_tick como hook de ciclos, presync de dispatch,
 * SWI real de VBlankIntrWait) -- la diferencia real es que
 * scheduler_set_frame_hook() ahora presenta a una ventana real y lee
 * el teclado real, en vez de volcar bytes a disco. */
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "bios.h"
#include "scheduler.h"
#include "dispatch_hook.h"
#include "cycle_hook.h"
#include "sdl_platform.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

extern void func_08000000(CpuState *cpu);

static void vblank_wait_hook(CpuState *cpu) {
    scheduler_wait_vblank(cpu);
}

/* El cuerpo real del programa, separado de main().
 *
 * POR QUE SEPARADO: en Android el punto de entrada no es main(). SDL
 * arranca desde Java y espera una funcion `SDL_main`, asi que ahi el
 * main() real lo pone src/platform/android_entry.c. Si este archivo
 * definiera main() incondicionalmente habria dos, y el `#ifdef
 * __ANDROID__` iria aca, fuera de src/platform/, que es justo lo que
 * CLAUDE.md (principio 4) no quiere. Con el cuerpo en sims_main() cada
 * plataforma pone su entrada donde corresponde y este archivo no sabe en
 * cual esta corriendo. */
int sims_main(int argc, char **argv) {
    const char *rom_path = (argc > 1) ? argv[1] : ROM_PATH;

    if (bus_init(rom_path) != 0) {
        fprintf(stderr, "No se pudo cargar la ROM: %s\n", rom_path);
        return 1;
    }

    bios_set_vblank_wait_hook(vblank_wait_hook);
    dispatch_set_presync_hook(scheduler_presync_if_wait_primitive);
    cycle_set_tick_hook(scheduler_tick);

    platform_init("The Sims: Bustin' Out (recomp)", rom_path);

    /* La pantalla de inicio va ANTES del juego y no vuelve hasta que se
     * elige JUGAR. Tiene que ser despues de platform_init() (necesita la
     * ventana y la configuracion ya cargada) y antes de func_08000000:
     * varias opciones solo se aplican al arrancar, y cambiarlas con el
     * juego ya corriendo no haria nada. */
    platform_run_launcher();

    scheduler_set_frame_hook(platform_present_and_poll);

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u; /* stack System/User real, misma convencion que test_boot.c */

    func_08000000(&cpu);

    /* func_08000000 real nunca retorna (ningun main() de GBA vuelve a
     * la BIOS) -- la unica salida real es platform_present_and_poll()
     * llamando exit() ante un SDL_QUIT. Llegar aca es un bug real. */
    fprintf(stderr, "func_08000000 retorno inesperadamente\n");
    platform_shutdown();
    bus_shutdown();
    return 1;
}

/* En escritorio la entrada es main() a secas. En Android la pone
 * src/platform/android_entry.c (ver arriba), y ese build define
 * SIMS_NO_MAIN para que no haya dos. */
#ifndef SIMS_NO_MAIN
int main(int argc, char **argv) {
    return sims_main(argc, argv);
}
#endif
