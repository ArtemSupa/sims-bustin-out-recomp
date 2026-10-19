#ifndef RECOMP_IRQ_H
#define RECOMP_IRQ_H

#include <stdint.h>

#include "cpu.h"

/* Controlador de interrupciones del GBA (segundo subsistema de la Fase 4,
 * "IRQ y VBlank" en el orden sugerido del CLAUDE.md). Direcciones reales
 * de los 3 registros de control (GBATEK "Interrupt Control"):
 *   IE   0x04000200 (16 bits) -- que tipos de IRQ puede atender la CPU
 *   IF   0x04000202 (16 bits) -- que tipos de IRQ estan pendientes;
 *        escribir un 1 en un bit lo LIMPIA (ack), no lo pone en 1 --
 *        implementado como caso especial en src/runtime/bus.c
 *   IME  0x04000208 (16 bits, solo bit0 significativo) -- habilitador
 *        maestro
 *
 * Bits de IE/IF, mismo orden que la tabla de 13 sub-handlers ya
 * identificada en Fase 1/3 (ver docs/HARDWARE.md, "_user_irq_handler").
 */
#define REG_IE   UINT32_C(0x04000200)
#define REG_IF   UINT32_C(0x04000202)
#define REG_IME  UINT32_C(0x04000208)

#define IRQ_VBLANK   UINT16_C(0x0001)
#define IRQ_HBLANK   UINT16_C(0x0002)
#define IRQ_VCOUNT   UINT16_C(0x0004)
#define IRQ_TIMER0   UINT16_C(0x0008)
#define IRQ_TIMER1   UINT16_C(0x0010)
#define IRQ_TIMER2   UINT16_C(0x0020)
#define IRQ_TIMER3   UINT16_C(0x0040)
#define IRQ_SERIAL   UINT16_C(0x0080)
#define IRQ_DMA0     UINT16_C(0x0100)
#define IRQ_DMA1     UINT16_C(0x0200)
#define IRQ_DMA2     UINT16_C(0x0400)
#define IRQ_DMA3     UINT16_C(0x0800)
#define IRQ_KEYPAD   UINT16_C(0x1000)
#define IRQ_GAMEPAK  UINT16_C(0x2000)

/* Marca `mask` como pendiente en IF. Refleja el hardware real: cada
 * periferico (PPU, timer, DMA, etc.) pone su propio bit en IF cuando su
 * condicion ocurre, sin importar IE (IE solo decide si la CPU la atiende,
 * no si queda registrada) -- es responsabilidad de QUIEN llama a
 * irq_raise() haber chequeado antes el habilitador propio del periferico
 * (ej. DISPSTAT bit3 para VBlank; ese chequeo todavia no existe, ver
 * docs/DECISIONS.md -- lo agrega el subsistema que corresponda cuando
 * exista un driver de tiempo real que lo dispare).
 */
void irq_raise(uint16_t mask);

/* True si IME && (IE & IF) != 0 -- la CPU tiene al menos una interrupcion
 * habilitada Y pendiente que atender. */
int irq_pending(void);

/* Si irq_pending(), invoca el manejador maestro real ya lifteado y
 * probado (`_user_irq_handler`, func_03001ba0 en 0x03001BA0) -- ESTE
 * codigo decide la prioridad entre los 13 tipos, indexa la tabla real de
 * sub-handlers en 0x03004290, y hace el ack de IF, exactamente como en
 * hardware real (no se reimplementa esa logica aca, se reusa la funcion
 * ya lifteada).
 *
 * No hace falta simular el banco de registros IRQ del ARM7TDMI (r13_irq/
 * r14_irq/spsr_irq) ni el cambio de modo de CPU: en hardware real, la
 * BIOS (que no shippeamos, HLE pendiente) hace ESE trabajo en su propio
 * vector de excepcion y despues llama a `_user_irq_handler` como una
 * subrutina NORMAL ("mov lr,pc; bx r0" desde modo System, convencion
 * estandar del AGB SDK) -- por eso `_user_irq_handler` termina con un
 * retorno comun (`bx lr`), no con una instruccion de retorno de
 * excepcion. Llamarla directo con el `cpu` actual (mismo sp, lr de
 * scratch) es fiel a esa convencion, no una simplificacion que invente
 * comportamiento.
 */
void irq_service(CpuState *cpu);

#endif /* RECOMP_IRQ_H */
