#ifndef RECOMP_SAVE_H
#define RECOMP_SAVE_H

#include <stdint.h>

/* Chip de guardado real: EEPROM (confirmado en Fase 0/1 — strings
 * `EEPROM_V124`/`EEPROM_NOWAIT` reales en la ROM, ver docs/HARDWARE.md).
 * Octavo subsistema de la Fase 4 ("guardado"). Protocolo real
 * confirmado contra documentación (GBATEK "GBA Cart Backup EEPROM",
 * ver docs/DECISIONS.md 2026-10-19 para el detalle completo):
 *
 * El chip se accede por un puerto serie de 1 bit por "unidad" de 16
 * bits (solo el bit0 importa), SIEMPRE vía DMA3 (una lectura/escritura
 * manual con LDRH/STRH no mantiene las señales reales del bus activas
 * todo el tiempo que hace falta) — EXCEPTO el sondeo de "escritura
 * lista", que SÍ es una lectura directa normal.
 *
 * - Pedido de LECTURA: 2 bits "11" + N bits de dirección (6 o 14 según
 *   el tamaño real del chip, MSB primero) + 1 bit "0" = 9 o 17 bits.
 *   Respuesta (DMA de lectura, aparte): 4 bits de relleno (ignorados,
 *   se devuelven en 0) + 64 bits de datos reales (MSB primero) = 68.
 * - Pedido de ESCRITURA: 2 bits "10" + N bits de dirección + 64 bits
 *   de datos (MSB primero) + 1 bit "0" = 73 o 81 bits.
 *
 * Este controlador NO asume de antemano si el chip real de este juego
 * es de 512 bytes (dirección de 6 bits) o 8 KB (14 bits) -- lo infiere
 * de la cantidad real de bits que mandó el DMA en cada pedido (9/17
 * para lectura, 73/81 para escritura), que es exactamente lo que hace
 * el hardware real también (el chip no "sabe" su propio tamaño, es el
 * driver del juego el que decide cuántos bits mandar). Ver
 * docs/DECISIONS.md para el motivo completo.
 */
/* GBATEK ("GBA Cart Backup EEPROM"), confirmado 2026-10-20 durante el
 * primer intento real de boot (ver docs/DECISIONS.md): el chip EEPROM
 * se conecta al bit0 del bus de datos y al bit MAS ALTO (o a los 17
 * bits mas altos, en un cart de 32MB) del bus de direccion de la ROM
 * -- el decodificador de direcciones NO mira el resto de los bits. En
 * un cart de 16MB o menos (como esta ROM, exactamente 16MB -- ver
 * docs/HARDWARE.md), eso significa que el puerto responde en TODO
 * 0x0D000000-0x0DFFFFFF, no solo en el 0x0DFFFF00 angosto que usan
 * algunos SDKs/juegos por convencion propia. Esta ROM en particular usa
 * 0x0D000000 (el extremo ANGOSTO de ese rango, confirmado leyendo el
 * literal pool real de FUN_0804ca80), no 0x0DFFFF00 -- por eso hace
 * falta el rango completo, no alcanzaba con el angosto. (Carts de mas
 * de 16MB usan en cambio el rango angosto 0x0DFFFF00-0x0DFFFFFF, con 8
 * wait-states -- no aplica a esta ROM.) */
#define EEPROM_PORT_BASE UINT32_C(0x0D000000)
#define EEPROM_PORT_END  UINT32_C(0x0E000000)

