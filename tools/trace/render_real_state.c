/* Renderiza con NUESTRO compositor un estado de video capturado del
 * HARDWARE REAL, y escribe el framebuffer resultante.
 *
 * POR QUE EXISTE. Comparar nuestro framebuffer contra el de BizHawk
 * frame-por-frame solo funciona mientras las dos corridas estan en el
 * MISMO estado de juego. En una sesion larga eso dura poco: medido, con
 * la partida grabada del usuario las dos divergen antes del frame 1000
 * (basta el desfase de animacion ya conocido), y a partir de ahi el
 * personaje ni siquiera esta en el mismo lugar -- comparar es inutil.
 *
 * Esta herramienta rompe esa dependencia: carga en nuestro bus la VRAM,
 * la paleta, la OAM y los registros de PPU que el hardware real tenia en
 * un frame concreto, corre `compositor_render_frame()` sobre ESE estado,
 * y escribe el resultado. Si nuestro renderizador es correcto, el
 * resultado tiene que ser la captura real de ese frame -- sin importar
 * en que punto del juego este cada corrida.
 *
 * O sea: aisla el RENDERIZADOR del resto del emulador. Un bug de sprites
 * deja de necesitar que el juego llegue al mismo lado.
 *
 * Uso:
 *   render_real_state <dir_volcados> <frame> <registros.txt> <salida.bin>
 *
 * `registros.txt`: una linea `0xDIRECCION=0xVALOR` por registro (16 bits),
 * tipicamente generada desde `tools/trace/ppu_feature_probe.lua`, que es
 * la unica forma de conocer los registros WRITE-ONLY (scroll, ventanas,
 * BLDY) del hardware real.
 *
 * La salida son 240*160*3 bytes RGB8 crudos, el mismo formato que vuelca
 * test_boot -- asi que `tools/trace/screen_to_png.py` la convierte a PNG
 * sin cambios.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bus.h"
#include "compositor.h"
#include "bg_render.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

typedef struct { const char *name; uint32_t base; uint32_t size; } Region;

static const Region REGIONS[] = {
    {"ewram",  UINT32_C(0x02000000), UINT32_C(0x40000)},
    {"iwram",  UINT32_C(0x03000000), UINT32_C(0x8000)},
    {"palram", UINT32_C(0x05000000), UINT32_C(0x400)},
    {"vram",   UINT32_C(0x06000000), UINT32_C(0x18000)},
    {"oam",    UINT32_C(0x07000000), UINT32_C(0x400)},
};
#define REGION_COUNT ((int)(sizeof(REGIONS) / sizeof(REGIONS[0])))

static int load_region(const char *dir, int frame, const Region *r) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/frame%d_%s.bin", dir, frame, r->name);
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "no se pudo abrir %s\n", path);
        return 0;
    }
    for (uint32_t i = 0; i < r->size; i++) {
        int c = fgetc(f);
        if (c == EOF) { break; }
        mem_write8(r->base + i, (uint8_t)c);
    }
    fclose(f);
    return 1;
}

/* Los registros se escriben DESPUES de las regiones a proposito: algunas
 * escrituras a I/O tienen efectos de lado en nuestro bus (DMA, IRQ), y
 * queremos que el ultimo estado que vea el compositor sea el del hardware
 * real, no el que quede de rebote al cargar memoria. */
static int load_registers(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "no se pudo abrir %s\n", path);
        return 0;
    }
    char line[256];
    int n = 0;
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || line[0] == '\n') { continue; }
        unsigned addr = 0, value = 0;
        if (sscanf(line, "%x=%x", &addr, &value) == 2) {
            mem_write16((uint32_t)addr, (uint16_t)value);
            n++;
        }
    }
    fclose(f);
    fprintf(stderr, "registros cargados: %d\n", n);
    return 1;
}

int main(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr,
            "uso: %s <dir_volcados> <frame> <registros.txt> <salida.bin>\n",
            argv[0]);
        return 2;
    }
    const char *dir = argv[1];
    int frame = atoi(argv[2]);
    const char *regs = argv[3];
    const char *out_path = argv[4];

    if (bus_init(ROM_PATH) != 0) {
        fprintf(stderr, "no se pudo cargar la ROM en %s\n", ROM_PATH);
        return 1;
    }
    for (int i = 0; i < REGION_COUNT; i++) {
        if (!load_region(dir, frame, &REGIONS[i])) { return 1; }
    }
    if (!load_registers(regs)) { return 1; }

    static uint16_t fb[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
    compositor_render_frame(fb);

    FILE *out = fopen(out_path, "wb");
    if (!out) {
        fprintf(stderr, "no se pudo escribir %s\n", out_path);
        return 1;
    }
    /* Misma expansion de 5 a 8 bits que usa dump_screen() de test_boot,
     * para que la salida sea comparable sin conversiones extra. */
    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            uint16_t v = fb[y][x];
            uint8_t r5 = (uint8_t)(v & 0x1Fu);
            uint8_t g5 = (uint8_t)((v >> 5) & 0x1Fu);
            uint8_t b5 = (uint8_t)((v >> 10) & 0x1Fu);
            fputc((r5 << 3) | (r5 >> 2), out);
            fputc((g5 << 3) | (g5 >> 2), out);
            fputc((b5 << 3) | (b5 >> 2), out);
        }
    }
    fclose(out);
    bus_shutdown();
    fprintf(stderr, "escrito %s\n", out_path);
    return 0;
}
