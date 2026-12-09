/* Primer intento REAL de arranque de punta a punta (Fase 5): llama a
 * `func_08000000` (el entry point real, 0x08000000, modo ARM) con el
 * bus REAL, el motor de DMA/IRQ/timers/PPU reales, el HLE de BIOS real
 * (incluido `VBlankIntrWait` via `scheduler_wait_vblank()`), y la tabla
 * de dispatch COMPLETA (`generated/dispatch_table.c`, 390/390).
 *
 * Esto es exploratorio a propósito: es la PRIMERA vez que se ejecuta la
 * cadena real completa (`FUN_08000000` -> `FUN_080000c0` ->
 * `FUN_080000ec` -> ... -> `main` en `0x08025C0C`, con sus 29
 * funciones reales de inicialización -- NINGUNA estaba investigada
 * individualmente, solo stubeadas en el test de Fase 3 de `main`) y,
 * dentro del loop infinito real de `main`, de `VBlankIntrWait` ->
 * `_user_irq_handler` real -> el handler REAL de VBlank
 * (`FUN_0801f680`, 342 bytes, deferido explícitamente por ser lógica
 * de juego -- ver docs/HARDWARE.md) y sus 8 dependencias reales. No se
 * investiga nada de eso a mano: se deja correr el código YA lifteado y
 * se observa qué pasa, consistente con el criterio de Fase 5 del
 * CLAUDE.md ("corrigiendo la primera divergencia cada vez").
 *
 * Como `main` real nunca retorna (correcto: ningún main() de GBA
 * vuelve a la BIOS), hace falta una salida de arnés -- mismo técnica
 * ya establecida en Fase 3 para el test de `FUN_08027cac`
 * (`setjmp`/`longjmp`): acá el hook de `VBlankIntrWait` registrado es
 * un wrapper que llama al real `scheduler_wait_vblank()` y hace
 * `longjmp` de vuelta a este test tras un número fijo de frames.
 */
#include <setjmp.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "cpu.h"
#include "bus.h"
#include "mod.h"
#include "save.h"
#include "bios.h"
#include "scheduler.h"
#include "dispatch_hook.h"
#include "cycle_hook.h"
#include "stack_balance.h"
#include "audio.h"
#include "ppu.h"
#include "compositor.h"
#include "input.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

extern void func_08000000(CpuState *cpu);

#define FRAME_LIMIT 120

static jmp_buf g_escape;
static int g_frames_done = 0;
static uint64_t g_cycles_prev_frame = 0;
static int g_frame_limit = FRAME_LIMIT;

/* Arnés determinista con input (ver docs/DECISIONS.md 2026-10-22,
 * "GIRO IMPORTANTE" -- sims_play bajo gdb NO es determinista en ciclos
 * porque ritma frames con reloj de pared real; este test SÍ lo es,
 * mismo mecanismo de siempre (setjmp/longjmp + scheduler_wait_vblank),
 * así que correrlo repetidas veces bajo gdb da el MISMO ciclo cada vez.
 * BOOT_INPUT_CSV (opcional): ruta a un CSV con el mismo formato que
 * usan los probes de BizHawk (tools/trace/inputs/*.csv), "frame,Up,
 * Down,Left,Right,A,B,L,R,Select,Start" -- un 1/0 por botón, UN frame
 * de pulso cada vez que aparece una fila (no "mantenido": un frame sin
 * fila = sin ningún botón apretado ESE frame, igual semántica que
 * joypad.set() de BizHawk en los probes ya existentes). Sin la
 * variable seteada, cero cambio de comportamiento (nunca se llama
 * input_set_keys(), igual que antes de este cambio). */
#define MAX_INPUT_FRAMES 8192
static uint16_t g_input_mask[MAX_INPUT_FRAMES];
static int g_has_input_table = 0;

