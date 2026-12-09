#ifndef RECOMP_FONT_H
#define RECOMP_FONT_H

#include <stdint.h>

/* Fuente de mapa de bits de 3x5, lo mas chica que sigue siendo legible.
 *
 * Por que una propia y no una libreria: el menu se dibuja DENTRO del
 * framebuffer de 240x160 del GBA, antes de que SDL lo escale, asi que el
 * texto tiene que verse bien a 3 pixeles de ancho. Una fuente TrueType no
 * ayuda a ese tamanio, y agregar SDL_ttf (con freetype atras) por un menu
 * de configuracion seria una dependencia enorme para nada. A la escala de
 * ventana por defecto (3x) cada caracter sale de 9x15 pixeles reales, que
 * se lee sin esfuerzo.
 *
 * Cobertura: mayusculas, digitos y los simbolos que usa el menu. El texto
 * se pasa a mayusculas al dibujar, asi que las minusculas tambien se ven
 * (los nombres de tecla de SDL son del estilo "Left Shift"). Un caracter
 * sin glifo se dibuja como un bloque, para que se note que falta en vez de
 * desaparecer en silencio.
 */

#define FONT_W 3
#define FONT_H 5
/* Ancho de avance: el glifo mas un pixel de separacion. */
#define FONT_ADVANCE (FONT_W + 1)

/* Devuelve las 5 filas del glifo de `ch`, una por fila, con el bit 2 como
 * el pixel de la izquierda (o sea, los 3 bits bajos de cada fila, con el
 * mas significativo primero). Nunca devuelve NULL. */
const uint8_t *font_glyph(char ch);

/* Ancho en pixeles que ocuparia `text` (sin el espacio final). */
int font_text_width(const char *text);

/* Dibuja `text` en (x,y) sobre un buffer ARGB de `w` x `h`, una fila
 * detras de la otra. Recorta contra los bordes.
 *
 * Con `outline` distinto de cero, primero pinta de negro los ocho vecinos
 * de cada pixel. Hace falta para el texto que va ENCIMA del juego: sobre
 * un fondo claro, un contador sin borde no se lee.
 *
 * Esta aca, y no repetida en cada lugar que dibuja texto, porque antes
 * habia dos copias casi iguales (la del menu y la de los avisos sobre el
 * juego) y la segunda no se podia revisar mirandola. */
void font_draw(uint32_t *px, int w, int h, int x, int y,
               const char *text, uint32_t color, int outline);

#endif /* RECOMP_FONT_H */
