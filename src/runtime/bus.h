#ifndef RECOMP_BUS_H
#define RECOMP_BUS_H

#include <stdint.h>

/* Bus de memoria del GBA. El codigo generado por el lifter SIEMPRE accede
 * a memoria a traves de estas funciones (nunca con punteros crudos), para
 * poder interceptar I/O (paleta, VRAM, OAM, registros 0x04000000+, etc.)
 * a medida que cada subsistema de la Fase 4 se vaya implementando.
 */
uint8_t  mem_read8(uint32_t addr);
uint16_t mem_read16(uint32_t addr);
uint32_t mem_read32(uint32_t addr);

void mem_write8(uint32_t addr, uint8_t value);
void mem_write16(uint32_t addr, uint16_t value);
void mem_write32(uint32_t addr, uint32_t value);

/* Carga la ROM real desde `rom_path` y reserva EWRAM/IWRAM/paleta/VRAM/OAM
 * en cero, tal como los deja el hardware real al encender. Hay que
 * llamarla antes de usar cualquier mem_read o mem_write. Devuelve 0 si
 * pudo cargar la ROM, distinto de 0 si no (archivo inexistente, etc. --
 * no valida el SHA1, eso lo hace tools/analysis/verify_rom.py como paso
 * previo al build, ver docs/DECISIONS.md).
 */
int bus_init(const char *rom_path);

/* Libera los buffers reservados por bus_init(). Dejar el bus en un estado
 * valido para un bus_init() posterior (ej. entre tests). */
void bus_shutdown(void);

/* ------------------------------------------------------------------ */
/* Acceso directo a la copia de la ROM (solo para el motor de mods)     */
/* ------------------------------------------------------------------ */
/* Tamano real del archivo de ROM cargado, 0 si no hay ninguno. */
uint32_t bus_rom_size(void);

/* Copia `length` bytes desde `offset` de la ROM a `out`. Devuelve 1 si
 * entro completo dentro de la ROM, 0 si no (y no copia nada). */
int bus_rom_read(uint32_t offset, uint8_t *out, uint32_t length);

/* Escribe `length` bytes de `data` en `offset` de la ROM EN MEMORIA.
 * Devuelve 1 si entro completo, 0 si no (y no escribe nada).
 *
 * El camino normal (mem_write*) ignora toda escritura a la ventana de
 * ROM, igual que el hardware real, y asi tiene que seguir. Esta es la
 * UNICA excepcion y existe para src/runtime/mod.c, que la llama una vez
 * al arrancar antes de ejecutar nada. Esta separada a proposito, para que
 * la excepcion se pueda auditar con un grep en vez de quedar escondida
 * como un caso especial dentro de mem_write8(). */
int bus_rom_write(uint32_t offset, const uint8_t *data, uint32_t length);

/* Marca bits de IF (0x04000202) como pendientes -- usada SOLO por
 * periféricos de hardware (PPU/timers/DMA/etc., ver src/runtime/irq.c),
 * nunca por código de juego lifteado. Es un mecanismo distinto de un
 * mem_write16(IF, ...) normal: una escritura de la CPU a IF siempre
 * LIMPIA bits (ack, ver bus.c), mientras que un periférico real levanta
 * su propio bit por una vía de hardware separada que no pasa por esa
 * lógica de ack -- de ahí la función aparte en vez de reusar
 * mem_write16() con otra semántica según quién llama. */
void bus_raise_if(uint16_t mask);

#endif /* RECOMP_BUS_H */
