/* Test funcional del timing real de la PPU (src/runtime/ppu.c, sexto
 * subsistema de la Fase 4 -- primer corte: SOLO el contador de
 * scanline/dot y el disparo de VBlank/HBlank/VCount-match. La
 * renderización real de píxeles queda deliberadamente fuera, ver
 * docs/HARDWARE.md y docs/DECISIONS.md 2026-10-19).
 *
 * Cierra dos cosas que IRQ y DMA dejaron explícitamente deferidas:
 * disparo automático de VBlank/HBlank/VCount-match (antes solo
 * `irq_raise()` manual), y los modos de inicio VBlank/HBlank del
 * motor de DMA (antes "armados pero inertes").
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "ppu.h"
#include "irq.h"
#include "dma.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

static int g_failures = 0;
#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        uint32_t a_ = (uint32_t)(actual);                                    \
        uint32_t e_ = (uint32_t)(expected);                                  \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=0x%08X, esperado=0x%08X)\n", desc, a_, e_); \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);

    /* --- Escenario 1: HBlank dentro de la primera línea. --- */
    mem_write16(REG_IME, 1u);
    mem_write16(REG_IE, (uint16_t)(IRQ_HBLANK | IRQ_VBLANK | IRQ_VCOUNT));
    mem_write16(REG_DISPSTAT, DISPSTAT_HBLANK_IRQ_EN);

    CHECK("VCOUNT arranca en 0", ppu_current_line(), 0u);
    ppu_step(959u); /* un ciclo antes del limite real de HBlank (960) */
    CHECK("HBlank todavia NO prendido a los 959 ciclos",
          mem_read16(REG_DISPSTAT) & DISPSTAT_HBLANK_FLAG, 0u);
    CHECK("VCOUNT sigue en 0", ppu_current_line(), 0u);

    ppu_step(1u); /* cruza exactamente el limite de HBlank (960) */
    CHECK("HBlank prendido justo al llegar a 960 ciclos",
          mem_read16(REG_DISPSTAT) & DISPSTAT_HBLANK_FLAG, DISPSTAT_HBLANK_FLAG);
    CHECK("IRQ de HBlank levantada", mem_read16(REG_IF) & IRQ_HBLANK, IRQ_HBLANK);
    mem_write16(REG_IF, 0xFFFFu); /* ack */

    ppu_step(272u); /* completa la linea (1232 ciclos totales) */
    CHECK("HBlank se apaga al empezar la linea siguiente",
          mem_read16(REG_DISPSTAT) & DISPSTAT_HBLANK_FLAG, 0u);
    CHECK("VCOUNT avanzo a 1", ppu_current_line(), 1u);

    /* --- Escenario 2: VBlank real al llegar a la linea 160, y el
     * quirk real de que la linea 227 NO cuenta como VBlank. --- */
    mem_write16(REG_IF, 0xFFFFu);
    mem_write16(REG_DISPSTAT, (uint16_t)(DISPSTAT_VBLANK_IRQ_EN)); /* reinicia flags, deja solo VBlank IRQ habilitada */
    /* Ya estamos en la linea 1 (159 lineas mas hasta la 160). */
    ppu_step(PPU_CYCLES_PER_LINE * 159u);
    CHECK("llego a la linea 160", ppu_current_line(), 160u);
    CHECK("VBlank prendido en la linea 160",
          mem_read16(REG_DISPSTAT) & DISPSTAT_VBLANK_FLAG, DISPSTAT_VBLANK_FLAG);
    CHECK("IRQ de VBlank levantada al ENTRAR (una sola vez)",
          mem_read16(REG_IF) & IRQ_VBLANK, IRQ_VBLANK);
    mem_write16(REG_IF, 0xFFFFu);

    ppu_step(PPU_CYCLES_PER_LINE * 66u); /* 160 -> 226 */
    CHECK("llego a la linea 226", ppu_current_line(), 226u);
    CHECK("VBlank sigue prendido en la linea 226",
          mem_read16(REG_DISPSTAT) & DISPSTAT_VBLANK_FLAG, DISPSTAT_VBLANK_FLAG);

    ppu_step(PPU_CYCLES_PER_LINE); /* 226 -> 227 */
    CHECK("llego a la linea 227", ppu_current_line(), 227u);
    CHECK("quirk real: VBlank se apaga en la linea 227 (la ultima del frame)",
          mem_read16(REG_DISPSTAT) & DISPSTAT_VBLANK_FLAG, 0u);

    ppu_step(PPU_CYCLES_PER_LINE); /* 227 -> 0 (nuevo frame) */
    CHECK("VCOUNT da la vuelta a 0 en el frame siguiente", ppu_current_line(), 0u);
    CHECK("IF no tiene otro ack de VBlank (no se re-disparo durante 160-226)",
          mem_read16(REG_IF) & IRQ_VBLANK, 0u);

    /* --- Escenario 3: VCount-match. --- */
    mem_write16(REG_IF, 0xFFFFu);
    mem_write16(REG_DISPSTAT, (uint16_t)(DISPSTAT_VCOUNT_IRQ_EN | (5u << DISPSTAT_VCOUNT_SHIFT)));
    ppu_step(PPU_CYCLES_PER_LINE * 5u); /* 0 -> 5 */
    CHECK("llego a la linea objetivo (5)", ppu_current_line(), 5u);
    CHECK("bandera de VCount-match prendida", mem_read16(REG_DISPSTAT) & DISPSTAT_VCOUNT_FLAG, DISPSTAT_VCOUNT_FLAG);
    CHECK("IRQ de VCount levantada", mem_read16(REG_IF) & IRQ_VCOUNT, IRQ_VCOUNT);
    ppu_step(PPU_CYCLES_PER_LINE); /* 5 -> 6, se aleja del objetivo */
    CHECK("bandera de VCount-match se apaga fuera de la linea objetivo",
          mem_read16(REG_DISPSTAT) & DISPSTAT_VCOUNT_FLAG, 0u);

    /* --- Escenario 4: integracion real con el motor de DMA, timing
     * HBlank con repeat (se dispara TODAS las lineas hasta que se
     * desactive a mano). --- */
    mem_write16(REG_DISPSTAT, 0u);
    const uint32_t src = 0x02000000u, dst = 0x02001000u;
    mem_write32(src, 0u);
    mem_write32(REG_DMA0SAD, src);
    mem_write32(REG_DMA0DAD, dst);
    mem_write32(REG_DMA0CNT_L, 1u);
    mem_write16(REG_DMA0CNT_H,
                (uint16_t)(DMA_CNTH_ENABLE | DMA_CNTH_REPEAT | DMA_CNTH_32BIT |
                           (2u << DMA_CNTH_TIMING_SHIFT)));
    check_true("DMA0 con timing HBlank NO se disparo al escribir (queda armado)",
               mem_read16(REG_DMA0CNT_H) & DMA_CNTH_ENABLE);

    mem_write32(src, 0xAAAAAAAAu);
    mem_write32(dst, 0u);
    ppu_step(PPU_CYCLES_PER_LINE); /* cruza un HBlank real */
    CHECK("DMA0 (timing HBlank) SI se disparo al entrar a HBlank", mem_read32(dst), 0xAAAAAAAAu);
    check_true("DMA0 sigue habilitado (repeat)", mem_read16(REG_DMA0CNT_H) & DMA_CNTH_ENABLE);

    mem_write32(src, 0x55555555u);
    mem_write32(dst, 0u);
    ppu_step(PPU_CYCLES_PER_LINE); /* otro HBlank: vuelve a dispararse (repeat real) */
    CHECK("DMA0 se volvio a disparar en el HBlank siguiente (repeat real)",
          mem_read32(dst), 0x55555555u);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: timing real de la PPU -- HBlank/VBlank/VCount-match "
               "con el quirk real de la linea 227, e integracion real con "
               "el motor de DMA (timing HBlank con repeat)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
