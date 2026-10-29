#include "scheduler.h"
#include "cycle_hook.h"
#include "ppu.h"
#include "timer.h"
#include "irq.h"
#include "dma.h"

#include <stdio.h>
#include <stdlib.h>

/* Margen de seguridad: un VBlank real siempre llega dentro de una
 * vuelta completa de 228 lineas (si DISPSTAT/IE/IME de verdad dejan
 * pasar el IRQ, el cruce de linea real a 160 ocurre SIEMPRE,
 * independiente de esos bits -- ver nota mas abajo). Si esto se
 * dispara es un bug real del runtime (ppu_step dejo de avanzar), no un
 * caso de uso real a tolerar en silencio. */
#define VBLANK_WAIT_LINE_CAP (PPU_LINES_PER_FRAME + 16u)

/* Guarda de reentrada (ver docs/DECISIONS.md -- bug real encontrado el
 * mismo dia que esta funcion se escribio, pero recien EXPUESTO despues:
 * el handler real de VBlank, durante SU PROPIA ejecucion, hace una
 * cadena de llamadas real -- FUN_0801f680 -> mixer de audio ->
 * func_03000c48 -> ... -- que puede terminar reentrando a
 * FUN_0801f970 (el MISMO wait primitive) DESDE ADENTRO de un servicio
 * de IRQ ya en curso. Sin esta guarda, la llamada interna hace su
 * propio `CpuState saved = *cpu; ...; *cpu = saved;` ANIDADO, pisando
 * el guardado de la llamada EXTERNA -- confirmado con gdb: produce la
 * misma corrupcion de registros (r3, usado por el loop de
 * FUN_0801f970 como constante propia) que el bug original de Fase 5
 * ya documentado, pero via reentrada en vez de falta de guardado. */
static int g_advancing = 0;

/* Ciclos de hardware ya simulados (PPU/timers/IRQ) -- ver
 * docs/DECISIONS.md 2026-10-21, "modelar ciclos de CPU". Separado de
 * `g_cpu_cycles` (src/runtime/cycle_hook.h, cuenta cuanto costo la
 * logica de juego lifteada) porque ambos avanzan por mecanismos
 * distintos: este solo por `advance_one_line()` (abajo), el otro por
 * cada instruccion lifteada. */
static uint64_t g_hw_cycles = 0;

/* Ver scheduler.h, scheduler_set_frame_hook(). NULL por defecto -- sin
 * registrar, cero costo extra (un load + un test por linea). */
static SchedulerFrameHook g_frame_hook = NULL;
static uint32_t g_frame_hook_last_line = UINT32_C(0xFFFFFFFF);

void scheduler_set_frame_hook(SchedulerFrameHook hook) {
    g_frame_hook = hook;
}

/* Un "paso" real de hardware: una linea de PPU, sus timers, y cualquier
 * IRQ que haya quedado pendiente en el camino -- compartido entre
 * scheduler_wait_vblank() (avanza hasta el proximo VBlank real) y
 * scheduler_tick() (avanza hasta ponerse al dia con g_cpu_cycles). */
static void advance_one_line(CpuState *cpu) {
    ppu_step(PPU_CYCLES_PER_LINE);
    timer_step(PPU_CYCLES_PER_LINE);

    /* Atiende CUALQUIER IRQ real que haya quedado pendiente en esta
     * linea (no solo VBlank) -- igual que la CPU real, que despierta
     * ante cualquier interrupcion habilitada mientras espera, no solo
     * la que el llamador original tiene en mente. */
    if (irq_pending()) {
        irq_service(cpu);
    }
    g_hw_cycles += PPU_CYCLES_PER_LINE;

    /* Red de seguridad para transferencias DMA "disparar y olvidar"
     * (ver dma.h/dma.c, dma_settle_all_pending(): sin esto, una
     * transferencia grande sin busy-wait posterior -- ej. limpieza de
     * VRAM -- dejaba su costo diferido colgado para siempre porque
     * nadie volvia a leer su CNT_H). */
    dma_settle_all_pending();

    if (g_frame_hook) {
        uint32_t line = ppu_current_line();
        if (g_frame_hook_last_line != PPU_VISIBLE_LINES && line == PPU_VISIBLE_LINES) {
            g_frame_hook(cpu);
        }
        g_frame_hook_last_line = line;
    }
}