static void load_input_csv(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) {
        printf("FAIL: no se pudo abrir BOOT_INPUT_CSV=%s\n", path);
        exit(1);
    }
    char line[256];
    if (!fgets(line, sizeof(line), f)) { fclose(f); return; } /* header */
    while (fgets(line, sizeof(line), f)) {
        int frame, up, down, left, right, a, b, l, r, sel, start;
        int n = sscanf(line, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d",
            &frame, &up, &down, &left, &right, &a, &b, &l, &r, &sel, &start);
        if (n != 11) continue;
        if (frame < 0 || frame >= MAX_INPUT_FRAMES) continue;
        uint16_t mask = 0;
        if (up)    mask |= KEY_UP;
        if (down)  mask |= KEY_DOWN;
        if (left)  mask |= KEY_LEFT;
        if (right) mask |= KEY_RIGHT;
        if (a)     mask |= KEY_A;
        if (b)     mask |= KEY_B;
        if (l)     mask |= KEY_L;
        if (r)     mask |= KEY_R;
        if (sel)   mask |= KEY_SELECT;
        if (start) mask |= KEY_START;
        g_input_mask[frame] = mask;
    }
    fclose(f);
    g_has_input_table = 1;
}

/* Si está seteada, BOOT_TRACE_OUT_DIR hace que cada frame vuelque los
 * mismos datos crudos que tools/trace/record_trace.lua vuelca desde
 * BizHawk (EWRAM/IWRAM/VRAM/PALRAM/OAM + framebuffer convertido a RGB8)
 * -- usado por tests/compare_boot_trace.py para comparar nuestra
 * simulación contra una traza golden de la Fase 2. Sin la variable
 * seteada, este test corre exactamente igual que antes (ningún cambio
 * de comportamiento para el chequeo rápido de `ctest -R boot`). */
/* Contador de muestras de audio: dice si el juego esta produciendo
 * sonido y a que frecuencia real lo hace (la marca el timer que el
 * propio juego configura para alimentar el FIFO, no nosotros). Util
 * como diagnostico: un cero aca significa que no hay audio que
 * reproducir, y eso es muy distinto de "hay audio pero no se oye". */
/* BOOT_AUDIO_WAV=<ruta>: ademas de contar, escribe las muestras a un
 * WAV. El audio es la unica parte del runtime que no se puede verificar
 * mirando: con un archivo, cualquiera lo escucha y lo compara contra una
 * grabacion del juego real, sin depender de "a mi me sonaba bien". */
static FILE *g_audio_wav = NULL;
static uint32_t g_audio_wav_samples = 0;

static void wav_write_u32(FILE *f, uint32_t v) {
    fputc((int)(v & 0xFFu), f);        fputc((int)((v >> 8) & 0xFFu), f);
    fputc((int)((v >> 16) & 0xFFu), f); fputc((int)((v >> 24) & 0xFFu), f);
}
static void wav_write_u16(FILE *f, uint16_t v) {
    fputc((int)(v & 0xFFu), f); fputc((int)((v >> 8) & 0xFFu), f);
}

/* Cabecera con los tamanios en cero: se reescriben al cerrar, cuando ya
 * se sabe cuantas muestras salieron. */
static void wav_open(const char *path) {
    g_audio_wav = fopen(path, "wb");
    if (!g_audio_wav) { return; }
    fwrite("RIFF", 1, 4, g_audio_wav); wav_write_u32(g_audio_wav, 0);
    fwrite("WAVEfmt ", 1, 8, g_audio_wav);
    wav_write_u32(g_audio_wav, 16);
    wav_write_u16(g_audio_wav, 1);              /* PCM */
    wav_write_u16(g_audio_wav, 2);              /* estereo, como el DAC real */
    wav_write_u32(g_audio_wav, 16384);          /* Hz reales del juego */
    wav_write_u32(g_audio_wav, 16384 * 4);      /* bytes por segundo */
    wav_write_u16(g_audio_wav, 4);              /* alineacion de bloque */
    wav_write_u16(g_audio_wav, 16);             /* bits por muestra */
    fwrite("data", 1, 4, g_audio_wav); wav_write_u32(g_audio_wav, 0);
}

static void wav_close(void) {
    if (!g_audio_wav) { return; }
    uint32_t data_bytes = g_audio_wav_samples * 4u; /* 2 canales x 16 bits */
    fseek(g_audio_wav, 4, SEEK_SET);  wav_write_u32(g_audio_wav, 36u + data_bytes);
    fseek(g_audio_wav, 40, SEEK_SET); wav_write_u32(g_audio_wav, data_bytes);
    fclose(g_audio_wav);
    g_audio_wav = NULL;
}

