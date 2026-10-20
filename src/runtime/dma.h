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
 * IRQ si corresponde). `timing`=3 ("Especial": FIFO de audio en DMA1/2,
 * video capture en DMA3) no tiene disparador todavía, ver
 * docs/DECISIONS.md.
 */
void dma_trigger_timing(uint32_t timing);

#endif /* RECOMP_DMA_H */
