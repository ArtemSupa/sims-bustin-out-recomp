/* Test funcional del bus de memoria real (src/runtime/bus.c, primer
 * subsistema de la Fase 4). A diferencia de tests/runtime/mem_test_double.c
 * (un doble de prueba simplificado, solo para los tests de funciones
 * lifteadas de la Fase 3), este test ejercita la implementacion REAL del
 * runtime: decodificacion de direcciones, los espejados de hardware
 * documentados en GBATEK, y la aplicacion de solo-lectura en BIOS/ROM.
 *
 * No prueba interceptar registros de I/O especificos (eso lo agrega cada
 * subsistema posterior -- IRQ/DMA/timers/PPU/input/audio -- a medida que
 * se implementa, ver el comentario de cabecera de bus.c), solo que la
 * region 0x04000000-0x040003FF es almacenamiento plano de lectura y
 * escritura sin espejado.
 */
#include <stdint.h>
#include <stdio.h>

#include "bus.h"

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

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);

    /* EWRAM: round-trip + espejado cada 256 KB. */
    mem_write32(0x02000010u, 0xCAFEBABEu);
    CHECK("EWRAM round-trip", mem_read32(0x02000010u), 0xCAFEBABEu);
    CHECK("EWRAM espejada a +256K", mem_read32(0x02000010u + 0x00040000u), 0xCAFEBABEu);
    CHECK("EWRAM espejada a +256K*5", mem_read32(0x02000010u + 0x00040000u * 5u), 0xCAFEBABEu);

    /* IWRAM: round-trip + espejado cada 32 KB. */
    mem_write32(0x03000020u, 0x11223344u);
    CHECK("IWRAM round-trip", mem_read32(0x03000020u), 0x11223344u);
    CHECK("IWRAM espejada a +32K", mem_read32(0x03000020u + 0x00008000u), 0x11223344u);

    /* I/O: lectura/escritura plana, SIN espejado (0x04000400+ no mapeado). */
    mem_write16(0x04000130u, 0xBEEFu);
    CHECK("I/O round-trip", mem_read16(0x04000130u), 0xBEEFu);
    CHECK("I/O no espejada (0x04000400+ no mapeado)",
          mem_read16(0x04000130u + 0x400u), 0u);

    /* Paleta: round-trip + espejado cada 1 KB. */
    mem_write16(0x05000004u, 0x7C1Fu);
    CHECK("Paleta round-trip", mem_read16(0x05000004u), 0x7C1Fu);
    CHECK("Paleta espejada a +1K", mem_read16(0x05000004u + 0x400u), 0x7C1Fu);

    /* OAM: round-trip + espejado cada 1 KB. */
    mem_write16(0x07000008u, 0x1234u);
    CHECK("OAM round-trip", mem_read16(0x07000008u), 0x1234u);
    CHECK("OAM espejada a +1K", mem_read16(0x07000008u + 0x400u), 0x1234u);

    /* VRAM: round-trip dentro de los 96 KB reales. */
    mem_write16(0x06000100u, 0x5566u);
    CHECK("VRAM round-trip", mem_read16(0x06000100u), 0x5566u);
    /* Pliegue real (GBATEK): dentro de cada espejo de 128 KB, los
     * ultimos 32 KB (offset 0x18000-0x1FFFF) repiten los ultimos 32 KB
     * REALES (offset 0x10000-0x17FFF) -- 96 KB no es potencia de 2. */
    mem_write16(0x06000000u + 0x14000u, 0xAAFFu);
    CHECK("VRAM pliegue dentro del mismo espejo (+0x8000)",
          mem_read16(0x06000000u + 0x1C000u), 0xAAFFu);
    CHECK("VRAM pliegue en el SEGUNDO espejo de 128K (+0x20000)",
          mem_read16(0x06000000u + 0x20000u + 0x14000u), 0xAAFFu);
    CHECK("VRAM pliegue en el SEGUNDO espejo, zona de pliegue",
          mem_read16(0x06000000u + 0x20000u + 0x1C000u), 0xAAFFu);

    /* ROM: contenido real (cargado del archivo) + espejado en los 3
     * wait states, y de solo lectura. */
    uint32_t rom_word_ws0 = mem_read32(0x08000000u);
    uint32_t rom_word_ws1 = mem_read32(0x0A000000u);
    uint32_t rom_word_ws2 = mem_read32(0x0C000000u);
    CHECK("ROM wait state 1 == wait state 0", rom_word_ws1, rom_word_ws0);
    CHECK("ROM wait state 2 == wait state 0", rom_word_ws2, rom_word_ws0);
    mem_write32(0x08000000u, 0xFFFFFFFFu);
    CHECK("ROM es de solo lectura (la escritura no tuvo efecto)",
          mem_read32(0x08000000u), rom_word_ws0);

    /* BIOS: en cero (no se commitea el dump real) y de solo lectura. */
    CHECK("BIOS en cero (dump real pendiente de HLE)", mem_read32(0x00000000u), 0u);
    mem_write32(0x00000000u, 0xFFFFFFFFu);
    CHECK("BIOS es de solo lectura", mem_read32(0x00000000u), 0u);

    /* SRAM/EEPROM: reservado pero sin comportamiento real todavia (este
     * juego usa EEPROM, protocolo serie pendiente del paso "guardado"). */
    CHECK("SRAM/EEPROM sin implementar todavia: lee 0", mem_read8(0x0E000000u), 0u);
    mem_write8(0x0E000000u, 0xFFu);
    CHECK("SRAM/EEPROM ignora escrituras por ahora", mem_read8(0x0E000000u), 0u);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: bus de memoria real -- decodificacion de direcciones, "
               "espejados de EWRAM/IWRAM/paleta/OAM/VRAM (incluido el "
               "pliegue de 96K no potencia de 2), ROM real de solo lectura "
               "espejada en los 3 wait states, BIOS en cero y SRAM/EEPROM "
               "reservada para el paso de guardado\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
