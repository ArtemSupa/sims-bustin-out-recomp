#ifndef RECOMP_BUS_H
#define RECOMP_BUS_H

#include <stdint.h>

/* Bus de memoria del GBA. El codigo generado por el lifter SIEMPRE accede
 * a memoria a traves de estas funciones (nunca con punteros crudos), para
 * poder interceptar I/O (paleta, VRAM, OAM, registros 0x04000000+, etc.)
 * una vez que el runtime real las implemente (Fase 4). Por ahora solo son
 * declaraciones: la implementacion real todavia no existe.
 */
uint8_t  mem_read8(uint32_t addr);
uint16_t mem_read16(uint32_t addr);
uint32_t mem_read32(uint32_t addr);

void mem_write8(uint32_t addr, uint8_t value);
void mem_write16(uint32_t addr, uint16_t value);
void mem_write32(uint32_t addr, uint32_t value);

#endif /* RECOMP_BUS_H */
