#include "font.h"

#include <string.h>

/* Cada glifo son 5 filas de 3 pixeles. Se escriben con '#' y '.' a
 * proposito: asi se revisa la fuente MIRANDOLA, que es la unica forma
 * practica de ver que una letra esta mal dibujada. Se convierten a bits en
 * la primera consulta. */
typedef struct {
    char ch;
    const char *rows[FONT_H];
} GlyphArt;

static const GlyphArt ART[] = {
    { ' ', { "...", "...", "...", "...", "..." } },
    { 'A', { ".#.", "#.#", "###", "#.#", "#.#" } },
    { 'B', { "##.", "#.#", "##.", "#.#", "##." } },
    { 'C', { ".##", "#..", "#..", "#..", ".##" } },
    { 'D', { "##.", "#.#", "#.#", "#.#", "##." } },
    { 'E', { "###", "#..", "##.", "#..", "###" } },
    { 'F', { "###", "#..", "##.", "#..", "#.." } },
    { 'G', { ".##", "#..", "#.#", "#.#", ".##" } },
    { 'H', { "#.#", "#.#", "###", "#.#", "#.#" } },
    { 'I', { "###", ".#.", ".#.", ".#.", "###" } },
    { 'J', { "..#", "..#", "..#", "#.#", ".#." } },
    { 'K', { "#.#", "#.#", "##.", "#.#", "#.#" } },
    { 'L', { "#..", "#..", "#..", "#..", "###" } },
    { 'M', { "#.#", "###", "###", "#.#", "#.#" } },
    { 'N', { "##.", "#.#", "#.#", "#.#", "#.#" } },
    { 'O', { ".#.", "#.#", "#.#", "#.#", ".#." } },
    { 'P', { "##.", "#.#", "##.", "#..", "#.." } },
    { 'Q', { ".#.", "#.#", "#.#", "###", "..#" } },
    { 'R', { "##.", "#.#", "##.", "#.#", "#.#" } },
    { 'S', { ".##", "#..", ".#.", "..#", "##." } },
    { 'T', { "###", ".#.", ".#.", ".#.", ".#." } },
    { 'U', { "#.#", "#.#", "#.#", "#.#", ".##" } },
    { 'V', { "#.#", "#.#", "#.#", "#.#", ".#." } },
    { 'W', { "#.#", "#.#", "###", "###", "#.#" } },
    { 'X', { "#.#", "#.#", ".#.", "#.#", "#.#" } },
    { 'Y', { "#.#", "#.#", ".#.", ".#.", ".#." } },
    { 'Z', { "###", "..#", ".#.", "#..", "###" } },
    { '0', { ".#.", "#.#", "#.#", "#.#", ".#." } },
    { '1', { ".#.", "##.", ".#.", ".#.", "###" } },
    { '2', { "##.", "..#", ".#.", "#..", "###" } },
    { '3', { "##.", "..#", ".#.", "..#", "##." } },
    { '4', { "#.#", "#.#", "###", "..#", "..#" } },
    { '5', { "###", "#..", "##.", "..#", "##." } },
    { '6', { ".##", "#..", "###", "#.#", "###" } },
    { '7', { "###", "..#", ".#.", ".#.", ".#." } },
    { '8', { "###", "#.#", "###", "#.#", "###" } },
    { '9', { "###", "#.#", "###", "..#", "##." } },
    { ':', { "...", ".#.", "...", ".#.", "..." } },
    { '.', { "...", "...", "...", "...", ".#." } },
    { ',', { "...", "...", "...", ".#.", "#.." } },
    { '-', { "...", "...", "###", "...", "..." } },
    { '+', { "...", ".#.", "###", ".#.", "..." } },
    { '/', { "..#", "..#", ".#.", "#..", "#.." } },
    { '(', { "..#", ".#.", ".#.", ".#.", "..#" } },
    { ')', { "#..", ".#.", ".#.", ".#.", "#.." } },
    { '<', { "..#", ".#.", "#..", ".#.", "..#" } },
    { '>', { "#..", ".#.", "..#", ".#.", "#.." } },
    { '%', { "#.#", "..#", ".#.", "#..", "#.#" } },
    { '?', { "##.", "..#", ".#.", "...", ".#." } },
    { '!', { ".#.", ".#.", ".#.", "...", ".#." } },
    { '=', { "...", "###", "...", "###", "..." } },
    { '*', { "...", "#.#", ".#.", "#.#", "..." } },
    { '[', { "###", "#..", "#..", "#..", "###" } },
    { ']', { "###", "..#", "..#", "..#", "###" } },
};

#define ART_COUNT ((int)(sizeof(ART) / sizeof(ART[0])))

/* Glifo de "no tengo este caracter": un bloque, para que se vea el agujero. */
static const uint8_t MISSING[FONT_H] = { 7, 7, 7, 7, 7 };

static uint8_t g_bits[ART_COUNT][FONT_H];
static int g_built = 0;

static void build(void) {
    for (int i = 0; i < ART_COUNT; i++) {
        for (int r = 0; r < FONT_H; r++) {
            uint8_t v = 0;
            for (int x = 0; x < FONT_W; x++) {
                v = (uint8_t)((v << 1) | (ART[i].rows[r][x] == '#' ? 1u : 0u));
            }
            g_bits[i][r] = v;
        }
    }
    g_built = 1;
}

static char upper(char ch) {
    if (ch >= 'a' && ch <= 'z') {
        return (char)(ch - 'a' + 'A');
    }
    return ch;
}

const uint8_t *font_glyph(char ch) {
    if (!g_built) {
        build();
    }
    char c = upper(ch);
    for (int i = 0; i < ART_COUNT; i++) {
        if (ART[i].ch == c) {
            return g_bits[i];
        }
    }
    return MISSING;
}

int font_text_width(const char *text) {
    if (!text || !text[0]) {
        return 0;
    }
    int n = (int)strlen(text);
    return n * FONT_ADVANCE - 1; /* sin el espacio despues del ultimo glifo */
}

void font_draw(uint32_t *px, int w, int h, int x, int y,
               const char *text, uint32_t color, int outline) {
    if (!px || !text) {
        return;
    }
    for (const char *p = text; *p; p++, x += FONT_ADVANCE) {
        const uint8_t *rows = font_glyph(*p);
        if (outline) {
            for (int ry = 0; ry < FONT_H; ry++) {
                for (int rx = 0; rx < FONT_W; rx++) {
                    if (!(rows[ry] & (1u << (FONT_W - 1 - rx)))) { continue; }
                    for (int dy = -1; dy <= 1; dy++) {
                        for (int dx = -1; dx <= 1; dx++) {
                            int sx = x + rx + dx, sy = y + ry + dy;
                            if (sx < 0 || sx >= w || sy < 0 || sy >= h) { continue; }
                            px[sy * w + sx] = 0xFF000000u;
                        }
                    }
                }
            }
        }
        for (int ry = 0; ry < FONT_H; ry++) {
            for (int rx = 0; rx < FONT_W; rx++) {
                if (!(rows[ry] & (1u << (FONT_W - 1 - rx)))) { continue; }
                int sx = x + rx, sy = y + ry;
                if (sx < 0 || sx >= w || sy < 0 || sy >= h) { continue; }
                px[sy * w + sx] = color;
            }
        }
    }
}
