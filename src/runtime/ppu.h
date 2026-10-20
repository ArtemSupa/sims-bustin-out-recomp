#ifndef RECOMP_PPU_H
#define RECOMP_PPU_H

#include <stdint.h>

/* Timing real de la PPU (sexto subsistema de la Fase 4, "PPU"). Primer
 * corte: el contador de scanline/dot real (VCOUNT/DISPSTAT) y el
 * disparo de VBlank/HBlank/VCount-match -- la pieza que IRQ y DMA
 * dejaron explícitamente deferida ("no existe ningún contador de
 * scanline todavía", ver docs/HARDWARE.md de esos dos subsistemas).
 * La renderización real de píxeles (fondos, sprites, blend, ventanas)
 * es un bloque mucho más grande, deliberadamente FUERA de este primer
 * corte -- ver docs/DECISIONS.md (2026-10-19).
 *
 * Direcciones reales (GBATEK "LCD I/O Registers"):
 *   DISPCNT  0x04000000 (modo de video, capas activas -- todavía no
 *            leído por nada de este archivo, es trabajo de la
 *            renderización real)
 *   DISPSTAT 0x04000004 (bit0 VBlank flag, bit1 HBlank flag, bit2
 *            VCount-match flag -- las 3 de solo lectura, hardware las
 *            mantiene; bit3/4/5 habilitadores de IRQ; bits8-15 línea
 *            objetivo para el VCount-match -- estas 5 SÍ las escribe
 *            el software)
 *   VCOUNT   0x04000006 (línea actual, 0-227, solo lectura)
 *
 * Timing real (GBATEK): 4 ciclos de CPU por "dot", 308 dots por línea
 * (240 visibles + 68 de HBlank) = 1232 ciclos/línea; 228 líneas/frame
 * (160 visibles + 68 de VBlank) = 280896 ciclos/frame ≈ 59.73 Hz a
 * 16.78 MHz. Quirk real documentado: la bandera de VBlank está
 * prendida en las líneas 160-226, pero NO en la 227 (la última línea
 * del frame "no cuenta" como VBlank en hardware real).
 */
#define REG_DISPCNT  UINT32_C(0x04000000)
#define REG_DISPSTAT UINT32_C(0x04000004)
#define REG_VCOUNT   UINT32_C(0x04000006)

#define DISPSTAT_VBLANK_FLAG    UINT16_C(0x0001)
#define DISPSTAT_HBLANK_FLAG    UINT16_C(0x0002)
#define DISPSTAT_VCOUNT_FLAG    UINT16_C(0x0004)
#define DISPSTAT_VBLANK_IRQ_EN  UINT16_C(0x0008)
#define DISPSTAT_HBLANK_IRQ_EN  UINT16_C(0x0010)
#define DISPSTAT_VCOUNT_IRQ_EN  UINT16_C(0x0020)
#define DISPSTAT_VCOUNT_SHIFT   8u

#define PPU_CYCLES_PER_LINE    UINT32_C(1232)
#define PPU_LINES_PER_FRAME    UINT32_C(228)
#define PPU_VISIBLE_LINES      UINT32_C(160)
#define PPU_HBLANK_START_CYCLE UINT32_C(960)
#define PPU_CYCLES_PER_FRAME   (PPU_CYCLES_PER_LINE * PPU_LINES_PER_FRAME)

/* Avanza el timing real por `cycles` ciclos de CPU, cruzando tantos
 * limites de HBlank/línea/VBlank como corresponda (no asume que
 * `cycles` cabe en una sola línea). Nada la llama todavía de forma
 * automática -- no existe ningún main loop que cuente ciclos reales de
 * ejecución (Fase 5), mismo patrón que timer_step()/dma. */
void ppu_step(uint32_t cycles);

/* Línea actual (0-227), para que los tests puedan verificar sin tener
 * que leer VCOUNT por el bus. */
uint32_t ppu_current_line(void);

#endif /* RECOMP_PPU_H */
