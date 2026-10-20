#include "ppu.h"
#include "bus.h"
#include "irq.h"
#include "dma.h"

static uint32_t g_frame_cycle = 0; /* 0..PPU_CYCLES_PER_FRAME-1 */
static int g_in_hblank = 0;

uint32_t ppu_current_line(void) {
    return g_frame_cycle / PPU_CYCLES_PER_LINE;
}

static void set_dispstat_bit(uint16_t mask, int value) {
    uint16_t v = mem_read16(REG_DISPSTAT);
    if (value) {
        v = (uint16_t)(v | mask);
    } else {
        v = (uint16_t)(v & ~mask);
    }
    mem_write16(REG_DISPSTAT, v);
}

static void update_vcount(uint32_t line) {
    mem_write16(REG_VCOUNT, (uint16_t)line);
    uint16_t dispstat = mem_read16(REG_DISPSTAT);
    uint32_t target = (uint32_t)(dispstat >> DISPSTAT_VCOUNT_SHIFT) & 0xFFu;
    int match = (line == target);
    set_dispstat_bit(DISPSTAT_VCOUNT_FLAG, match);
    if (match && (dispstat & DISPSTAT_VCOUNT_IRQ_EN)) {
        irq_raise(IRQ_VCOUNT);
    }
}

static void enter_hblank(void) {
    uint16_t dispstat = mem_read16(REG_DISPSTAT);
    set_dispstat_bit(DISPSTAT_HBLANK_FLAG, 1);
    if (dispstat & DISPSTAT_HBLANK_IRQ_EN) {
        irq_raise(IRQ_HBLANK);
    }
    dma_trigger_timing(2u); /* HBlank: una vez por línea, las 228 */
}

static void advance_line(void) {
    set_dispstat_bit(DISPSTAT_HBLANK_FLAG, 0);

    /* g_frame_cycle ya fue actualizado por ppu_step() ANTES de llamar
     * a esta función (el incremento pasa justo antes del `if` que
     * despacha a enter_hblank()/advance_line()) -- asi que
     * ppu_current_line() ya refleja la línea NUEVA directamente, sin
     * sumar nada más. Bug real encontrado por el primer test: sumar
     * "+1" de más acá duplicaba el avance de línea para TODA decisión
     * de VBlank/VCount-match (quedaban calculadas una línea adelantadas
     * respecto de lo que de verdad reportaba ppu_current_line()) --
     * ver docs/DECISIONS.md (2026-10-19). */
    uint32_t line = ppu_current_line();
    /* Quirk real (GBATEK): la bandera de VBlank está prendida en las
     * líneas 160-226, pero NO en la 227 (la última línea del frame). */
    int in_vblank = (line >= PPU_VISIBLE_LINES) && (line != PPU_LINES_PER_FRAME - 1u);

    uint16_t dispstat_before = mem_read16(REG_DISPSTAT);
    int was_vblank = (dispstat_before & DISPSTAT_VBLANK_FLAG) != 0;
    set_dispstat_bit(DISPSTAT_VBLANK_FLAG, in_vblank);

    if (in_vblank && !was_vblank) {
        if (dispstat_before & DISPSTAT_VBLANK_IRQ_EN) {
            irq_raise(IRQ_VBLANK);
        }
        dma_trigger_timing(1u); /* VBlank: una sola vez por frame, al entrar */
    }

    update_vcount(line);
}

void ppu_step(uint32_t cycles) {
    while (cycles > 0u) {
        uint32_t cycle_in_line = g_frame_cycle % PPU_CYCLES_PER_LINE;
        uint32_t next_boundary = g_in_hblank ? PPU_CYCLES_PER_LINE : PPU_HBLANK_START_CYCLE;
        uint32_t dist = next_boundary - cycle_in_line;
        uint32_t step = (dist < cycles) ? dist : cycles;

        g_frame_cycle = (g_frame_cycle + step) % PPU_CYCLES_PER_FRAME;
        cycles -= step;

        if (step == dist) {
            if (!g_in_hblank) {
                enter_hblank();
                g_in_hblank = 1;
            } else {
                advance_line();
                g_in_hblank = 0;
            }
        }
    }
}