void scheduler_wait_vblank(CpuState *cpu) {
    if (g_advancing) {
        /* Reentrada real detectada: un IRQ ya en servicio (dentro de
         * esta misma llamada, mas abajo en la pila) termino, via su
         * propia cadena de llamadas reales, intentando esperar OTRO
         * VBlank -- un ISR real nunca haria esto (no hay "esperar una
         * interrupcion" valido desde DENTRO de otra). Confirmado con
         * gdb: ocurre via FUN_0801f680 (handler real de VBlank) -> el
         * mixer de audio -> ... -> FUN_0801f970 de nuevo, el mismo
         * camino de la "voz 8" ya documentado como el limite practico
         * real de timing sin modelar ciclos (ver docs/DECISIONS.md
         * 2026-10-21). Abortar con mensaje claro en vez de o bien
         * silenciar la reentrada (el `return` sin avanzar nada dejaria
         * a la invocacion anidada en un loop infinito sin progreso,
         * nunca devolviendo el control al IRQ externo) o colgarse sin
         * explicacion (CLAUDE.md: nunca esconder un problema real). */
        fprintf(stderr,
            "scheduler_wait_vblank: REENTRADA detectada -- un IRQ en "
            "servicio intento esperar OTRO VBlank desde adentro (ver "
            "docs/DECISIONS.md 2026-10-21, el camino de la voz 8 del "
            "mixer de audio); esto NO deberia ser alcanzable en un ISR "
            "real, es consecuencia del limite de timing ya documentado\n");
        abort();
    }
    g_advancing = 1;

    uint32_t last_line = ppu_current_line();
    for (uint32_t lines_advanced = 0; ; lines_advanced++) {
        if (lines_advanced > VBLANK_WAIT_LINE_CAP) {
            fprintf(stderr,
                "scheduler_wait_vblank: no se alcanzo VBlank en %u lineas "
                "-- esto es un bug real del runtime (ppu_step no avanza), "
                "no un timeout esperable\n",
                (unsigned)VBLANK_WAIT_LINE_CAP);
            abort();
        }

        advance_one_line(cpu);

        uint32_t line = ppu_current_line();
        /* El cruce estructural a la linea 160 ocurre siempre, lo haya
         * habilitado o no el juego como IRQ real (DISPSTAT bit3/IE
         * bit0) -- a proposito NO se reproduce el cuelgue real de
         * hardware que ocurriria si un juego llamara VBlankIntrWait sin
         * haber habilitado ese IRQ antes (bug real de juego, sin
         * llamador real que lo dispare en esta ROM, ver
         * docs/DECISIONS.md). */
        if (last_line != PPU_VISIBLE_LINES && line == PPU_VISIBLE_LINES) {
            break;
        }
        last_line = line;
    }

    /* El hardware avanzo ~280896 ciclos reales mientras la CPU lifteada
     * estaba idle de verdad (polling de BIOS) -- poner g_cpu_cycles a la
     * par evita que se acumule un "credito" de ciclos que la logica de
     * juego gastaria despues sin que ningun avance de hardware real lo
     * respalde (exactamente el problema que este modelo de ciclos busca
     * resolver: decisiones de juego que ocurren sin relacion al tiempo
     * real). */
    if (g_cpu_cycles < g_hw_cycles) {
        g_cpu_cycles = g_hw_cycles;
    }
    g_advancing = 0;
}

/* Tercer punto de sincronizacion (ver docs/DECISIONS.md 2026-10-21,
 * "modelar ciclos de CPU"): a diferencia de scheduler_wait_vblank() (que
 * el JUEGO llama explicitamente para esperar un VBlank) y de
 * scheduler_presync_if_wait_primitive() (que dispatch_call() llama en
 * una direccion conocida de antemano), esto lo llama el HOOK de ciclos
 * (cycle_hook.h) desde CUALQUIER label de CUALQUIER funcion lifteada,
 * cada vez que el costo acumulado de instrucciones ya ejecutadas
 * (g_cpu_cycles) se adelanta al hardware ya simulado (g_hw_cycles). Esto
 * es la aproximacion deliberada a una interrupcion asincrona real: en
 * hardware real el IRQ puede llegar en CUALQUIER instruccion, no solo en
 * las pocas direcciones ya conocidas de polling manual. */
