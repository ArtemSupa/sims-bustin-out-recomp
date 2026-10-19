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
