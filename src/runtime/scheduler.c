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

/* Direcciones reales de la ROM identificadas como rutinas de "esperar
 * una interrupcion ya ocurrida" que NO pasan por swi (ver scheduler.h).
 * FUN_0801f970: confirmado por evidencia cruzada (docs/DECISIONS.md
 * 2026-10-21) -- limpia bit0 de IWRAM 0x03001da0 y hace polling de ese
 * mismo bit, que FUN_0801f680 (handler real de VBlank) de verdad pone
 * en 1, con la misma convencion de bits ya confirmada para
 * VCount/HBlank/Timer0/Timer3 en docs/HARDWARE.md. */
static const uint32_t WAIT_PRIMITIVE_ADDRS[] = {
    UINT32_C(0x0801f970),
};
#define WAIT_PRIMITIVE_COUNT \
    (sizeof(WAIT_PRIMITIVE_ADDRS) / sizeof(WAIT_PRIMITIVE_ADDRS[0]))

int scheduler_is_wait_primitive(uint32_t addr) {
    for (size_t i = 0; i < WAIT_PRIMITIVE_COUNT; i++) {
        if (WAIT_PRIMITIVE_ADDRS[i] == addr) {
            return 1;
        }
    }
    return 0;
}

void scheduler_presync_if_wait_primitive(CpuState *cpu, uint32_t target) {
    if (scheduler_is_wait_primitive(target)) {
        /* Esto se inserta a mitad de una secuencia de polling real (sin
         * ningun bl/swi real en ese punto del codigo original -- ver
         * presync_addrs en tools/lifter/codegen.py), simulando una
         * interrupcion ASINCRONA real. En hardware real, una
         * interrupcion asincrona SIEMPRE preserva el contexto completo
         * de registros del codigo interrumpido (banking automatico de
         * CPU + el push/pop del propio handler) -- a diferencia de un
         * swi real (ver bios_set_vblank_wait_hook/scheduler_wait_vblank
         * sin este guardado), que SI puede destruir r0-r3/r12 segun la
         * convencion de llamada real de ARM (caller-saved), porque ahi
         * SI hay una "llamada" real en el codigo original. Por eso el
         * guardado/restauracion completo va ACA (especifico a este
         * mecanismo), no en scheduler_wait_vblank en si -- ver
         * docs/DECISIONS.md 2026-10-21 (bug real encontrado: sin esto,
         * el handler de IRQ real pisaba cpu->r3, usado por el loop de
         * FUN_0801f970 como constante propia entre iteraciones). */
        CpuState saved = *cpu;
        scheduler_wait_vblank(cpu);
        *cpu = saved;
    }
}