void scheduler_tick(CpuState *cpu) {
    if (g_advancing) {
        return;
    }

    /* Snapshot antes del loop: advance_one_line() puede terminar
     * sirviendo un IRQ cuyo handler lifteado el mismo suma a
     * g_cpu_cycles (via su propio cycle_tick). Sin este snapshot, un
     * handler que cueste mas que una linea (1232 ciclos) empujaria el
     * objetivo hacia adelante en cada vuelta y este loop perseguiria una
     * cola que nunca alcanza. */
    const uint64_t target = g_cpu_cycles;
    if (target <= g_hw_cycles) {
        return;
    }

    g_advancing = 1;

    /* Simula el banking automatico de una interrupcion asincrona real:
     * ahora puede "llegar" en cualquier label de cualquier funcion (no
     * solo en la direccion fija de scheduler_presync_if_wait_primitive),
     * y una interrupcion real siempre preserva el contexto completo del
     * codigo interrumpido. Mismo mecanismo, misma justificacion que esa
     * funcion (ver mas abajo). */
    CpuState saved = *cpu;

    while (target > g_hw_cycles) {
        advance_one_line(cpu);
    }

    *cpu = saved;   /* g_cpu_cycles/g_hw_cycles son globales: no se revierten */
    g_advancing = 0;
}

/* Direcciones reales de la ROM identificadas como rutinas de "esperar
 * una interrupcion ya ocurrida" que NO pasan por swi (ver scheduler.h).
 * FUN_0801f970: confirmado por evidencia cruzada (docs/DECISIONS.md
 * 2026-10-21) -- limpia bit0 de IWRAM 0x03001da0 y hace polling de ese
 * mismo bit, que FUN_0801f680 (handler real de VBlank) de verdad pone
 * en 1, con la misma convencion de bits ya confirmada para
 * VCount/HBlank/Timer0/Timer3 en docs/HARDWARE.md. */
static const uint32_t WAIT_PRIMITIVE_ADDRS[] = {
    UINT32_C(0x0801f970),
};
#define WAIT_PRIMITIVE_COUNT \
    (sizeof(WAIT_PRIMITIVE_ADDRS) / sizeof(WAIT_PRIMITIVE_ADDRS[0]))

int scheduler_is_wait_primitive(uint32_t addr) {
    for (size_t i = 0; i < WAIT_PRIMITIVE_COUNT; i++) {
        if (WAIT_PRIMITIVE_ADDRS[i] == addr) {
            return 1;
        }
    }
    return 0;
}

void scheduler_presync_if_wait_primitive(CpuState *cpu, uint32_t target) {
    if (scheduler_is_wait_primitive(target)) {
        /* Esto se inserta a mitad de una secuencia de polling real (sin
         * ningun bl/swi real en ese punto del codigo original -- ver
         * presync_addrs en tools/lifter/codegen.py), simulando una
         * interrupcion ASINCRONA real. En hardware real, una
         * interrupcion asincrona SIEMPRE preserva el contexto completo
         * de registros del codigo interrumpido (banking automatico de
         * CPU + el push/pop del propio handler) -- a diferencia de un
         * swi real (ver bios_set_vblank_wait_hook/scheduler_wait_vblank
         * sin este guardado), que SI puede destruir r0-r3/r12 segun la
         * convencion de llamada real de ARM (caller-saved), porque ahi
         * SI hay una "llamada" real en el codigo original. Por eso el
         * guardado/restauracion completo va ACA (especifico a este
         * mecanismo), no en scheduler_wait_vblank en si -- ver
         * docs/DECISIONS.md 2026-10-21 (bug real encontrado: sin esto,
         * el handler de IRQ real pisaba cpu->r3, usado por el loop de
         * FUN_0801f970 como constante propia entre iteraciones). */
        CpuState saved = *cpu;
        scheduler_wait_vblank(cpu);
        *cpu = saved;
    }
}