static uint64_t g_audio_samples = 0;
static uint64_t g_audio_nonsilent = 0;
static uint16_t g_audio_min = 0xFFFF, g_audio_max = 0;
static void count_audio_sample(uint16_t left, uint16_t right) {
    g_audio_samples++;
    /* 0x200 es el punto medio del DAC (silencio). Contar cuantas
     * muestras se apartan de ahi distingue "hay sonido" de "el
     * dispositivo abre pero sale silencio", que es una confusion facil
     * y cara de cometer. Se cuenta un cuadro como con senal si CUALQUIERA
     * de los dos lados se aparta: este juego usa el canal A solo a la
     * izquierda y el B solo a la derecha, asi que un lado puede estar en
     * silencio mientras el otro suena. */
    if (left != 0x200u || right != 0x200u) { g_audio_nonsilent++; }
    uint16_t lo = (left < right) ? left : right;
    uint16_t hi = (left > right) ? left : right;
    if (lo < g_audio_min) { g_audio_min = lo; }
    if (hi > g_audio_max) { g_audio_max = hi; }
    if (g_audio_wav) {
        /* Misma conversion que usa la capa de SDL: el DAC da 10 bits sin
         * signo centrados en 0x200, un valor por lado. */
        wav_write_u16(g_audio_wav, (uint16_t)(int16_t)(((int32_t)left - 0x200) * 64));
        wav_write_u16(g_audio_wav, (uint16_t)(int16_t)(((int32_t)right - 0x200) * 64));
        g_audio_wav_samples++;
    }
}

static const char *g_trace_out_dir = NULL;
static int g_trace_every = 1;

/* ------------------------------------------------------------------ */
/* Sonda de direcciones por frame (BOOT_WATCH_ADDRS)                   */
/* ------------------------------------------------------------------ */
/* Vuelca el valor de unas pocas direcciones de memoria UNA VEZ POR
 * FRAME a un CSV. Existe porque la forma de investigar que funciona en
 * este proyecto es "medir el mismo dato en los dos lados y buscar el
 * primer frame donde difieren" (asi se resolvio la animacion de paleta),
 * y hasta ahora el lado NUESTRO de esa medicion se hacia leyendo los
 * volcados completos de BOOT_TRACE_OUT_DIR -- 600 MB de archivos para
 * mirar dos bytes.
 *
 * El formato de salida es EXACTAMENTE el mismo que produce
 * tools/trace/iwram_watch.lua del lado de BizHawk, para que comparar sea
 * un `diff` y no un script.
 *
 * Formato de la variable: "nombre@hex:tam,nombre@hex:tam,..."
 * donde `tam` es 1, 2 o 4 bytes. Ejemplo (los dos indices de escena, ver
 * docs/HARDWARE.md):
 *   BOOT_WATCH_ADDRS="escena@03004350:1,fase@03004360:1"
 */
#define WATCH_MAX 16

typedef struct {
    char     name[32];
    uint32_t addr;
    uint32_t size;
} WatchEntry;

static WatchEntry g_watch[WATCH_MAX];
static int        g_watch_count = 0;
static FILE      *g_watch_file = NULL;

static void watch_parse(const char *spec) {
    const char *p = spec;
    while (*p && g_watch_count < WATCH_MAX) {
        const char *at = strchr(p, '@');
        if (!at) { break; }
        size_t namelen = (size_t)(at - p);
        if (namelen >= sizeof(g_watch[0].name)) { namelen = sizeof(g_watch[0].name) - 1; }
        memcpy(g_watch[g_watch_count].name, p, namelen);
        g_watch[g_watch_count].name[namelen] = '\0';
        char *end = NULL;
        g_watch[g_watch_count].addr = (uint32_t)strtoul(at + 1, &end, 16);
        uint32_t size = 1;
        if (end && *end == ':') {
            size = (uint32_t)strtoul(end + 1, &end, 10);
        }
        if (size != 1 && size != 2 && size != 4) { size = 1; }
        g_watch[g_watch_count].size = size;
        g_watch_count++;
        if (!end || !*end) { break; }
        p = (*end == ',') ? end + 1 : end;
    }
}