/* Pone el almacenamiento de EEPROM en el estado físico real de un chip
 * nunca escrito (o recién borrado): TODOS los bits en 1 (0xFF por
 * byte), no en 0 -- las EEPROM/Flash reales son memorias "NOR-like"
 * donde "borrado" = todos unos y escribir solo puede llevar bits de 1
 * a 0 (GBATEK "GBA Cart Backup EEPROM" da por sentado este estado al
 * documentar el protocolo; es estándar de hardware EEPROM, no
 * específico de GBA). Debe llamarse desde `bus_init()` -- un chip
 * "limpio" en 0x00 (el default de BSS en C) es observablemente
 * distinto de hardware real (la rutina de verificación de guardado
 * del juego, `FUN_08037f54`/`FUN_08037f94`, ver docs/HARDWARE.md, lee
 * el chip y decide según su contenido), aunque en el caso puntual que
 * motivó este fix el resultado final no cambiaba (ver docs/DECISIONS.md
 * 2026-10-22, investigación del dead-end "voz 8" de Fase 5 -- esa
 * investigación resultó estar contaminada por otra causa). */
void save_init(void);

/* ------------------------------------------------------------------ */
/* Persistencia en disco                                               */
/* ------------------------------------------------------------------ */
/* El contenido del chip vive en memoria; esto lo respalda en un archivo
 * .sav real. La division de responsabilidades es a proposito: el runtime
 * sabe QUE hay que guardar, y la capa de plataforma decide DONDE vive el
 * archivo y CUANDO conviene volcarlo (era justamente lo que el comentario
 * de save.c dejaba pendiente desde la Fase 4).
 *
 * Por que importa: el juego guarda bien en el chip, pero sin esto todo se
 * perdia al cerrar la ventana. El usuario lo reporto tal cual: "se cierra
 * el juego y no hay nada guardado" (2026-12-08).
 *
 * Formato: los 8 KB crudos del chip, sin encabezado. Es el formato que
 * usan los emuladores para EEPROM, asi que un .sav de este recomp y uno de
 * mGBA/BizHawk son intercambiables -- util para comparar contra hardware
 * de referencia, que es como se verifica todo en este proyecto. */

/* Carga el .sav en el chip. Si el archivo no existe, el chip queda en su
 * estado fisico de "nunca escrito" (todos los bits en 1) y NO es un error:
 * es exactamente lo que ve el juego con un cartucho nuevo. Devuelve 1 si
 * cargo un archivo, 0 si no habia ninguno, -1 si habia uno pero no se pudo
 * leer (ahi si conviene avisar: puede ser una partida del usuario). */
int save_load_file(const char *path);

/* Vuelca el chip al archivo, SOLO si hubo escrituras desde el ultimo
 * volcado. Devuelve 1 si escribio, 0 si no habia nada que escribir, -1 si
 * fallo. Es seguro llamarla seguido: sin cambios no toca el disco. */
int save_flush_file(const char *path);

/* 1 si hay escrituras sin volcar. */
int save_is_dirty(void);

/* Cuantas escrituras al chip hubo en total. La capa de plataforma lo usa
 * para saber cuando la RAFAGA de escrituras del juego termino: `dirty` se
 * queda en 1 todo el rato, asi que no sirve para medir "hace cuanto que no
 * escribe" -- el contador si. */
uint64_t save_write_count(void);

/* True si `addr` cae en el puerto real de EEPROM (dentro de la
 * ventana de wait-state 2 de ROM -- se intercepta ANTES de caer en el
 * espejo de ROM, ver bus.c). */
int save_is_eeprom_port(uint32_t addr);

/* Lectura DIRECTA (no vía DMA) del puerto -- el único uso real es el
 * sondeo de "escritura lista" (GBATEK). No se simula latencia real de
 * escritura (devuelve "lista" siempre) -- ver docs/DECISIONS.md. */
uint16_t save_read_port_direct(void);

/* Transferencias reales vía DMA3 (ver el protocolo completo arriba).
 * `count` es la cantidad real de unidades de 16 bits que pidió el
 * canal de DMA (su propio registro CNT_L) -- de ahí se infiere el
 * tamaño de dirección real. Pedidos con una longitud que no coincide
 * con ninguna combinación real conocida se ignoran (no hay evidencia
 * de qué deberían hacer, no se inventa nada). */
void save_eeprom_dma_write(uint32_t src_addr, uint32_t count);
void save_eeprom_dma_read(uint32_t dst_addr, uint32_t count);

#endif /* RECOMP_SAVE_H */
