#include "window.h"
#include "ppu.h"
#include "bus.h"

#include <stdio.h>
#include <string.h>

/* Lado derecho/inferior efectivo de una ventana (GBATEK): "Garbage
 * values of X2>240 or X1>X2 are interpreted as X2=240" (y lo mismo con
 * Y2>160 -> Y2=160). No es un caso raro de laboratorio: este juego
 * escribe de verdad valores como WIN1H=0x1100 (x1=17, x2=0), que caen
 * justo en la regla de X1>X2. */
static uint32_t effective_end(uint32_t start, uint32_t end, uint32_t limit) {
    if (end > limit || start > end) {
        return limit;
    }
    return end;
}

static int inside(uint32_t v, uint32_t start, uint32_t end) {
    return v >= start && v < end;
}

void window_build_mask(uint8_t mask[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]) {
    uint16_t dispcnt = mem_read16(REG_DISPCNT);
    int win0_on = (dispcnt & DISPCNT_WIN0) != 0;
    int win1_on = (dispcnt & DISPCNT_WIN1) != 0;

    if (dispcnt & DISPCNT_OBJWIN) {
        static int warned = 0;
        if (!warned) {
            warned = 1;
            fprintf(stderr,
                    "window: DISPCNT pide la OBJ-window (bit15), no implementada "
                    "-- se la ignora (ver src/runtime/window.h)\n");
        }
    }

    if (!win0_on && !win1_on) {
        /* Camino comun: sin ventanas, todo visible. memset en vez de
         * recorrer pixel por pixel. */
        memset(mask, WIN_MASK_ALL, (size_t)GBA_SCREEN_HEIGHT * GBA_SCREEN_WIDTH);
        return;
    }

    uint16_t winin  = mem_read16(REG_WININ);
    uint16_t winout = mem_read16(REG_WINOUT);
    uint8_t in0  = (uint8_t)(winin & WIN_MASK_ALL);
    uint8_t in1  = (uint8_t)((winin >> 8) & WIN_MASK_ALL);
    uint8_t outs = (uint8_t)(winout & WIN_MASK_ALL);

    uint16_t w0h = mem_read16(REG_WIN0H), w0v = mem_read16(REG_WIN0V);
    uint16_t w1h = mem_read16(REG_WIN1H), w1v = mem_read16(REG_WIN1V);

    uint32_t x0a = (uint32_t)(w0h >> 8), x0b = (uint32_t)(w0h & 0xFFu);
    uint32_t y0a = (uint32_t)(w0v >> 8), y0b = (uint32_t)(w0v & 0xFFu);
    uint32_t x1a = (uint32_t)(w1h >> 8), x1b = (uint32_t)(w1h & 0xFFu);
    uint32_t y1a = (uint32_t)(w1v >> 8), y1b = (uint32_t)(w1v & 0xFFu);

    x0b = effective_end(x0a, x0b, (uint32_t)GBA_SCREEN_WIDTH);
    y0b = effective_end(y0a, y0b, (uint32_t)GBA_SCREEN_HEIGHT);
    x1b = effective_end(x1a, x1b, (uint32_t)GBA_SCREEN_WIDTH);
    y1b = effective_end(y1a, y1b, (uint32_t)GBA_SCREEN_HEIGHT);

    for (uint32_t y = 0; y < (uint32_t)GBA_SCREEN_HEIGHT; y++) {
        int in_y0 = win0_on && inside(y, y0a, y0b);
        int in_y1 = win1_on && inside(y, y1a, y1b);
        for (uint32_t x = 0; x < (uint32_t)GBA_SCREEN_WIDTH; x++) {
            /* Prioridad real (GBATEK): WIN0 gana sobre WIN1, y WIN1
             * sobre "afuera". */
            uint8_t m;
            if (in_y0 && inside(x, x0a, x0b)) {
                m = in0;
            } else if (in_y1 && inside(x, x1a, x1b)) {
                m = in1;
            } else {
                m = outs;
            }
            mask[y][x] = m;
        }
    }
}
