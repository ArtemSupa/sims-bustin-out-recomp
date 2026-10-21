/* Test funcional de scheduler_tick() (src/runtime/scheduler.c), el tercer
 * punto de sincronizacion agregado para "modelar ciclos de CPU" (ver
 * docs/DECISIONS.md 2026-10-21 y tools/lifter/codegen.py estimate_cycles()):
 * a diferencia de scheduler_wait_vblank() (que el juego llama explicito via
 * swi 0x05) y scheduler_presync_if_wait_primitive() (direcciones de polling
 * ya conocidas de antemano), scheduler_tick() lo llama cycle_hook.h desde
 * CUALQUIER label de CUALQUIER funcion lifteada cuando el costo de ciclos
 * acumulado (g_cpu_cycles) se adelanta al hardware ya simulado.
 *
 * Reusa el mismo patron de test_irq.c (cadena real _user_irq_handler ->
 * dispatch_call -> VCount real func_0801fa28) para el caso de preservacion
 * de contexto, porque scheduler_tick() puede terminar sirviendo un IRQ real
 * dentro de su loop (via advance_one_line() -> irq_service()).
 *
 * NO incluye un test sintetico de reentrada: la unica forma de producir una
 * reentrada REAL de scheduler_tick() es que un handler de IRQ lifteado
 * llame a cycle_tick() (que codegen.py todavia no emite en cada label de
 * cada funcion -- eso es el siguiente paso del plan de ciclos de CPU, no
 * hecho todavia). Fabricar una reentrada sin ese mecanismo real seria
 * inventar un escenario que no corresponde a ningun camino de ejecucion
 * real (CLAUDE.md: nunca hacer trampa para que un test pase). La guarda
 * (g_advancing, compartida con scheduler_wait_vblank) ya se ejercito real
 * esta sesion durante la investigacion del cuelgue de test_boot -- ver
 * docs/DECISIONS.md 2026-10-21 -- y test_boot la ejercitara de nuevo de
 * forma real en cuanto el tick quede conectado en el codigo generado.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "irq.h"
#include "ppu.h"
#include "scheduler.h"
#include "cycle_hook.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

#define EWRAM_BASE 0x02000000u

/* Mismas direcciones reales que test_irq.c (ver ese archivo para el
 * detalle de la evidencia). */
#define TABLE_PTR_SLOT   0x03001ce4u
#define REAL_TABLE_BASE  0x03004290u
#define VCOUNT_SLOT_OFF  0x08u

