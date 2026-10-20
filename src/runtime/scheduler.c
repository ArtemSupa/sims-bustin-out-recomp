#include "scheduler.h"
#include "ppu.h"
#include "timer.h"
#include "irq.h"

#include <stdio.h>
#include <stdlib.h>

/* Margen de seguridad: un VBlank real siempre llega dentro de una
 * vuelta completa de 228 lineas (si DISPSTAT/IE/IME de verdad dejan
 * pasar el IRQ, el cruce de linea real a 160 ocurre SIEMPRE,
 * independiente de esos bits -- ver nota mas abajo). Si esto se
 * dispara es un bug real del runtime (ppu_step dejo de avanzar), no un
 * caso de uso real a tolerar en silencio. */
#define VBLANK_WAIT_LINE_CAP (PPU_LINES_PER_FRAME + 16u)

void scheduler_wait_vblank(CpuState *cpu) {
    uint32_t last_line = ppu_current_line();
    for (uint32_t lines_advanced = 0; ; lines_advanced++) {
        if (lines_advanced > VBLANK_WAIT_LINE_CAP) {
            fprintf(stderr,
                "scheduler_wait_vblank: no se alcanzo VBlank en %u lineas "
                "-- esto es un bug real del runtime (ppu_step no avanza), "
                "no un timeout esperable\n",
                (unsigned)VBLANK_WAIT_LINE_CAP);
            abort();
        }

        ppu_step(PPU_CYCLES_PER_LINE);
        timer_step(PPU_CYCLES_PER_LINE);

        /* Atiende CUALQUIER IRQ real que haya quedado pendiente en esta
         * linea (no solo VBlank) -- igual que la CPU real, que despierta
         * ante cualquier interrupcion habilitada mientras espera, no
         * solo la que el llamador de VBlankIntrWait tiene en mente. */
        if (irq_pending()) {
            irq_service(cpu);
        }

        uint32_t line = ppu_current_line();
        /* El cruce estructural a la linea 160 ocurre siempre, lo haya
         * habilitado o no el juego como IRQ real (DISPSTAT bit3/IE
         * bit0) -- a proposito NO se reproduce el cuelgue real de
         * hardware que ocurriria si un juego llamara VBlankIntrWait sin
         * haber habilitado ese IRQ antes (bug real de juego, sin
         * llamador real que lo dispare en esta ROM, ver
         * docs/DECISIONS.md). */
        if (last_line != PPU_VISIBLE_LINES && line == PPU_VISIBLE_LINES) {
            return;
        }
        last_line = line;
    }
}
