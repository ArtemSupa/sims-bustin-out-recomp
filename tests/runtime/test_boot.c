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

#include "cpu.h"
#include "bus.h"
#include "bios.h"
#include "scheduler.h"
#include "dispatch_hook.h"
#include "ppu.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

extern void func_08000000(CpuState *cpu);

#define FRAME_LIMIT 5

static jmp_buf g_escape;
static int g_frames_done = 0;

static void bounded_vblank_wait(CpuState *cpu) {
    scheduler_wait_vblank(cpu);
    g_frames_done++;
    printf("  frame %d: VCOUNT=%u\n", g_frames_done, ppu_current_line());
    if (g_frames_done >= FRAME_LIMIT) {
        longjmp(g_escape, 1);
    }
}

int main(void) {
    int ok = (bus_init(ROM_PATH) == 0);
    if (!ok) {
        printf("FAIL: bus_init no pudo cargar %s\n", ROM_PATH);
        return 1;
    }

    bios_set_vblank_wait_hook(bounded_vblank_wait);
    dispatch_set_presync_hook(scheduler_presync_if_wait_primitive);

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u; /* stack System/User real, convencion ya usada en otros tests */

    printf("Arrancando func_08000000 (entry point real, 0x08000000)...\n");
    if (setjmp(g_escape) == 0) {
        func_08000000(&cpu);
        /* Si func_08000000 retorna SIN pasar por longjmp, es inesperado
         * -- el main real de un juego de GBA nunca vuelve. */
        printf("FAIL: func_08000000 retorno sin llegar a %d frames (volvio solo)\n", FRAME_LIMIT);
        bus_shutdown();
        return 1;
    }

    printf("OK: boot real llego a %d frames completos (VBlankIntrWait real, "
           "%d veces) sin abortar -- ver arriba el detalle por frame\n",
           g_frames_done, g_frames_done);
    bus_shutdown();
    return 0;
}
