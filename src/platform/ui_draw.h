#ifndef RECOMP_UI_DRAW_H
#define RECOMP_UI_DRAW_H

#include <stdint.h>

/* Primitivas de dibujo sobre un lienzo ARGB de 32 bits, fila tras fila.
 *
 * POR QUE NO SE USA SDL_Render*. Todo lo que dibuja interfaz en este
 * proyecto escribe pixeles en un buffer plano y no llama a SDL: el menu
 * de ESC ya se hacia asi. El motivo es que un test puede renderizar a
 * memoria y MIRAR el resultado -- y eso ya encontro dos defectos reales
 * (un marcador de scroll encima de la columna de valores, y una linea de
 * ayuda de 243 pixeles en un panel de 217). Con llamadas a SDL habria que
 * abrir una ventana para ver si algo quedo mal.
 *
 * El lienzo de la interfaz NO es el framebuffer de 240x160 del GBA: es
 * aparte y mas grande, y se compone encima. En un telefono de 2340x1080
 * el juego ocupa el centro y quedan dos franjas negras enormes a los
 * costados; ahi es donde van los controles tactiles, y a esa zona no se
 * puede dibujar en coordenadas del GBA.
 *
 * Formato: 0xAARRGGBB. El alfa se usa al componer, no al dibujar aca
 * (estas funciones MEZCLAN contra lo que ya hay segun el alfa del color
 * que se les pasa).
 */

/* Mezcla `color` (con su alfa) sobre el pixel que ya esta. */
void ui_blend_px(uint32_t *px, int w, int h, int x, int y, uint32_t color);

/* Rectangulo lleno. */
void ui_fill_rect(uint32_t *px, int w, int h, int x, int y, int rw, int rh,
                  uint32_t color);

/* Rectangulo con las esquinas redondeadas, lleno. `r` es el radio; con
 * r <= 0 es un rectangulo normal.
 *
 * Las esquinas se calculan con la distancia al centro del arco y se
 * suavizan con el alfa (una pasada de antialiasing barata). Sin eso los
 * bordes quedan escalonados y se nota: el menu del juego real tiene
 * botones redondeados y esto los tiene que acompaniar. */
void ui_round_rect(uint32_t *px, int w, int h, int x, int y, int rw, int rh,
                   int r, uint32_t color);

/* Solo el contorno redondeado, de `grosor` pixeles hacia adentro. */
void ui_round_rect_border(uint32_t *px, int w, int h, int x, int y,
                          int rw, int rh, int r, int grosor, uint32_t color);

/* Degradado vertical de `arriba` a `abajo` dentro del rectangulo. */
void ui_vgradient(uint32_t *px, int w, int h, int x, int y, int rw, int rh,
                  uint32_t arriba, uint32_t abajo);

/* Circulo lleno, con el borde suavizado. */
void ui_circle(uint32_t *px, int w, int h, int cx, int cy, int r,
               uint32_t color);

/* Solo el anillo de `grosor` pixeles hacia adentro del radio `r`.
 *
 * Hace falta como primitiva y no se puede armar con dos circulos (uno
 * del color del borde y otro mas chico del relleno encima): el relleno
 * de estos botones es SEMITRANSPARENTE, asi que pintarlo sobre el color
 * del borde no lo reemplaza, lo mezcla -- y el centro del boton queda
 * tenido del color del contorno. Se vio renderizando los controles. */
void ui_ring(uint32_t *px, int w, int h, int cx, int cy, int r, int grosor,
             uint32_t color);

/* Texto con la fuente de 3x5 (src/platform/font.h) agrandada `escala`
 * veces. Con `outline` distinto de cero pinta primero un contorno negro,
 * que es lo que hace legible el texto sobre un fondo cualquiera.
 *
 * Devuelve el ancho en pixeles de lo que dibujo. */
int ui_text(uint32_t *px, int w, int h, int x, int y, const char *texto,
            int escala, uint32_t color, int outline);

/* Ancho que ocuparia `texto` a esa escala, sin dibujarlo. Hace falta para
 * centrar y para que un test pueda verificar que nada se sale del panel
 * (ver menu_panel_inner_width, misma idea). */
int ui_text_width(const char *texto, int escala);

/* Alto de una linea de texto a esa escala. */
int ui_text_height(int escala);

/* ------------------------------------------------------------------ */
/* Paleta del juego                                                    */
/* ------------------------------------------------------------------ */
/* Los colores salen de MIRAR el juego, no de inventarlos: la pantalla de
 * titulo es un degradado de azul profundo abajo a rojo oscuro arriba, el
 * menu principal tiene botones negros con borde celeste sobre azul, y la
 * fila seleccionada es naranja con el texto amarillo. Estas constantes
 * son esos mismos colores, para que el launcher se vea como una pantalla
 * mas del juego y no como un cuadro de dialogo pegado encima. */
#define UI_FONDO_ARRIBA   0xFF2A0A1E   /* rojo muy oscuro, como el titulo */
#define UI_FONDO_ABAJO    0xFF141E6E   /* azul profundo */
#define UI_PANEL          0xE0000814   /* negro azulado, semitransparente */
#define UI_PANEL_BORDE    0xFF6EA8E0   /* celeste del contorno de los botones */
#define UI_SEL_FONDO      0xFFE05A14   /* naranja de la fila seleccionada */
#define UI_SEL_BORDE      0xFFFFC864   /* naranja claro */
#define UI_TEXTO          0xFFE6EEFF   /* blanco azulado */
#define UI_TEXTO_SEL      0xFFFFF000   /* amarillo, como el menu del juego */
#define UI_TEXTO_TENUE    0xFF8898B8   /* para ayudas y valores secundarios */
#define UI_ACENTO         0xFFFF8C28   /* naranja del logo */
#define UI_SOMBRA         0x90000000

#endif /* RECOMP_UI_DRAW_H */
