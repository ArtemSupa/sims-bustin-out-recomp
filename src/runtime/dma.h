#ifndef RECOMP_DMA_H
#define RECOMP_DMA_H

#include <stdint.h>

/* Motor de DMA real del GBA (tercer subsistema de la Fase 4). 4 canales,
 * direcciones reales (GBATEK "DMA Transfer Channels"), ya confirmadas
 * contra datos reales del juego en Fase 3 (FUN_0803513c/08035164/
 * 08035188, "ClearGpuMemory": DMA3SAD/DAD/CNT verificados exactos, ver
 * docs/HARDWARE.md).
 */
#define REG_DMA0SAD   UINT32_C(0x040000B0)
#define REG_DMA0DAD   UINT32_C(0x040000B4)
#define REG_DMA0CNT_L UINT32_C(0x040000B8)
#define REG_DMA0CNT_H UINT32_C(0x040000BA)

#define REG_DMA1SAD   UINT32_C(0x040000BC)
#define REG_DMA1DAD   UINT32_C(0x040000C0)
#define REG_DMA1CNT_L UINT32_C(0x040000C4)
#define REG_DMA1CNT_H UINT32_C(0x040000C6)

#define REG_DMA2SAD   UINT32_C(0x040000C8)
#define REG_DMA2DAD   UINT32_C(0x040000CC)
#define REG_DMA2CNT_L UINT32_C(0x040000D0)
#define REG_DMA2CNT_H UINT32_C(0x040000D2)

#define REG_DMA3SAD   UINT32_C(0x040000D4)
#define REG_DMA3DAD   UINT32_C(0x040000D8)
#define REG_DMA3CNT_L UINT32_C(0x040000DC)
#define REG_DMA3CNT_H UINT32_C(0x040000DE)

/* Bits de CNT_H (16 bits, GBATEK). */
#define DMA_CNTH_DST_CTRL_SHIFT   5  /* 2 bits: 0=Inc,1=Dec,2=Fijo,3=Inc/Reload */
#define DMA_CNTH_SRC_CTRL_SHIFT   7  /* 2 bits: 0=Inc,1=Dec,2=Fijo,3=Prohibido */
#define DMA_CNTH_REPEAT           UINT16_C(0x0200)
#define DMA_CNTH_32BIT            UINT16_C(0x0400)
#define DMA_CNTH_GAMEPAK_DRQ      UINT16_C(0x0800) /* solo DMA3, no usado todavia */
#define DMA_CNTH_TIMING_SHIFT     12 /* 2 bits: 0=inmediato,1=VBlank,2=HBlank,3=especial */
#define DMA_CNTH_IRQ_ENABLE       UINT16_C(0x4000)
#define DMA_CNTH_ENABLE           UINT16_C(0x8000)

/* Llamada por el bus (src/runtime/bus.c) cada vez que una escritura
 * puede haber completado el registro CNT de un canal (CNT_H de 16 bits
 * solo, o CNT_L+CNT_H combinados de 32 bits -- ambas formas se ven en
 * código real ya confirmado). Si el canal quedó habilitado en modo
 * INMEDIATO (start timing = 0), ejecuta la transferencia ahora mismo,
 * con los mismos efectos que el hardware real (incluido el auto-clear
 * del bit de enable si no es modo repeat, y el IRQ si está habilitado).
 * No hace nada si `written_addr` no es un registro CNT de ningún canal,
 * o si el canal no quedó habilitado, o si el modo no es inmediato (los
 * otros 3 modos -- VBlank/HBlank/Especial -- quedan "armados" pero
 * inertes hasta que exista un driver real de timing que los dispare,
 * ver docs/DECISIONS.md).
 */
void dma_notify_cnt_write(uint32_t written_addr);

/* Llamada por el driver de timing real (src/runtime/ppu.c) cuando
 * ocurre un evento de sincronismo: `timing`=1 al ENTRAR a VBlank (una
 * sola vez por frame), `timing`=2 al ENTRAR a HBlank (una vez por
 * línea, las 228 líneas). Dispara la transferencia de cualquier canal
 * habilitado cuyos bits de timing de CNT_H coincidan -- reusa el mismo
 * motor que una transferencia inmediata (auto-clear si no hay repeat,
 * IRQ si corresponde).
 */
void dma_trigger_timing(uint32_t timing);

/* Como dma_trigger_timing(), pero para UN SOLO canal (`channel_index`
 * 0-3) -- lo usa src/runtime/audio.c para el pedido real de recarga
 * del FIFO de DMA Sound ("Especial", timing=3): el canal A siempre
 * recarga por DMA1 (`channel_index`=1), el B por DMA2 (=2), y el
 * disparo real es específico de CADA FIFO cuando ESE se queda a la
 * mitad -- no tiene sentido disparar los dos a la vez como haría
 * dma_trigger_timing(3) si por casualidad ambos canales estuvieran
 * armados en modo Especial. El video capture de DMA3 ("Especial"
 * también, otro significado) sigue sin disparador, ver
 * docs/DECISIONS.md.
 */
void dma_trigger_channel_if_matching(int channel_index, uint32_t timing);

/* Llamada por el bus (src/runtime/bus.c) antes de devolver el valor de
 * CUALQUIER lectura de memoria -- asienta (lazy) el auto-clear del bit
 * de enable y el IRQ de una transferencia disparada por CPU
 * (timing inmediato) si ya paso suficiente `g_cpu_cycles` real desde
 * que se disparo (ver dma.c, hallazgo 2026-10-24: el DMA real es
 * asincrono, un busy-wait real del juego sobre este bit debe poder
 * observarlo todavia en 1 mientras la transferencia esta en curso).
 * Chequeo barato para el camino comun (`addr` fuera del rango de los
 * 4 registros CNT_H, o nada pendiente). */
void dma_settle_pending_reads(uint32_t addr);

/* Llamada por `advance_one_line()` (src/runtime/scheduler.c) en CADA
 * linea real de PPU -- red de seguridad que asienta CUALQUIER
 * transferencia diferida que ya cumplio su objetivo de
 * `g_cpu_cycles`, sin depender de que el juego vuelva a leer el
 * registro (ver dma.c: una transferencia grande sin busy-wait
 * posterior -- ej. limpieza de VRAM -- dejaba el costo diferido
 * colgado para siempre sin este chequeo). */
void dma_settle_all_pending(void);

#endif /* RECOMP_DMA_H */
