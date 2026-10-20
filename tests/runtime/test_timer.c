/* Test funcional del motor de timers real (src/runtime/timer.c, cuarto
 * subsistema de la Fase 4). Dos partes:
 *
 * 1. Escenarios sintéticos de bajo nivel (sin funciones lifteadas):
 *    desborde + recarga + IRQ, prescaler fraccionado entre llamadas, y
 *    cascada (count-up) entre TM0 y TM1.
 * 2. Reusa FUN_08049870 (26 bytes, "configuración de Timer0" — ver
 *    docs/HARDWARE.md) por el bus real: escribe TM0CNT_H=0x80
 *    (enable + prescaler /1) y, de forma real pero NO obvia a simple
 *    vista, habilita el IRQ de TIMER1 (IE|=0x10) en vez del de Timer0
 *    (sería 0x08) — hallazgo real confirmado leyendo la ROM, consistente
 *    con el patrón "TM0 como contador rápido en cascada hacia TM1, que
 *    es el que dispara el IRQ" típico de audio GBA. No hace falta
 *    entender el resto del driver de sonido (deferido, ver
 *    docs/HARDWARE.md "FUN_0801f680") para confirmar esto — es
 *    autocontenida.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "timer.h"
#include "irq.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

extern void func_08049870(CpuState *cpu);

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

static void reset_timers(void) {
    /* Apaga los 4 canales Y limpia su valor de recarga latcheado --
     * sin esto, el reload de un escenario anterior (ej. 0xFFFF para
     * forzar un desborde inmediato) queda pegado en el motor y
     * contamina el siguiente escenario (encontrado como bug real del
     * TEST al correrlo, no del motor -- ver docs/DECISIONS.md). */
    mem_write16(REG_TM0CNT_H, 0);
    mem_write16(REG_TM1CNT_H, 0);
    mem_write16(REG_TM2CNT_H, 0);
    mem_write16(REG_TM3CNT_H, 0);
    mem_write16(REG_TM0CNT_L, 0);
    mem_write16(REG_TM1CNT_L, 0);
    mem_write16(REG_TM2CNT_L, 0);
    mem_write16(REG_TM3CNT_L, 0);
    mem_write16(REG_IF, 0xFFFFu);
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);
    mem_write16(REG_IME, 1u);

    /* --- Escenario 1: desborde + recarga + IRQ, prescaler /1. --- */
    reset_timers();
    mem_write16(REG_IE, IRQ_TIMER0);
    mem_write16(REG_TM0CNT_L, 0xFFF0u); /* recarga: 16 ticks hasta desbordar */
    mem_write16(REG_TM0CNT_H, (uint16_t)(TM_CNTH_ENABLE | TM_CNTH_IRQ_ENABLE));
    CHECK("TM0: contador recargado al arrancar", mem_read16(REG_TM0CNT_L), 0xFFF0u);
    timer_step(16); /* exactamente las vueltas necesarias para desbordar una vez */
    CHECK("TM0: tras desbordar, vuelve a la recarga", mem_read16(REG_TM0CNT_L), 0xFFF0u);
    CHECK("TM0: IRQ levantada en IF", mem_read16(REG_IF), IRQ_TIMER0);

    /* --- Escenario 2: prescaler /64, acumulado entre 2 llamadas. --- */
    reset_timers();
    mem_write16(REG_TM1CNT_L, 5u);
    mem_write16(REG_TM1CNT_H, (uint16_t)(TM_CNTH_ENABLE | 1u)); /* prescaler=1 -> /64 */
    timer_step(30); /* no alcanza para un tick completo (30 < 64) */
    CHECK("TM1: sin tick todavia (30 de 64 ciclos)", mem_read16(REG_TM1CNT_L), 5u);
    timer_step(34); /* 30+34=64 -> exactamente 1 tick */
    CHECK("TM1: 1 tick tras acumular 64 ciclos", mem_read16(REG_TM1CNT_L), 6u);

    /* --- Escenario 3: cascada (count-up) TM0 -> TM1. --- */
    reset_timers();
    mem_write16(REG_TM0CNT_L, 0xFFFFu); /* desborda en el primer tick */
    mem_write16(REG_TM0CNT_H, TM_CNTH_ENABLE);
    mem_write16(REG_TM1CNT_L, 10u);
    mem_write16(REG_TM1CNT_H, (uint16_t)(TM_CNTH_ENABLE | TM_CNTH_CASCADE | 3u /* prescaler alto, debe ignorarse */));
    timer_step(1); /* 1 solo ciclo: alcanza para que TM0 desborde una vez */
    CHECK("cascada: TM1 avanzo exactamente 1 por el desborde de TM0", mem_read16(REG_TM1CNT_L), 11u);
    mem_write16(REG_TM0CNT_H, 0); /* apaga TM0 -- si no, con recarga 0xFFFF desbordaria TODOS los ciclos siguientes */
    timer_step(5000); /* muchos ciclos: TM1 NO deberia moverse (no consume su propio prescaler en modo cascada) */
    CHECK("cascada: TM1 no se mueve por ciclos propios en modo count-up", mem_read16(REG_TM1CNT_L), 11u);

    /* --- Parte 2: FUN_08049870 real. --- */
    reset_timers();
    mem_write16(REG_IE, 0u);
    mem_write32(0x020008acu, 0u);
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08020000u | 1u;
    func_08049870(&cpu);

    CHECK("FUN_08049870: TM0CNT_H = 0x80 (enable + prescaler /1)",
          mem_read16(REG_TM0CNT_H), 0x80u);
    CHECK("FUN_08049870: habilita IRQ_TIMER1 en IE (0x10, NO Timer0)",
          mem_read16(REG_IE), IRQ_TIMER1);
    CHECK("FUN_08049870: flag en 0x020008ac puesto en 1",
          mem_read32(0x020008acu), 1u);
    /* El motor ya recargo TM0 al ver el enable -- confirma que la
     * escritura real de la ROM arranca el timer de verdad. */
    timer_step(1);
    CHECK("FUN_08049870: el timer real arrancado SI corre (1 tick)",
          mem_read16(REG_TM0CNT_L), 1u);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: motor de timers real -- desborde/recarga/IRQ, "
               "prescaler fraccionado entre llamadas, cascada TM0->TM1, "
               "confirmado ademas con FUN_08049870 real arrancando TM0 "
               "por el bus real\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