static void watch_open(const char *spec) {
    watch_parse(spec);
    if (g_watch_count == 0) { return; }
    const char *out = getenv("BOOT_WATCH_OUT");
    g_watch_file = out ? fopen(out, "w") : stdout;
    if (!g_watch_file) { g_watch_file = stdout; }
    fprintf(g_watch_file, "frame");
    for (int i = 0; i < g_watch_count; i++) {
        fprintf(g_watch_file, ",%s", g_watch[i].name);
    }
    fprintf(g_watch_file, "\n");
}

static void watch_sample(int frame) {
    if (!g_watch_file) { return; }
    fprintf(g_watch_file, "%d", frame);
    for (int i = 0; i < g_watch_count; i++) {
        uint32_t v;
        switch (g_watch[i].size) {
        case 2:  v = mem_read16(g_watch[i].addr); break;
        case 4:  v = mem_read32(g_watch[i].addr); break;
        default: v = mem_read8(g_watch[i].addr); break;
        }
        fprintf(g_watch_file, ",0x%0*X", (int)(g_watch[i].size * 2), v);
    }
    fprintf(g_watch_file, "\n");
}

static void dump_region(int frame, const char *name, uint32_t addr, uint32_t size) {
    char path[600];
    snprintf(path, sizeof(path), "%s/frame%d_%s.bin", g_trace_out_dir, frame, name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    for (uint32_t i = 0; i < size; i++) {
        uint8_t b = mem_read8(addr + i);
        fputc(b, f);
    }
    fclose(f);
}

/* Convierte el framebuffer nativo de GBA (BGR555: bits0-4=R, 5-9=G,
 * 10-14=B, GBATEK "LCD Color Palettes") a RGB8 con la expansión
 * estándar de 5 a 8 bits ((v<<3)|(v>>2)) y vuelca los píxeles crudos
 * (240*160*3 bytes, fila por fila) -- mismo layout que decode_png_rgb8
 * en tools/trace/png_decode.py produce al decodificar un screenshot
 * real de BizHawk, así que el hash es comparable directo. */
static void dump_screen(int frame) {
    static uint16_t fb[GBA_SCREEN_HEIGHT][GBA_SCREEN_WIDTH];
    compositor_render_frame(fb);
    char path[600];
    snprintf(path, sizeof(path), "%s/frame%d_screen.bin", g_trace_out_dir, frame);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    for (int y = 0; y < GBA_SCREEN_HEIGHT; y++) {
        for (int x = 0; x < GBA_SCREEN_WIDTH; x++) {
            uint16_t v = fb[y][x];
            uint8_t r5 = (uint8_t)(v & 0x1Fu);
            uint8_t g5 = (uint8_t)((v >> 5) & 0x1Fu);
            uint8_t b5 = (uint8_t)((v >> 10) & 0x1Fu);
            uint8_t r8 = (uint8_t)((r5 << 3) | (r5 >> 2));
            uint8_t g8 = (uint8_t)((g5 << 3) | (g5 >> 2));
            uint8_t b8 = (uint8_t)((b5 << 3) | (b5 >> 2));
            fputc(r8, f);
            fputc(g8, f);
            fputc(b8, f);
        }
    }
    fclose(f);
}

static void bounded_vblank_wait(CpuState *cpu) {
    scheduler_wait_vblank(cpu);
    g_frames_done++;
    /* Ciclos de CPU gastados por la logica de juego lifteada durante
     * ESTE frame (ver docs/DECISIONS.md 2026-10-21, "modelar ciclos de
     * CPU") -- sirve para calibrar contra BizHawk mas adelante (paso 9
     * del plan): cuanto mas cerca de PPU_CYCLES_PER_FRAME, mas realista
     * el pacing entre decisiones de juego y VBlanks reales. */
    uint64_t cycles_this_frame = g_cpu_cycles - g_cycles_prev_frame;
    g_cycles_prev_frame = g_cpu_cycles;
    printf("  VBlankIntrWait #%d: VCOUNT=%u, ciclos de CPU acumulados desde "
        "el anterior=%llu (hw/frame=%u)\n",
        g_frames_done, ppu_current_line(),
        (unsigned long long)cycles_this_frame, (unsigned)PPU_CYCLES_PER_FRAME);
}

/* Contador de "frames NATURALES de hardware" (ver scheduler.h,
 * scheduler_set_frame_hook() -- NO es lo mismo que g_frames_done
 * arriba: ese cuenta llamadas reales a VBlankIntrWait, que el juego
 * puede tardar muchos VBlanks naturales en hacer la primera vez (la
 * secuencia de inicializacion de `main()` sola tarda ~35 frames
 * naturales de hardware antes de su primer VBlankIntrWait real) --
 * esto es lo que de verdad corresponde al "frame N" de una traza de
 * BizHawk, que avanza 1 frame natural por iteracion sin importar qué
 * esté haciendo el código del juego en el medio. */
static int g_hw_frames_done = 0;

static void on_natural_frame(CpuState *cpu) {
    (void)cpu;
    int frame_idx = g_hw_frames_done; /* 0-indexado, igual que record_trace.lua */
    g_hw_frames_done++;
    if (g_has_input_table) {
        uint16_t mask = (frame_idx < MAX_INPUT_FRAMES) ? g_input_mask[frame_idx] : 0;
        input_set_keys(mask);
        input_check_irq();
    }
    watch_sample(frame_idx);
    /* BOOT_TRACE_EVERY: volcar 1 de cada N frames. Un volcado completo
     * son ~500 KB por frame (EWRAM+IWRAM+VRAM+paleta+OAM+framebuffer),
     * asi que una corrida larga llena cientos de GB sin necesidad --
     * casi siempre lo que se quiere mirar son unos pocos frames. */
    if (g_trace_out_dir && g_trace_every > 1 && (frame_idx % g_trace_every) != 0) {
        if (g_hw_frames_done >= g_frame_limit) { longjmp(g_escape, 1); }
        return;
    }
    if (g_trace_out_dir) {
        dump_region(frame_idx, "ewram", UINT32_C(0x02000000), UINT32_C(0x00040000));
        dump_region(frame_idx, "iwram", UINT32_C(0x03000000), UINT32_C(0x00008000));
        dump_region(frame_idx, "vram", UINT32_C(0x06000000), UINT32_C(0x00018000));
        dump_region(frame_idx, "palram", UINT32_C(0x05000000), UINT32_C(0x00000400));
        dump_region(frame_idx, "oam", UINT32_C(0x07000000), UINT32_C(0x00000400));
        dump_screen(frame_idx);
    }
    if (g_hw_frames_done >= g_frame_limit) {
        longjmp(g_escape, 1);
    }
}

int main(void) {
    g_trace_out_dir = getenv("BOOT_TRACE_OUT_DIR");
    const char *frame_limit_env = getenv("BOOT_FRAME_LIMIT");
    if (frame_limit_env) {
        g_frame_limit = atoi(frame_limit_env);
    }
    const char *trace_every_env = getenv("BOOT_TRACE_EVERY");
    if (trace_every_env) {
        g_trace_every = atoi(trace_every_env);
        if (g_trace_every < 1) { g_trace_every = 1; }
    }
    const char *watch_env = getenv("BOOT_WATCH_ADDRS");
    if (watch_env && watch_env[0]) {
        watch_open(watch_env);
    }
    const char *input_csv_env = getenv("BOOT_INPUT_CSV");
    if (input_csv_env) {
        load_input_csv(input_csv_env);
    }
    int ok = (bus_init(ROM_PATH) == 0);
    if (!ok) {
        printf("FAIL: bus_init no pudo cargar %s\n", ROM_PATH);
        return 1;
    }

    /* Partida guardada. Sin esto el boot es siempre una partida nueva, y
     * entonces NUNCA se llega al juego de verdad: las pantallas profundas
     * (la casa, las misiones) estan a miles de frames de input que habria
     * que grabar a mano. Con el .sav del usuario cargado, unas pocas
     * teclas desde el titulo alcanzan -- y ahi es donde viven las cosas
     * que todavia faltan (las funciones que corren interpretadas, el
     * alpha blending que el menu nunca pide).
     *
     * Solo LEE el archivo. Nada aca lo vuelve a escribir: una partida es
     * del usuario y un test no tiene por que poder pisarla. */
    const char *save_path = getenv("BOOT_SAVE");
    if (save_path && save_path[0]) {
        int r = save_load_file(save_path);
        if (r > 0) {
            printf("partida: cargada de %s\n", save_path);
        } else {
            printf("partida: NO se pudo cargar %s (r=%d)\n", save_path, r);
        }
    }

    /* Mods: la misma cadena que usa sims_play (src/platform/sdl_platform.c),
     * para poder VERIFICAR un mod sin ventana -- se corre el boot con el
     * parche puesto y se compara el framebuffer contra el de sin parche.
     * Sin esto, la unica forma de saber si un mod funciona seria que el
     * usuario lo mire, y eso no es una prueba repetible. */
    const char *mods_path = getenv("BOOT_MODS");
    if (mods_path && mods_path[0]) {
        int n_rangos = 0;
        const ModCodeRange *rangos = mod_lifted_code_ranges(&n_rangos);
        mod_set_code_ranges(rangos, n_rangos);
        int n = mod_load_file(mods_path);
        if (n > 0) {
            printf("mods: %d cargados de %s\n", n, mods_path);
            mod_apply_all();
        } else {
            printf("mods: %s no aporto ningun mod (n=%d)\n", mods_path, n);
        }
    }

    const char *wav_path = getenv("BOOT_AUDIO_WAV");
    if (wav_path && wav_path[0]) { wav_open(wav_path); }
    audio_set_sample_hook(count_audio_sample);
    bios_set_vblank_wait_hook(bounded_vblank_wait);
    dispatch_set_presync_hook(scheduler_presync_if_wait_primitive);
    cycle_set_tick_hook(scheduler_tick);
    scheduler_set_frame_hook(on_natural_frame);

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u; /* stack System/User real, convencion ya usada en otros tests */

    printf("Arrancando func_08000000 (entry point real, 0x08000000)...\n");
    if (setjmp(g_escape) == 0) {
        func_08000000(&cpu);
        /* Si func_08000000 retorna SIN pasar por longjmp, es inesperado
         * -- el main real de un juego de GBA nunca vuelve. */
        printf("FAIL: func_08000000 retorno sin llegar a %d frames naturales "
               "de hardware (volvio solo)\n", g_frame_limit);
        bus_shutdown();
        return 1;
    }

    printf("OK: boot real llego a %d frames NATURALES de hardware (de los "
           "cuales %d fueron VBlankIntrWait real del juego) sin abortar -- "
           "ver arriba el detalle por VBlankIntrWait\n",
           g_hw_frames_done, g_frames_done);
    /* Informe de balance de pila (ver src/runtime/stack_balance.h). El
     * aviso por funcion CULPABLE ya salio por stderr en el momento en que
     * se detecto; esto deja el cuadro completo -- incluido el arrastre --
     * en un archivo ordenado, para `BOOT_STACK_REPORT=<ruta>`. */
    const char *stack_report = getenv("BOOT_STACK_REPORT");
    if (stack_report && stack_report[0]) {
        stack_balance_write_report(stack_report);
    }
    printf("balance de pila: %llu retorno(s) desbalanceado(s) en %d funcion(es) "
           "distintas\n", (unsigned long long)stack_balance_total_events(),
           stack_balance_count());
    printf("audio: %llu muestras en %d frames (~%.0f Hz), %llu con senal "
           "(%.1f%%), rango 0x%03X..0x%03X\n",
           (unsigned long long)g_audio_samples, g_hw_frames_done,
           g_hw_frames_done ? (double)g_audio_samples / g_hw_frames_done * 59.7275 : 0.0,
           (unsigned long long)g_audio_nonsilent,
           g_audio_samples ? 100.0 * (double)g_audio_nonsilent / (double)g_audio_samples : 0.0,
           g_audio_samples ? g_audio_min : 0u, g_audio_max);
    wav_close();
    bus_shutdown();
    return 0;
}
