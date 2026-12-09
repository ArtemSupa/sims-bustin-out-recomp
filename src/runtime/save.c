#include <stdio.h>
#include <string.h>

#include "save.h"
#include "bus.h"
#include "cycle_hook.h"

/* Almacenamiento real del EEPROM -- 8 KB, el tamaño más grande real
 * documentado (chips de 512 bytes solo usan el principio). Vive en
 * memoria; save_load_file()/save_flush_file() lo respaldan en un .sav
 * real. La capa de plataforma sigue siendo la que decide DONDE vive el
 * archivo y CUANDO volcarlo -- ver save.h. */
#define EEPROM_STORAGE_SIZE UINT32_C(0x2000)
static uint8_t g_eeprom_data[EEPROM_STORAGE_SIZE];

static uint32_t g_pending_read_address;
static int g_pending_read_valid = 0;

/* Escrituras sin volcar a disco. Arranca en 0: un chip recien cargado (o
 * recien inicializado) no tiene nada pendiente, y volcarlo seria pisar un
 * .sav bueno con uno identico, nada mas que corriendo el riesgo de dejarlo
 * a medio escribir si el proceso muere en el medio. */
static int g_dirty = 0;
static uint64_t g_write_count = 0;

void save_init(void) {
    memset(g_eeprom_data, 0xFF, sizeof(g_eeprom_data));
    g_pending_read_valid = 0;
    g_dirty = 0;
}

int save_is_dirty(void) {
    return g_dirty;
}

uint64_t save_write_count(void) {
    return g_write_count;
}

int save_load_file(const char *path) {
    if (!path || !path[0]) {
        return 0;
    }
    FILE *f = fopen(path, "rb");
    if (!f) {
        /* No hay archivo: cartucho nuevo. No es un error. */
        return 0;
    }
    /* Se lee sobre una copia y se publica entera solo si el archivo tiene
     * el tamanio esperado: un .sav truncado a medias es peor que ninguno
     * (el juego leeria basura como si fuera una partida). Un archivo mas
     * chico SI se acepta, rellenando el resto con el estado de "nunca
     * escrito": los chips de 512 bytes son reales y sus .sav son chicos. */
    uint8_t tmp[EEPROM_STORAGE_SIZE];
    memset(tmp, 0xFF, sizeof(tmp));
    size_t n = fread(tmp, 1, sizeof(tmp), f);
    int bad = ferror(f) != 0;
    fclose(f);
    if (bad || n == 0) {
        return -1;
    }
    memcpy(g_eeprom_data, tmp, sizeof(g_eeprom_data));
    g_pending_read_valid = 0;
    g_dirty = 0;
    return 1;
}

int save_flush_file(const char *path) {
    if (!path || !path[0] || !g_dirty) {
        return 0;
    }
    FILE *f = fopen(path, "wb");
    if (!f) {
        return -1;
    }
    size_t n = fwrite(g_eeprom_data, 1, sizeof(g_eeprom_data), f);
    /* fflush ANTES de cerrar y con el resultado chequeado: un fclose que
     * falla al vaciar el buffer deja un .sav incompleto, y esto es la
     * partida del usuario. */
    int bad = (n != sizeof(g_eeprom_data)) || fflush(f) != 0;
    if (fclose(f) != 0) {
        bad = 1;
    }
    if (bad) {
        return -1;
    }
    g_dirty = 0;
    return 1;
}

int save_is_eeprom_port(uint32_t addr) {
    return addr >= EEPROM_PORT_BASE && addr < EEPROM_PORT_END;
}

uint16_t save_read_port_direct(void) {
    /* Bit0 = "lista" (1) -- no se simula la latencia real de una
     * escritura en curso, siempre reporta lista de inmediato. */
    return 1u;
}

/* Bit `n` (0-indexado desde el PRIMERO que mandó el DMA) del pedido
 * que arranca en `src_addr`. Cada "bit" real ocupa una unidad de 16
 * bits completa en memoria (el protocolo real transmite 1 bit por
 * transferencia de DMA), solo el bit0 de esa unidad importa. */
static uint32_t request_bit_at(uint32_t src_addr, uint32_t n) {
    return (uint32_t)(mem_read16(src_addr + n * 2u) & 1u);
}

