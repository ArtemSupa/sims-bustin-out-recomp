#include "dma.h"
#include "bus.h"
#include "irq.h"

typedef struct {
    uint32_t sad, dad, cnt_l, cnt_h;
    uint32_t count_mask;  /* 14 bits para DMA0-2, 16 bits para DMA3 (GBATEK) */
    uint32_t max_count;   /* valor real cuando el campo de cantidad lee 0 */
    uint16_t irq_bit;
} DmaChannel;

static const DmaChannel CHANNELS[4] = {
    {REG_DMA0SAD, REG_DMA0DAD, REG_DMA0CNT_L, REG_DMA0CNT_H, 0x3FFFu, 0x4000u, IRQ_DMA0},
    {REG_DMA1SAD, REG_DMA1DAD, REG_DMA1CNT_L, REG_DMA1CNT_H, 0x3FFFu, 0x4000u, IRQ_DMA1},
    {REG_DMA2SAD, REG_DMA2DAD, REG_DMA2CNT_L, REG_DMA2CNT_H, 0x3FFFu, 0x4000u, IRQ_DMA2},
    {REG_DMA3SAD, REG_DMA3DAD, REG_DMA3CNT_L, REG_DMA3CNT_H, 0xFFFFu, 0x10000u, IRQ_DMA3},
};

/* Direccion de control (campo de 2 bits de CNT_H): 0/3=incrementar
 * (3="incrementar y recargar" solo tiene sentido en modo repeat, que
 * todavia no se dispara de verdad -- se trata igual que incrementar,
 * ver docs/DECISIONS.md), 1=decrementar, 2=fijo. */
static int32_t addr_step(uint32_t ctrl2bit, int32_t size) {
    switch (ctrl2bit) {
        case 1: return -size;
        case 2: return 0;
        default: return size; /* 0 y 3 */
    }
}

static void run_transfer(const DmaChannel *ch, uint16_t cnt_h) {
    uint32_t src = mem_read32(ch->sad);
    uint32_t dst = mem_read32(ch->dad);

    uint32_t count = mem_read16(ch->cnt_l) & ch->count_mask;
    if (count == 0) {
        count = ch->max_count;
    }

    int32_t size = (cnt_h & DMA_CNTH_32BIT) ? 4 : 2;
    int32_t src_step = addr_step((cnt_h >> DMA_CNTH_SRC_CTRL_SHIFT) & 0x3u, size);
    int32_t dst_step = addr_step((cnt_h >> DMA_CNTH_DST_CTRL_SHIFT) & 0x3u, size);

    for (uint32_t i = 0; i < count; i++) {
        if (size == 4) {
            mem_write32(dst, mem_read32(src));
        } else {
            mem_write16(dst, mem_read16(src));
        }
        src = (uint32_t)((int64_t)src + src_step);
        dst = (uint32_t)((int64_t)dst + dst_step);
    }

    if (!(cnt_h & DMA_CNTH_REPEAT)) {
        /* Auto-clear real del bit de enable al terminar una transferencia
         * sin repeat (GBATEK). Se escribe directo el byte alto de CNT_H
         * con mem_write8 (NO mem_write16/32) a propósito: esas dos SÍ
         * disparan dma_notify_cnt_write() de nuevo (ver bus.c) -- usar la
         * misma via hubiera re-entrado a run_transfer() en bucle si el
         * canal tuviera, ademas, modo inmediato configurado. */
        uint8_t hi = (uint8_t)(cnt_h >> 8);
        hi &= (uint8_t)~0x80u; /* bit15 de CNT_H = bit7 del byte alto */
        mem_write8(ch->cnt_h + 1, hi);
    }

    if (cnt_h & DMA_CNTH_IRQ_ENABLE) {
        irq_raise(ch->irq_bit);
    }
}

void dma_notify_cnt_write(uint32_t written_addr) {
    for (int i = 0; i < 4; i++) {
        const DmaChannel *ch = &CHANNELS[i];
        if (written_addr != ch->cnt_h && written_addr != ch->cnt_l) {
            continue;
        }
        uint16_t cnt_h = mem_read16(ch->cnt_h);
        if (!(cnt_h & DMA_CNTH_ENABLE)) {
            return;
        }
        uint32_t timing = (cnt_h >> DMA_CNTH_TIMING_SHIFT) & 0x3u;
        if (timing != 0) {
            /* VBlank/HBlank/Especial: queda armado, el disparo real pasa
             * por dma_trigger_timing() (ver abajo), llamada por ppu.c en
             * cada entrada a VBlank/HBlank -- ya existe desde que se
             * implemento el timing real de la PPU. "Especial" (DMA1/2 =
             * FIFO de audio, DMA3 = video capture) sigue sin disparador,
             * ver docs/DECISIONS.md. */
            return;
        }
        run_transfer(ch, cnt_h);
        return;
    }
}

void dma_trigger_timing(uint32_t timing) {
    for (int i = 0; i < 4; i++) {
        const DmaChannel *ch = &CHANNELS[i];
        uint16_t cnt_h = mem_read16(ch->cnt_h);
        if (!(cnt_h & DMA_CNTH_ENABLE)) {
            continue;
        }
        uint32_t ch_timing = (cnt_h >> DMA_CNTH_TIMING_SHIFT) & 0x3u;
        if (ch_timing != timing) {
            continue;
        }
        run_transfer(ch, cnt_h);
    }
}
