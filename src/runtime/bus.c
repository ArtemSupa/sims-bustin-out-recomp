/* Bus de memoria real del GBA (Fase 4, primer subsistema del orden
 * sugerido por el CLAUDE.md: "bus de memoria -> IRQ y VBlank -> DMA ->
 * timers -> BIOS (SWI) -> PPU -> input -> guardado -> audio").
 *
 * Mapa de direcciones (GBATEK "Memory Map", ya resumido en el CLAUDE.md):
 *   00000000-00003FFF  BIOS (16 KB)
 *   02000000-0203FFFF  EWRAM (256 KB), espejada cada 256 KB hasta 02FFFFFF
 *   03000000-03007FFF  IWRAM (32 KB), espejada cada 32 KB hasta 03FFFFFF
 *   04000000-040003FE  I/O
 *   05000000-050003FF  Paleta BG/OBJ (1 KB), espejada cada 1 KB hasta 05FFFFFF
 *   06000000-06017FFF  VRAM (96 KB, ver el pliegue especial mas abajo)
 *   07000000-070003FF  OAM (1 KB), espejada cada 1 KB hasta 07FFFFFF
 *   08000000-09FFFFFF  ROM, wait state 0 (hasta 32 MB)
 *   0A000000-0BFFFFFF  ROM, wait state 1 (mismo contenido)
 *   0C000000-0DFFFFFF  ROM, wait state 2 (mismo contenido)
 *   0E000000-0E00FFFF  SRAM/guardado (hasta 64 KB)
 *
 * Alcance de ESTA tarea (bus de memoria): decodificar direcciones,
 * reproducir los espejados de hardware documentados en GBATEK, y hacer
 * cumplir solo-lectura en BIOS/ROM. Los registros de I/O (0x04000000+)
 * por ahora son almacenamiento plano sin efectos secundarios -- cada
 * subsistema posterior (IRQ/DMA/timers/PPU/input/audio) va a agregar la
 * logica de interceptar SUS direcciones especificas a este mismo archivo
 * a medida que se implemente (no se construye de antemano, CLAUDE.md
 * principio 3). Decisiones explicitamente deferidas, documentadas en
 * docs/DECISIONS.md:
 *   - BIOS: no se commitea el dump real (es propiedad de Nintendo); el
 *     bus la deja en cero y de solo lectura. Las SWI se van a resolver
 *     con HLE cuando le toque el turno ("BIOS (SWI)" en el orden de la
 *     Fase 4) -- todavia no hay ningun mecanismo de HLE.
 *   - SRAM/guardado: este juego usa EEPROM (confirmado en Fase 0/1), que
 *     NO se lee/escribe como SRAM plana sino con un protocolo serie via
 *     DMA -- se va a implementar en el paso "guardado" de la Fase 4. Por
 *     ahora el rango esta reservado pero sin comportamiento real (lee
 *     0xFF, ignora escrituras).
 *   - Rotacion de lecturas no alineadas (quirk real del ARM7TDMI: un LDR
 *     con direccion no alineada a 4 devuelve la palabra alineada rotada
 *     segun los bits bajos de la direccion) -- ninguna de las funciones
 *     lifteadas hasta ahora depende de esto; se deferea hasta que un
 *     caso real lo necesite en vez de adivinar el comportamiento.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bus.h"
#include "dma.h"
#include "timer.h"
#include "save.h"
#include "audio.h"

#define BIOS_BASE   UINT32_C(0x00000000)
#define BIOS_SIZE   UINT32_C(0x00004000)
#define EWRAM_BASE  UINT32_C(0x02000000)
#define EWRAM_SIZE  UINT32_C(0x00040000)
#define EWRAM_END   UINT32_C(0x03000000)
#define IWRAM_BASE  UINT32_C(0x03000000)
#define IWRAM_SIZE  UINT32_C(0x00008000)
#define IWRAM_END   UINT32_C(0x04000000)
#define IO_BASE     UINT32_C(0x04000000)
#define IO_SIZE     UINT32_C(0x00000400)
#define IO_END      UINT32_C(0x05000000)
#define PALETTE_BASE UINT32_C(0x05000000)
#define PALETTE_SIZE UINT32_C(0x00000400)
#define PALETTE_END  UINT32_C(0x06000000)
#define VRAM_BASE   UINT32_C(0x06000000)
#define VRAM_SIZE   UINT32_C(0x00018000) /* 96 KB reales */
#define VRAM_FOLD_PERIOD UINT32_C(0x00020000) /* 128 KB: tamano del espejo */
#define VRAM_FOLD_TAIL   UINT32_C(0x00008000) /* lo que se repite dentro del espejo */
#define VRAM_END    UINT32_C(0x07000000)
#define OAM_BASE    UINT32_C(0x07000000)
#define OAM_SIZE    UINT32_C(0x00000400)
#define OAM_END     UINT32_C(0x08000000)
#define ROM_WS0_BASE UINT32_C(0x08000000)
#define ROM_WS1_BASE UINT32_C(0x0A000000)
#define ROM_WS2_BASE UINT32_C(0x0C000000)
#define ROM_WINDOW_SIZE UINT32_C(0x02000000) /* 32 MB por wait state */
#define SRAM_BASE   UINT32_C(0x0E000000)
#define SRAM_SIZE   UINT32_C(0x00010000)
#define SRAM_END    UINT32_C(0x0E010000)

