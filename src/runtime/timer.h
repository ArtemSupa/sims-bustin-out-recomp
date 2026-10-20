#ifndef RECOMP_TIMER_H
#define RECOMP_TIMER_H

#include <stdint.h>

/* Motor de timers real del GBA (cuarto subsistema de la Fase 4). 4
 * canales, direcciones reales (GBATEK "Timer Registers") -- TM0CNT_H
 * (0x04000102) confirmado contra datos reales del juego
 * (FUN_08049870, ya lifteada: escribe 0x80 ahi = enable + prescaler
 * /1, ver docs/HARDWARE.md).
 */
#define REG_TM0CNT_L UINT32_C(0x04000100)
#define REG_TM0CNT_H UINT32_C(0x04000102)
#define REG_TM1CNT_L UINT32_C(0x04000104)
#define REG_TM1CNT_H UINT32_C(0x04000106)
#define REG_TM2CNT_L UINT32_C(0x04000108)
#define REG_TM2CNT_H UINT32_C(0x0400010A)
#define REG_TM3CNT_L UINT32_C(0x0400010C)
#define REG_TM3CNT_H UINT32_C(0x0400010E)

/* Bits de CNT_H (16 bits, GBATEK). */
#define TM_CNTH_PRESCALER_MASK UINT16_C(0x0003) /* 0=/1,1=/64,2=/256,3=/1024 */
#define TM_CNTH_CASCADE        UINT16_C(0x0004) /* "count-up timing", TM1-3 solo */
#define TM_CNTH_IRQ_ENABLE     UINT16_C(0x0040)
#define TM_CNTH_ENABLE         UINT16_C(0x0080)

/* True si `addr` es el CNT_L o el CNT_H de algún canal (usado por
 * src/runtime/bus.c para decidir si una escritura necesita pasar por el
 * motor en vez de ser almacenamiento plano). */
int timer_is_cnt_l(uint32_t addr);
int timer_is_cnt_h(uint32_t addr);

/* Llamada por el bus EN VEZ de la escritura plana cuando `addr` es un
 * CNT_L: actualiza el valor de recarga latcheado. Si el canal no está
 * corriendo, también refleja el valor en el contador visible (así es
 * como se ve en hardware real antes de arrancar el timer); si YA está
 * corriendo, la escritura NO toca el contador en vivo (solo quedará
 * disponible la próxima vez que se recargue), tal como documenta
 * GBATEK. */
void timer_notify_cnt_l_write(uint32_t addr, uint16_t value);

/* Llamada por el bus DESPUÉS de la escritura plana (normal) de CNT_H:
 * si el bit de enable pasó de 0 a 1, recarga el contador desde el valor
 * de recarga latcheado y resetea el acumulador de prescaler (arranque
 * real de hardware). */
void timer_notify_cnt_h_write(uint32_t addr);

/* Avanza los 4 timers por `cycles` ciclos de CPU. Nada la llama
 * todavía de forma automática -- el main loop real que cuenta ciclos
 * de ejecución es trabajo de la Fase 5 (ver docs/DECISIONS.md); por
 * ahora es la primitiva que ese loop va a llamar cuando exista, y la
 * que los tests usan para ejercitar el motor de forma sintética.
 */
void timer_step(uint32_t cycles);

#endif /* RECOMP_TIMER_H */