void save_eeprom_dma_write(uint32_t src_addr, uint32_t count) {
    if (count < 2u) {
        return; /* pedido demasiado corto para tener header -- no hay evidencia de qué hacer */
    }
    uint32_t b0 = request_bit_at(src_addr, 0u);
    uint32_t b1 = request_bit_at(src_addr, 1u);
    int is_read = (b0 == 1u && b1 == 1u);
    int is_write = (b0 == 1u && b1 == 0u);
    if (!is_read && !is_write) {
        return; /* header real distinto de "11"/"10": pedido malformado, se ignora */
    }

    uint32_t addr_width;
    if (is_read) {
        addr_width = (count == 9u) ? 6u : (count == 17u) ? 14u : 0u;
    } else {
        addr_width = (count == 73u) ? 6u : (count == 81u) ? 14u : 0u;
    }
    if (addr_width == 0u) {
        return; /* longitud real que no coincide con ningún tamaño de chip conocido */
    }

    uint32_t address = 0;
    for (uint32_t i = 0; i < addr_width; i++) {
        address = (address << 1) | request_bit_at(src_addr, 2u + i);
    }
    /* Dirección real en unidades de 8 bytes (GBATEK: "datos en unidades de 64 bits"). */
    uint32_t byte_offset = (address * 8u) % EEPROM_STORAGE_SIZE;

    if (is_read) {
        g_pending_read_address = byte_offset;
        g_pending_read_valid = 1;
        return;
    }

    /* Escritura real: 64 bits de datos justo después de la dirección,
     * MSB primero -- se arman byte a byte para no necesitar un entero
     * de más de 64 bits (el pedido completo, header+dirección+datos,
     * puede ser de hasta 81 bits). */
    for (uint32_t byte_i = 0; byte_i < 8u; byte_i++) {
        uint8_t v = 0;
        for (uint32_t bit_i = 0; bit_i < 8u; bit_i++) {
            uint32_t global_bit = 2u + addr_width + byte_i * 8u + bit_i;
            v = (uint8_t)((v << 1) | request_bit_at(src_addr, global_bit));
        }
        if (g_eeprom_data[byte_offset + byte_i] != v) {
            g_dirty = 1;
        }
        g_eeprom_data[byte_offset + byte_i] = v;
    }
    /* Se cuenta el PEDIDO, no cada byte: lo que interesa es "el juego
     * acaba de escribir", para esperar a que la rafaga termine. Se cuenta
     * incluso si los datos eran identicos a los que ya estaban -- el juego
     * esta en medio de una rafaga igual, y volcar ahi no tiene sentido. */
    g_write_count++;

    /* Costo real del ciclo de escritura interno del chip EEPROM real
     * (GBATEK "GBA Cartridge EEPROM": borra el byte viejo y programa el
     * nuevo en ~108368 ciclos reales, ~6.5ms a 16.78MHz -- el juego
     * tiene que esperar esto, por polling del bit "ready" o por un
     * delay fijo, antes de poder seguir escribiendo o leyendo. Hallazgo
     * real 2026-10-23 (ver docs/DECISIONS.md, biseccion de la brecha de
     * calibracion dentro de main()): esta funcion nunca cobraba NADA de
     * ciclos -- ni siquiera el "2 ciclos por unidad" generico de
     * dma.c, porque intercepta el DMA de EEPROM ANTES de que llegue al
     * bucle generico (ver run_transfer(), "save_is_eeprom_port"). Con
     * ~500+ escrituras reales de 8 bytes durante el escaneo de los 4
     * slots de guardado al arranque, esto era la pieza individual mas
     * grande de toda la brecha de calibracion encontrada hasta ahora
     * esta sesion. */
    g_cpu_cycles += UINT32_C(108368);
}

void save_eeprom_dma_read(uint32_t dst_addr, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        uint16_t bit;
        if (i < 4u || !g_pending_read_valid) {
            /* GBATEK: los primeros 4 bits de la respuesta real son de
             * relleno, siempre en 0. Si nunca hubo un pedido de
             * lectura real antes (no debería pasar en un juego real),
             * también se devuelve 0 en vez de inventar un valor. */
            bit = 0u;
        } else {
            uint32_t data_bit_index = i - 4u; /* 0..63, MSB primero */
            uint8_t byte = g_eeprom_data[g_pending_read_address + data_bit_index / 8u];
            bit = (uint16_t)((byte >> (7u - (data_bit_index % 8u))) & 1u);
        }
        mem_write16(dst_addr + i * 2u, bit);
    }
    g_pending_read_valid = 0;
}