static uint8_t g_bios[BIOS_SIZE];
static uint8_t g_ewram[EWRAM_SIZE];
static uint8_t g_iwram[IWRAM_SIZE];
static uint8_t g_io[IO_SIZE];
static uint8_t g_palette[PALETTE_SIZE];
static uint8_t g_vram[VRAM_SIZE];
static uint8_t g_oam[OAM_SIZE];
static uint8_t *g_rom;
static uint32_t g_rom_size;

int bus_init(const char *rom_path) {
    memset(g_bios, 0, sizeof(g_bios));
    memset(g_ewram, 0, sizeof(g_ewram));
    memset(g_iwram, 0, sizeof(g_iwram));
    memset(g_io, 0, sizeof(g_io));
    memset(g_palette, 0, sizeof(g_palette));
    memset(g_vram, 0, sizeof(g_vram));
    memset(g_oam, 0, sizeof(g_oam));
    save_init();

    /* KEYINPUT (0x04000130, GBATEK "Keypad Input"): activa en BAJO
     * (0=tecla presionada, 1=no presionada) y bits10-15 SIEMPRE en 1 en
     * hardware real (sin uso, pero fijos) -- ver src/runtime/input.h.
     * El memset de g_io arriba lo deja en 0x0000, que afirmaría "las 10
     * teclas están presionadas a la vez" -- un estado que el hardware
     * real nunca tiene (ni con el cartucho recién puesto, sin ningún
     * input real todavía). El valor real de reposo es 0xFFFF. */
    mem_write16(UINT32_C(0x04000130), UINT16_C(0xFFFF));

    /* DISPCNT (0x04000000, GBATEK "LCD I/O Registers"): el BIOS real
     * deja la pantalla en "Forced Blank" (bit7, `0x0080`) antes de que
     * el juego tome control -- confirmado comparando contra la traza
     * golden de la Fase 2 (docs/DECISIONS.md 2026-10-22): hardware
     * real muestra pantalla BLANCA en el frame 0 (antes de que `main()`
     * termine de configurar los gráficos), mientras que el `memset` de
     * `g_io` arriba lo deja en `0x0000` -- sin Forced Blank, el
     * compositor (ver `compositor_render_frame()`) renderiza el
     * backdrop de la paleta (también en `0x0000` = negro) en vez del
     * blanco real. El juego mismo desactiva este bit una vez que
     * termina su configuración gráfica (patrón estándar del AGB SDK). */
    mem_write16(UINT32_C(0x04000000), UINT16_C(0x0080));

    /* SOUNDBIAS (0x04000088, GBATEK "Sound PWM Control"): los bits 1-9
     * son el nivel de BIAS, con valor de reset 100h -- o sea 0x0200
     * leyendo el registro entero. Ese offset es lo que convierte las
     * muestras CON SIGNO del mezclador en el valor SIN SIGNO de 10 bits
     * que entrega el DAC: sin el, la mitad negativa de cada onda se
     * recorta contra cero.
     *
     * Este juego nunca escribe SOUNDBIAS -- se apoya en el valor de
     * reset, como la mayoria. Con el `memset` de g_io dejandolo en 0, la
     * salida medida quedaba en el rango 0x000..0x0FE en vez de centrada
     * en 0x200: toda la onda pegada al piso y recortada. Encontrado al
     * conectar la salida de audio por primera vez (el usuario reporto
     * que nunca se escucho musica, ver docs/PROGRESS.md 2026-12-07). */
    mem_write16(UINT32_C(0x04000088), UINT16_C(0x0200));

    free(g_rom);
    g_rom = NULL;
    g_rom_size = 0;

    FILE *f = fopen(rom_path, "rb");
    if (!f) {
        fprintf(stderr, "bus_init: no se pudo abrir la ROM: %s\n", rom_path);
        return -1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0) {
        fprintf(stderr, "bus_init: ROM vacia o tamano invalido: %s\n", rom_path);
        fclose(f);
        return -1;
    }
    g_rom = (uint8_t *)malloc((size_t)size);
    if (!g_rom || fread(g_rom, 1, (size_t)size, f) != (size_t)size) {
        fprintf(stderr, "bus_init: lectura incompleta de la ROM: %s\n", rom_path);
        fclose(f);
        free(g_rom);
        g_rom = NULL;
        return -1;
    }
    fclose(f);
    g_rom_size = (uint32_t)size;
    return 0;
}

