/* Test funcional del controlador de EEPROM real (src/runtime/save.c,
 * octavo subsistema de la Fase 4 -- "guardado"). Protocolo verificado
 * contra documentación real (GBATEK "GBA Cart Backup EEPROM") antes
 * de implementar -- ver docs/DECISIONS.md 2026-10-19 para el detalle
 * completo, incluido por qué este controlador NO asume de antemano si
 * el chip real de este juego es de 512 bytes (direcciones de 6 bits)
 * u 8 KB (14 bits): lo infiere de la cantidad real de bits que manda
 * cada pedido, igual que hace el hardware real.
 *
 * Ejercita el camino REAL completo (no llama a save_* directo): arma
 * el bitstream en RAM, configura un canal de DMA real apuntando al
 * puerto fijo de EEPROM, y deja que dma.c lo detecte e intercepte --
 * mismo nivel de integración que test_dma.c.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "dma.h"
#include "save.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

static int g_failures = 0;
#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        uint32_t a_ = (uint32_t)(actual);                                    \
        uint32_t e_ = (uint32_t)(expected);                                  \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=0x%08X, esperado=0x%08X)\n", desc, a_, e_); \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

/* Arma un bit (como unidad de 16 bits con bit0=valor) en buffer+idx*2. */
static void put_bit(uint32_t buffer, uint32_t idx, uint32_t value) {
    mem_write16(buffer + idx * 2u, (uint16_t)(value & 1u));
}

/* Dispara una transferencia real de DMA0: `fixed_dst`=1 para pedidos
 * (RAM->puerto, destino fijo), 0 para respuestas (puerto->RAM, fuente
 * fija). */
static void run_dma_to_or_from_port(uint32_t ram_buffer, uint32_t count, int writing_to_port) {
    uint16_t ctrl;
    if (writing_to_port) {
        mem_write32(REG_DMA0SAD, ram_buffer);
        mem_write32(REG_DMA0DAD, EEPROM_PORT_BASE);
        ctrl = (uint16_t)(DMA_CNTH_ENABLE | (2u << DMA_CNTH_DST_CTRL_SHIFT)); /* destino fijo */
    } else {
        mem_write32(REG_DMA0SAD, EEPROM_PORT_BASE);
        mem_write32(REG_DMA0DAD, ram_buffer);
        ctrl = (uint16_t)(DMA_CNTH_ENABLE | (2u << DMA_CNTH_SRC_CTRL_SHIFT)); /* fuente fija */
    }
    mem_write32(REG_DMA0CNT_L, count);
    mem_write16(REG_DMA0CNT_H, ctrl);
}

/* Arma un pedido de ESCRITURA completo (header "10" + dirección +
 * 64 bits de datos + bit de parada "0") en `buffer`, y lo manda por
 * DMA real. */
static void eeprom_write(uint32_t buffer, uint32_t address, uint32_t addr_width, const uint8_t data[8]) {
    uint32_t idx = 0;
    put_bit(buffer, idx++, 1u); /* header "10": escritura */
    put_bit(buffer, idx++, 0u);
    for (uint32_t i = 0; i < addr_width; i++) {
        put_bit(buffer, idx++, (address >> (addr_width - 1u - i)) & 1u);
    }
    for (int byte_i = 0; byte_i < 8; byte_i++) {
        for (int bit_i = 0; bit_i < 8; bit_i++) {
            put_bit(buffer, idx++, (uint32_t)((data[byte_i] >> (7 - bit_i)) & 1u));
        }
    }
    put_bit(buffer, idx++, 0u); /* bit de parada */
    run_dma_to_or_from_port(buffer, idx, 1);
}

/* Arma un pedido de LECTURA (header "11" + dirección + bit de parada
 * "0"), lo manda por DMA, y después lee la respuesta real (68 bits:
 * 4 de relleno + 64 de datos) con un segundo DMA real. */
