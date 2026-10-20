#ifndef RECOMP_COMPOSITOR_H
#define RECOMP_COMPOSITOR_H

#include <stdint.h>

#include "bg_render.h" /* GBA_SCREEN_WIDTH/HEIGHT */

/* Compositor multi-capa (cierre del sexto subsistema de la Fase 4,
 * "PPU"). Combina los fondos de texto (`bg_render.c`) y los sprites
 * (`obj_render.c`) en un único framebuffer, respetando la prioridad
 * real de hardware y las reglas de empate documentadas en GBATEK
 * (verificadas antes de implementar, ver docs/DECISIONS.md
 * 2026-10-19): a igual prioridad numérica, el sprite gana sobre
 * cualquier fondo; entre fondos, BG0 > BG1 > BG2 > BG3; entre sprites,
 * el índice OAM más bajo gana.
 *
 * Soporta los modos de video 0 (BG0-3 todos de texto) y 1 (BG0/BG1 de
 * texto, BG2 queda sin dibujar -- es afín, deferido). Los modos 2
 * (ambos fondos afines) y 3-5 (bitmap) no dibujan ningún fondo
 * todavía -- en esos modos solo se ven los sprites sobre el color de
 * "backdrop" (GBATEK: paleta de fondo, entrada 0 -- el color que se ve
 * donde ningún fondo ni sprite cubre el píxel). Ver docs/DECISIONS.md
 * para el detalle completo de este recorte.
 */
void compositor_render_frame(uint16_t framebuffer[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH]);

#endif /* RECOMP_COMPOSITOR_H */