void bus_shutdown(void) {
    free(g_rom);
    g_rom = NULL;
    g_rom_size = 0;
}

uint32_t bus_rom_size(void) {
    return g_rom ? g_rom_size : 0;
}

int bus_rom_read(uint32_t offset, uint8_t *out, uint32_t length) {
    if (!g_rom || !out) { return 0; }
    if (length == 0) { return 1; }
    if (offset > g_rom_size || length > g_rom_size - offset) { return 0; }
    memcpy(out, &g_rom[offset], (size_t)length);
    return 1;
}

/* Escribe la copia de la ROM que vive en memoria. El camino normal de
 * escritura (mem_write8 y companía) IGNORA cualquier escritura a la
 * ventana de ROM, como el hardware real, y tiene que seguir haciendolo:
 * si el juego escribe ahi es un bug nuestro y queremos que se note, no
 * que corrompa datos en silencio.
 *
 * Esta funcion es la unica puerta para cambiarla, y existe para el motor
 * de mods (src/runtime/mod.c), que la usa UNA vez al arrancar, antes de
 * ejecutar nada. Esta aparte justamente para que la excepcion sea
 * explicita y auditable con un grep, en vez de aflojar la regla en el
 * camino comun. */
int bus_rom_write(uint32_t offset, const uint8_t *data, uint32_t length) {
    if (!g_rom || !data) { return 0; }
    if (length == 0) { return 1; }
    if (offset > g_rom_size || length > g_rom_size - offset) { return 0; }
    memcpy(&g_rom[offset], data, (size_t)length);
    return 1;
}

/* Resuelve una direccion a un puntero dentro de alguna region real,
 * aplicando el espejado de hardware documentado en GBATEK. NULL si cae
 * en una zona sin region mapeada (lee 0, ignora escrituras) o en una
 * region de solo lectura cuando `for_write` es verdadero (ignora la
 * escritura en vez de corromper memoria ajena). `*read_only` se marca si
 * la region existe pero es de solo lectura -- para poder loguear sin
 * abortar (a diferencia del doble de prueba de los tests de funciones
 * lifteadas, el bus real no puede darse el lujo de abortar: un juego
 * recompilado tiene que poder seguir corriendo).
 */