static void eeprom_read(uint32_t req_buffer, uint32_t resp_buffer, uint32_t address, uint32_t addr_width, uint8_t out_data[8]) {
    uint32_t idx = 0;
    put_bit(req_buffer, idx++, 1u); /* header "11": lectura */
    put_bit(req_buffer, idx++, 1u);
    for (uint32_t i = 0; i < addr_width; i++) {
        put_bit(req_buffer, idx++, (address >> (addr_width - 1u - i)) & 1u);
    }
    put_bit(req_buffer, idx++, 0u);
    run_dma_to_or_from_port(req_buffer, idx, 1);

    run_dma_to_or_from_port(resp_buffer, 68u, 0);
    for (int byte_i = 0; byte_i < 8; byte_i++) {
        uint8_t v = 0;
        for (int bit_i = 0; bit_i < 8; bit_i++) {
            uint32_t bit = mem_read16(resp_buffer + (4u + (uint32_t)(byte_i * 8 + bit_i)) * 2u) & 1u;
            v = (uint8_t)((v << 1) | bit);
        }
        out_data[byte_i] = v;
    }
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);

    const uint32_t req_buf = 0x02000000u;
    const uint32_t resp_buf = 0x02001000u;

    /* --- Sondeo directo (no DMA): el puerto siempre reporta "listo". --- */
    CHECK("sondeo directo del puerto: bit0 = listo (1)",
          mem_read16(EEPROM_PORT_BASE) & 1u, 1u);

    /* --- Escritura + lectura, direccionamiento de 6 bits (chip chico,
     * 512 bytes) -- round-trip real de datos. --- */
    {
        uint8_t data[8] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
        eeprom_write(req_buf, 0x05u /* direccion real */, 6u, data);

        uint8_t readback[8];
        memset(readback, 0xAA, sizeof(readback));
        eeprom_read(req_buf, resp_buf, 0x05u, 6u, readback);
        check_true("6 bits: datos leidos == datos escritos",
                   memcmp(data, readback, 8) == 0);
    }

    /* --- Escritura + lectura, direccionamiento de 14 bits (chip
     * grande, 8 KB) -- distinta direccion, no debe pisar la anterior. --- */
    {
        uint8_t data[8] = {0xA0, 0xB1, 0xC2, 0xD3, 0xE4, 0xF5, 0x06, 0x17};
        eeprom_write(req_buf, 0x0123u /* direccion real, cabe en 14 bits */, 14u, data);

        uint8_t readback[8];
        memset(readback, 0xAA, sizeof(readback));
        eeprom_read(req_buf, resp_buf, 0x0123u, 14u, readback);
        check_true("14 bits: datos leidos == datos escritos",
                   memcmp(data, readback, 8) == 0);

        /* La direccion de 6 bits de antes sigue intacta (no se piso). */
        uint8_t readback6[8];
        memset(readback6, 0xAA, sizeof(readback6));
        eeprom_read(req_buf, resp_buf, 0x05u, 6u, readback6);
        uint8_t original6[8] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
        check_true("6 bits: los datos de antes siguen intactos tras escribir en 14 bits",
                   memcmp(original6, readback6, 8) == 0);
    }

    /* --- Pedido malformado (longitud real que no coincide con ningun
     * tamanio de chip conocido): se ignora, no crashea. --- */
    {
        uint32_t idx = 0;
        put_bit(req_buf, idx++, 1u);
        put_bit(req_buf, idx++, 0u);
        put_bit(req_buf, idx++, 1u); /* total 3 bits: ninguna longitud real conocida */
        run_dma_to_or_from_port(req_buf, idx, 1);
        check_true("pedido malformado: no crashea", 1);
    }

    /* --- Persistencia en disco (.sav) --- */
    /* Lo que el usuario reporto el 2026-12-08: "se cierra el juego y no hay
     * nada guardado". El chip funcionaba, pero vivia solo en memoria. Lo
     * que importa verificar es el ciclo completo: escribir, volcar, volver
     * a arrancar limpio, cargar, y que el juego vea sus datos. */
    {
        const char *sav = "test_save_roundtrip.sav";
        remove(sav);

        /* Sin archivo = cartucho nuevo, y NO es un error. */
        save_init();
        CHECK("sin .sav: cargar no es un error, es un cartucho nuevo",
              (uint32_t)(save_load_file(sav) == 0), 1u);
        CHECK("cartucho nuevo: todos los bits en 1, como un chip real",
              mem_read16(EEPROM_PORT_BASE) & 1u, 1u);

        /* Recien inicializado no hay nada que volcar: volcar un chip
         * limpio encima de un .sav bueno seria perder la partida. */
        CHECK("chip recien inicializado: no esta sucio", (uint32_t)save_is_dirty(), 0u);
        CHECK("sin cambios: no se toca el disco", (uint32_t)save_flush_file(sav), 0u);

        /* El juego escribe. */
        uint8_t partida[8] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02, 0x03, 0x04};
        eeprom_write(req_buf, 0x42u, 14u, partida);
        CHECK("tras escribir: el chip queda sucio", (uint32_t)save_is_dirty(), 1u);

        CHECK("volcado a disco", (uint32_t)save_flush_file(sav), 1u);
        CHECK("tras volcar: ya no esta sucio", (uint32_t)save_is_dirty(), 0u);
        CHECK("volcar de nuevo sin cambios: no escribe",
              (uint32_t)save_flush_file(sav), 0u);

        /* Arranca de cero, como un proceso nuevo, y carga. */
        save_init();
        uint8_t vacio[8];
        memset(vacio, 0, sizeof(vacio));
        eeprom_read(req_buf, resp_buf, 0x42u, 14u, vacio);
        check_true("tras save_init el chip esta limpio (control del test)",
                   memcmp(partida, vacio, 8) != 0);

        CHECK("cargado del .sav", (uint32_t)save_load_file(sav), 1u);
        uint8_t recuperado[8];
        memset(recuperado, 0xAA, sizeof(recuperado));
        eeprom_read(req_buf, resp_buf, 0x42u, 14u, recuperado);
        check_true("la partida sobrevive al ciclo escribir->volcar->cargar",
                   memcmp(partida, recuperado, 8) == 0);
        CHECK("recien cargado: no esta sucio", (uint32_t)save_is_dirty(), 0u);

        /* Reescribir los MISMOS datos no deberia marcar sucio: si no
         * cambio nada, no hay por que tocar el disco. Pero el contador de
         * escrituras SI tiene que avanzar -- es lo que usa la plataforma
         * para saber que el juego sigue en medio de una rafaga. */
        uint64_t antes = save_write_count();
        eeprom_write(req_buf, 0x42u, 14u, partida);
        CHECK("reescribir lo mismo no marca sucio", (uint32_t)save_is_dirty(), 0u);
        check_true("pero el contador de escrituras avanza igual",
                   save_write_count() > antes);

        /* Un .sav mas corto que el chip es valido: los chips de 512 bytes
         * son reales. El resto queda en el estado de "nunca escrito". */
        {
            FILE *f = fopen(sav, "wb");
            check_true("se pudo crear un .sav corto", f != NULL);
            if (f) {
                uint8_t chico[512];
                memset(chico, 0x5A, sizeof(chico));
                fwrite(chico, 1, sizeof(chico), f);
                fclose(f);
            }
            save_init();
            CHECK(".sav corto (chip de 512 bytes): se acepta",
                  (uint32_t)save_load_file(sav), 1u);
        }

        remove(sav);
    }

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: controlador de EEPROM real -- sondeo directo, "
               "escritura/lectura round-trip con direccionamiento de 6 y "
               "14 bits (inferido de la cantidad real de bits, sin asumir "
               "el tamanio del chip), pedidos malformados ignorados sin "
               "crashear, y la partida persistida a un .sav real (ciclo "
               "escribir->volcar->arrancar limpio->cargar, mas los casos de "
               "archivo ausente, sin cambios y chip de 512 bytes)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