static int g_failures = 0;
#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        uint64_t a_ = (uint64_t)(actual);                                   \
        uint64_t e_ = (uint64_t)(expected);                                 \
        if (a_ != e_) {                                                     \
            printf("FAIL: %s (obtenido=%llu, esperado=%llu)\n", desc,       \
                (unsigned long long)a_, (unsigned long long)e_);            \
            g_failures++;                                                   \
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

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = EWRAM_BASE + 0x3000;

    /* --- Caso 1: camino rapido (no-op) -- g_cpu_cycles ya al dia con el
     * hardware (ambos en 0 al arranque), scheduler_tick() no debe avanzar
     * nada. */
    cycle_reset();
    check_true("arranca en linea 0", ppu_current_line() == 0u);
    scheduler_tick(&cpu);
    check_true("camino rapido: linea sigue en 0 (nada que ponerse al dia)",
        ppu_current_line() == 0u);
    CHECK("camino rapido: g_cpu_cycles sin cambios", g_cpu_cycles, 0u);

    /* --- Caso 2: avance basico -- g_cpu_cycles adelantado exactamente 3
     * lineas; scheduler_tick() debe avanzar el hardware exactamente esas
     * 3 lineas (ni una mas: el loop para apenas se alcanza el snapshot). */
    g_cpu_cycles = (uint64_t)PPU_CYCLES_PER_LINE * 3u;
    scheduler_tick(&cpu);
    check_true("avance basico: linea avanzo exactamente a 3",
        ppu_current_line() == 3u);
    CHECK("avance basico: g_cpu_cycles no lo toca scheduler_tick",
        g_cpu_cycles, (uint64_t)PPU_CYCLES_PER_LINE * 3u);

    /* --- Caso 3: preservacion de contexto durante un tick que sirve un
     * IRQ real -- setup identico a test_irq.c, pero disparado por el
     * cruce NATURAL de linea dentro del loop de scheduler_tick(), no por
     * una llamada directa a irq_service(). Vcount objetivo: 3 lineas mas
     * adelante de donde quedo el caso anterior (linea 3 -> linea 6). */
    const uint32_t vcount_target = 6u;
    mem_write32(TABLE_PTR_SLOT, REAL_TABLE_BASE);
    mem_write32(REAL_TABLE_BASE + VCOUNT_SLOT_OFF, 0x0801fa29u);
    const uint32_t struct_ptr_slot = 0x03004280u;
    const uint32_t ie_shadow_addr = 0x03001da0u;
    const uint32_t struct_addr = EWRAM_BASE + 0x100;
    mem_write32(struct_ptr_slot, struct_addr);
    mem_write32(struct_addr + 0x8, 0);
    mem_write32(struct_addr + 0x28, 100);
    mem_write16(ie_shadow_addr, 0x0002);
    mem_write16(REG_IME, 1u);
    mem_write16(REG_IE, IRQ_VCOUNT);
    mem_write16(REG_DISPSTAT,
        (uint16_t)(DISPSTAT_VCOUNT_IRQ_EN | (vcount_target << DISPSTAT_VCOUNT_SHIFT)));

    /* Valores distintivos en registros caller-saved reales (r0-r3/r12) --
     * si scheduler_tick() no preserva el contexto completo alrededor del
     * avance (igual que scheduler_presync_if_wait_primitive(), ver
     * scheduler.c), el handler de VCount real (func_0801fa28) los pisaria
     * y este test lo detectaria. */
    cpu.r0 = 0xAAAAAAAAu;
    cpu.r1 = 0xBBBBBBBBu;
    cpu.r2 = 0xCCCCCCCCu;
    cpu.r3 = 0xDDDDDDDDu;
    cpu.r12 = 0xEEEEEEEEu;
    const uint32_t sp_before = cpu.sp;
    const uint32_t lr_before = cpu.lr;

    /* 4 lineas mas (linea 3 -> linea 7), suficiente para cruzar la linea
     * 6 (el vcount-match) dentro del propio loop de scheduler_tick(). */
    g_cpu_cycles += (uint64_t)PPU_CYCLES_PER_LINE * 4u;
    scheduler_tick(&cpu);

    check_true("preservacion de contexto: linea avanzo a 7",
        ppu_current_line() == 7u);
    CHECK("preservacion de contexto: IRQ real disparo el handler real de VCount "
          "(contador incrementado)",
        mem_read32(struct_addr + 0x28), 101u);
    CHECK("preservacion de contexto: IF quedo ackeado (write-1-clear real)",
        mem_read16(REG_IF), 0u);
    CHECK("preservacion de contexto: r0 preservado", cpu.r0, 0xAAAAAAAAu);
    CHECK("preservacion de contexto: r1 preservado", cpu.r1, 0xBBBBBBBBu);
    CHECK("preservacion de contexto: r2 preservado", cpu.r2, 0xCCCCCCCCu);
    CHECK("preservacion de contexto: r3 preservado", cpu.r3, 0xDDDDDDDDu);
    CHECK("preservacion de contexto: r12 preservado", cpu.r12, 0xEEEEEEEEu);
    CHECK("preservacion de contexto: sp preservado", cpu.sp, sp_before);
    CHECK("preservacion de contexto: lr preservado", cpu.lr, lr_before);

    mem_write16(REG_IE, 0u);
    mem_write16(REG_IME, 0u);
    mem_write16(REG_DISPSTAT, 0u);

    /* --- Caso 4: invariante post-scheduler_wait_vblank() -- al volver de
     * esperar un VBlank real, g_cpu_cycles nunca debe quedar por detras de
     * lo que el hardware ya simulo (si no, la logica de juego acumularia
     * un "credito" de ciclos sin respaldo real -- exactamente el problema
     * que este modelo busca resolver). g_cpu_cycles (linea 7) esta MUY
     * por detras de donde va a terminar el hardware (linea 160), asi que
     * el sync debe moverlo hacia adelante. */
    scheduler_wait_vblank(&cpu);
    check_true("post-wait_vblank: alcanzo la linea 160 (VBlank real)",
        ppu_current_line() == 160u);
    CHECK("post-wait_vblank: g_cpu_cycles sincronizado con el hardware "
          "(160 lineas completas de 1232 ciclos)",
        g_cpu_cycles, (uint64_t)PPU_CYCLES_PER_LINE * 160u);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: scheduler_tick() -- camino rapido, avance basico, "
               "preservacion de contexto durante un IRQ real servido desde "
               "adentro del loop, e invariante de sincronizacion post-"
               "scheduler_wait_vblank(), los 4 contra el hardware real "
               "(bus/ppu/timer/irq)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