static uint8_t *resolve(uint32_t addr, int *read_only) {
    *read_only = 0;

    if (addr < BIOS_BASE + BIOS_SIZE) {
        *read_only = 1;
        return &g_bios[addr - BIOS_BASE];
    }
    if (addr >= EWRAM_BASE && addr < EWRAM_END) {
        return &g_ewram[(addr - EWRAM_BASE) % EWRAM_SIZE];
    }
    if (addr >= IWRAM_BASE && addr < IWRAM_END) {
        return &g_iwram[(addr - IWRAM_BASE) % IWRAM_SIZE];
    }
    if (addr >= IO_BASE && addr < IO_END) {
        uint32_t off = addr - IO_BASE;
        if (off >= IO_SIZE) {
            return NULL; /* 0x04000400-0x04FFFFFF: no usado */
        }
        return &g_io[off];
    }
    if (addr >= PALETTE_BASE && addr < PALETTE_END) {
        return &g_palette[(addr - PALETTE_BASE) % PALETTE_SIZE];
    }
    if (addr >= VRAM_BASE && addr < VRAM_END) {
        uint32_t off = (addr - VRAM_BASE) % VRAM_FOLD_PERIOD;
        if (off >= VRAM_SIZE) {
            /* Los ultimos 32 KB de cada espejo de 128 KB repiten los
             * ultimos 32 KB reales de VRAM (96 KB no es potencia de 2) --
             * GBATEK, "VRAM Mirroring". */
            off -= VRAM_FOLD_TAIL;
        }
        return &g_vram[off];
    }
    if (addr >= OAM_BASE && addr < OAM_END) {
        return &g_oam[(addr - OAM_BASE) % OAM_SIZE];
    }
    if (save_is_eeprom_port(addr)) {
        /* El puerto real de EEPROM cae DENTRO de la ventana de ROM
         * wait-state 2 -- hay que interceptarlo antes del espejo de
         * ROM genérico (si no, un acceso directo leería basura de la
         * ROM real en vez de ir al controlador de EEPROM). El acceso
         * real (protocolo DMA + sondeo directo) lo maneja
         * mem_read16()/dma.c, no esta tabla de punteros planos. */
        return NULL;
    }
    if ((addr >= ROM_WS0_BASE && addr < ROM_WS0_BASE + ROM_WINDOW_SIZE) ||
        (addr >= ROM_WS1_BASE && addr < ROM_WS1_BASE + ROM_WINDOW_SIZE) ||
        (addr >= ROM_WS2_BASE && addr < ROM_WS2_BASE + ROM_WINDOW_SIZE)) {
        uint32_t off = (addr - ROM_WS0_BASE) % ROM_WINDOW_SIZE;
        *read_only = 1;
        if (!g_rom || off >= g_rom_size) {
            /* Mas alla del tamano real de la ROM dentro de la ventana de
             * 32 MB: el hardware real devuelve un patron de "open bus"
             * basado en la direccion (ver GBATEK). No implementado
             * todavia -- se deja en 0, documentado en docs/DECISIONS.md. */
            return NULL;
        }
        return &g_rom[off];
    }
    if (addr >= SRAM_BASE && addr < SRAM_END) {
        /* Este juego usa EEPROM, no SRAM plana -- protocolo serie real
         * pendiente del paso "guardado" de la Fase 4 (ver arriba). */
        return NULL;
    }
    return NULL;
}

/* Resuelve byte a byte (no de a bloques de 2/4) a proposito: el pliegue
 * de VRAM (ver resolve()) puede caer justo en medio de un acceso de 16/32
 * bits, y cada byte individual puede necesitar un offset DISTINTO dentro
 * de g_vram -- resolver el bloque entero de una sola vez arriesgaba leer/
 * escribir fuera del buffer real en ese borde. */
static uint8_t read_byte(uint32_t addr) {
    /* Asienta una transferencia de DMA diferida si el canal
     * correspondiente ya acumulo suficiente g_cpu_cycles real (ver
     * dma.c, dma_settle_pending_reads() -- hallazgo 2026-10-24: el
     * DMA real es asincrono, el bit de enable de CNT_H debe seguir en
     * 1 durante el tiempo real de la transferencia, no limpiarse
     * sincronicamente). Chequeo barato para el camino comun (nada
     * pendiente, o la direccion no es un CNT_H de DMA) -- ver la
     * funcion misma. */
    dma_settle_pending_reads(addr);
    int read_only;
    uint8_t *p = resolve(addr, &read_only);
    return p ? *p : 0;
}

