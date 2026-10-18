/* Implementacion de prueba del bus de memoria (src/runtime/bus.h), solo
 * para los tests unitarios de funciones lifteadas. NO es el runtime real
 * (eso es Fase 4) -- es un arreglo plano que cubre el rango de EWRAM, para
 * poder probar funciones lifteadas (ej. copias de memoria) sin tener que
 * levantar todo el mapa de memoria del GBA todavia.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "bus.h"

#define EWRAM_BASE 0x02000000u
#define EWRAM_SIZE 0x40000u

static uint8_t g_ewram[EWRAM_SIZE];

static uint8_t *resolve(uint32_t addr) {
    if (addr < EWRAM_BASE || addr - EWRAM_BASE >= EWRAM_SIZE) {
        fprintf(stderr, "mem_test_double: direccion fuera de rango: 0x%08X\n", addr);
        abort();
    }
    return &g_ewram[addr - EWRAM_BASE];
}

uint8_t mem_read8(uint32_t addr) {
    return *resolve(addr);
}

uint16_t mem_read16(uint32_t addr) {
    uint8_t *p = resolve(addr);
    return (uint16_t)(p[0] | (p[1] << 8));
}

uint32_t mem_read32(uint32_t addr) {
    uint8_t *p = resolve(addr);
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void mem_write8(uint32_t addr, uint8_t value) {
    *resolve(addr) = value;
}

void mem_write16(uint32_t addr, uint16_t value) {
    uint8_t *p = resolve(addr);
    p[0] = (uint8_t)(value & 0xFF);
    p[1] = (uint8_t)(value >> 8);
}

void mem_write32(uint32_t addr, uint32_t value) {
    uint8_t *p = resolve(addr);
    p[0] = (uint8_t)(value & 0xFF);
    p[1] = (uint8_t)((value >> 8) & 0xFF);
    p[2] = (uint8_t)((value >> 16) & 0xFF);
    p[3] = (uint8_t)((value >> 24) & 0xFF);
}
