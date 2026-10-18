/* Implementacion de prueba del bus de memoria (src/runtime/bus.h), solo
 * para los tests unitarios de funciones lifteadas. NO es el runtime real
 * (eso es Fase 4) -- cubre las regiones que las funciones lifteadas hasta
 * ahora necesitan (EWRAM/IWRAM de lectura y escritura, I/O de escritura
 * sin comportamiento de hardware real, y ROM de solo lectura cargada
 * desde el archivo real del usuario -- las funciones lifteadas leen
 * constantes reales de su literal pool, asi que hace falta el contenido
 * real para que un test tenga sentido).
 *
 * La ROM nunca se commitea (ver CLAUDE.md principio 5); este archivo la
 * lee en tiempo de test desde rom/baserom.gba, igual que el resto de las
 * herramientas del proyecto.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "bus.h"

typedef struct {
    uint32_t base;
    uint32_t size;
    uint8_t *data;
    int read_only;
} Region;

#define EWRAM_BASE 0x02000000u
#define EWRAM_SIZE 0x00040000u
#define IWRAM_BASE 0x03000000u
#define IWRAM_SIZE 0x00008000u
#define IO_BASE    0x04000000u
#define IO_SIZE    0x00000400u
#define ROM_BASE   0x08000000u
#define ROM_SIZE   0x01000000u

static uint8_t g_ewram[EWRAM_SIZE];
static uint8_t g_iwram[IWRAM_SIZE];
static uint8_t g_io[IO_SIZE];
static uint8_t *g_rom;
static long g_rom_size;

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

static void ensure_rom_loaded(void) {
    if (g_rom) {
        return;
    }
    FILE *f = fopen(ROM_PATH, "rb");
    if (!f) {
        fprintf(stderr, "mem_test_double: no se pudo abrir " ROM_PATH
                " (se necesita para leer constantes reales del literal pool)\n");
        abort();
    }
    fseek(f, 0, SEEK_END);
    g_rom_size = ftell(f);
    fseek(f, 0, SEEK_SET);
    g_rom = (uint8_t *)malloc((size_t)g_rom_size);
    if (fread(g_rom, 1, (size_t)g_rom_size, f) != (size_t)g_rom_size) {
        fprintf(stderr, "mem_test_double: lectura incompleta de rom/baserom.gba\n");
        abort();
    }
    fclose(f);
}

static uint8_t *resolve(uint32_t addr, int size, int for_write) {
    Region regions[4];
    ensure_rom_loaded();
    regions[0] = (Region){EWRAM_BASE, EWRAM_SIZE, g_ewram, 0};
    regions[1] = (Region){IWRAM_BASE, IWRAM_SIZE, g_iwram, 0};
    regions[2] = (Region){IO_BASE, IO_SIZE, g_io, 0};
    regions[3] = (Region){ROM_BASE, (uint32_t)g_rom_size, g_rom, 1};

    for (int i = 0; i < 4; i++) {
        Region *r = &regions[i];
        if (addr >= r->base && (uint64_t)addr + (uint32_t)size <= (uint64_t)r->base + r->size) {
            if (for_write && r->read_only) {
                fprintf(stderr, "mem_test_double: escritura a región de solo lectura: 0x%08X\n", addr);
                abort();
            }
            return &r->data[addr - r->base];
        }
    }
    fprintf(stderr, "mem_test_double: dirección fuera de las regiones soportadas: 0x%08X\n", addr);
    abort();
}

uint8_t mem_read8(uint32_t addr) {
    return *resolve(addr, 1, 0);
}

uint16_t mem_read16(uint32_t addr) {
    uint8_t *p = resolve(addr, 2, 0);
    return (uint16_t)(p[0] | (p[1] << 8));
}

uint32_t mem_read32(uint32_t addr) {
    uint8_t *p = resolve(addr, 4, 0);
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void mem_write8(uint32_t addr, uint8_t value) {
    *resolve(addr, 1, 1) = value;
}

void mem_write16(uint32_t addr, uint16_t value) {
    uint8_t *p = resolve(addr, 2, 1);
    p[0] = (uint8_t)(value & 0xFF);
    p[1] = (uint8_t)(value >> 8);
}

void mem_write32(uint32_t addr, uint32_t value) {
    uint8_t *p = resolve(addr, 4, 1);
    p[0] = (uint8_t)(value & 0xFF);
    p[1] = (uint8_t)((value >> 8) & 0xFF);
    p[2] = (uint8_t)((value >> 16) & 0xFF);
    p[3] = (uint8_t)((value >> 24) & 0xFF);
}