uint8_t mem_read8(uint32_t addr) {
    return read_byte(addr);
}

uint16_t mem_read16(uint32_t addr) {
    addr &= ~UINT32_C(1);
    if (save_is_eeprom_port(addr)) {
        /* Sondeo directo real de "escritura lista" (GBATEK) -- la
         * ÚNICA forma real de leer este puerto sin pasar por DMA. */
        return save_read_port_direct();
    }
    uint16_t lo = read_byte(addr);
    uint16_t hi = read_byte(addr + 1);
    return (uint16_t)(lo | (hi << 8));
}

uint32_t mem_read32(uint32_t addr) {
    addr &= ~UINT32_C(3);
    uint32_t b0 = read_byte(addr);
    uint32_t b1 = read_byte(addr + 1);
    uint32_t b2 = read_byte(addr + 2);
    uint32_t b3 = read_byte(addr + 3);
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}

/* IF (0x04000202, 16 bits): registro de interrupciones pendientes --
 * escribir un 1 en un bit lo LIMPIA (ack), no lo pone en 1 (GBATEK,
 * "Interrupt Control"). Es el unico registro de I/O con semantica de
 * escritura especial que hace falta hasta ahora (ver src/runtime/irq.c,
 * segundo subsistema de la Fase 4). */
#define REG_IF_LO UINT32_C(0x04000202)
#define REG_IF_HI UINT32_C(0x04000203)

static void write_byte(uint32_t addr, uint8_t value) {
    int read_only;
    uint8_t *p = resolve(addr, &read_only);
    if (!p || read_only) {
        return;
    }
    if (addr == REG_IF_LO || addr == REG_IF_HI) {
        *p = (uint8_t)(*p & ~value);
    } else {
        *p = value;
    }
}

void mem_write8(uint32_t addr, uint8_t value) {
    write_byte(addr, value);
}

void bus_raise_if(uint16_t mask) {
    int read_only;
    uint8_t *lo = resolve(REG_IF_LO, &read_only);
    uint8_t *hi = resolve(REG_IF_HI, &read_only);
    if (lo) {
        *lo = (uint8_t)(*lo | (mask & 0xFF));
    }
    if (hi) {
        *hi = (uint8_t)(*hi | (mask >> 8));
    }
}

/* Escritura de 16 bits que puede ser CNT_L de un timer (se redirige
 * ENTERA al motor, ver timer.c) o CNT_H de un timer (escritura plana
 * normal + aviso al motor DESPUES) o cualquier otra direccion
 * (escritura plana sin mas). Factorizado aparte porque mem_write32
 * necesita el mismo tratamiento partido en sus dos mitades de 16 bits
 * (ej. un `REG_DMA3CNT = ...`/`REG_TM1CNT = ...` combinado de 32 bits,
 * patron real ya confirmado para DMA en Fase 3 -- ver dma.c). */
static void write16_plain_or_special(uint32_t addr, uint16_t value) {
    if (timer_is_cnt_l(addr)) {
        timer_notify_cnt_l_write(addr, value);
        return;
    }
    write_byte(addr, (uint8_t)(value & 0xFF));
    write_byte(addr + 1, (uint8_t)(value >> 8));
    if (timer_is_cnt_h(addr)) {
        timer_notify_cnt_h_write(addr);
    }
    if (addr == REG_SOUNDCNT_H) {
        audio_notify_soundcnt_h_write();
    }
}

void mem_write16(uint32_t addr, uint16_t value) {
    addr &= ~UINT32_C(1);
    write16_plain_or_special(addr, value);
    dma_notify_cnt_write(addr);
}

void mem_write32(uint32_t addr, uint32_t value) {
    addr &= ~UINT32_C(3);
    write16_plain_or_special(addr, (uint16_t)(value & 0xFFFF));
    write16_plain_or_special(addr + 2, (uint16_t)(value >> 16));
    dma_notify_cnt_write(addr);
}
