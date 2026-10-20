#include "timer.h"
#include "bus.h"
#include "irq.h"
#include "audio.h"

typedef struct {
    uint32_t cnt_l, cnt_h;
    uint16_t reload;
    uint16_t counter;
    uint32_t subticks;
    int was_enabled;
    uint16_t irq_bit;
} TimerChannel;

static TimerChannel CH[4] = {
    {REG_TM0CNT_L, REG_TM0CNT_H, 0, 0, 0, 0, IRQ_TIMER0},
    {REG_TM1CNT_L, REG_TM1CNT_H, 0, 0, 0, 0, IRQ_TIMER1},
    {REG_TM2CNT_L, REG_TM2CNT_H, 0, 0, 0, 0, IRQ_TIMER2},
    {REG_TM3CNT_L, REG_TM3CNT_H, 0, 0, 0, 0, IRQ_TIMER3},
};

/* 2 bits de prescaler (GBATEK): 0=/1, 1=/64, 2=/256, 3=/1024. */
static const uint32_t PRESCALER_SHIFT[4] = {0u, 6u, 8u, 10u};

static int find_channel(uint32_t addr, int want_h) {
    for (int i = 0; i < 4; i++) {
        if (want_h ? (addr == CH[i].cnt_h) : (addr == CH[i].cnt_l)) {
            return i;
        }
    }
    return -1;
}

int timer_is_cnt_l(uint32_t addr) { return find_channel(addr, 0) >= 0; }
int timer_is_cnt_h(uint32_t addr) { return find_channel(addr, 1) >= 0; }

/* Refleja el contador en vivo en el almacenamiento plano del bus, SIN
 * pasar por mem_write16 (eso re-entraria a timer_notify_cnt_l_write,
 * que interpretaria el valor como una recarga nueva en vez de un
 * reflejo del contador -- mismo tipo de recursion que se evito en
 * dma.c con el auto-clear del enable, ver docs/DECISIONS.md). */
static void sync_visible(int idx) {
    uint16_t v = CH[idx].counter;
    mem_write8(CH[idx].cnt_l, (uint8_t)(v & 0xFFu));
    mem_write8(CH[idx].cnt_l + 1, (uint8_t)(v >> 8));
}

static int channel_enabled(int idx) {
    return (mem_read16(CH[idx].cnt_h) & TM_CNTH_ENABLE) != 0;
}

static int channel_cascade(int idx) {
    return (mem_read16(CH[idx].cnt_h) & TM_CNTH_CASCADE) != 0;
}

static void tick_once(int idx) {
    CH[idx].counter = (uint16_t)(CH[idx].counter + 1u);
    if (CH[idx].counter == 0u) {
        /* Desbordo de 0xFFFF a 0x0000: recarga real + IRQ + cascada. */
        CH[idx].counter = CH[idx].reload;
        if (mem_read16(CH[idx].cnt_h) & TM_CNTH_IRQ_ENABLE) {
            irq_raise(CH[idx].irq_bit);
        }
        if (idx < 3 && channel_enabled(idx + 1) && channel_cascade(idx + 1)) {
            tick_once(idx + 1);
        }
        /* Solo TM0/TM1 pueden ser el reloj de muestreo de DMA Sound
         * (SOUNDCNT_H bit10/bit14 elige entre esos dos nomas, GBATEK) --
         * TM2/TM3 nunca disparan nada de audio. */
        if (idx == 0 || idx == 1) {
            audio_on_timer_overflow(idx);
        }
    }
    sync_visible(idx);
}

void timer_notify_cnt_l_write(uint32_t addr, uint16_t value) {
    int idx = find_channel(addr, 0);
    if (idx < 0) {
        return;
    }
    CH[idx].reload = value;
    if (!CH[idx].was_enabled) {
        CH[idx].counter = value;
        sync_visible(idx);
    }
}

void timer_notify_cnt_h_write(uint32_t addr) {
    int idx = find_channel(addr, 1);
    if (idx < 0) {
        return;
    }
    int enabled_now = channel_enabled(idx);
    if (enabled_now && !CH[idx].was_enabled) {
        /* Arranque real: el contador se recarga desde el valor
         * latcheado y el acumulador de prescaler se reinicia. */
        CH[idx].counter = CH[idx].reload;
        CH[idx].subticks = 0;
        sync_visible(idx);
    }
    CH[idx].was_enabled = enabled_now;
}

void timer_step(uint32_t cycles) {
    for (int i = 0; i < 4; i++) {
        uint16_t cnt_h = mem_read16(CH[i].cnt_h);
        if (!(cnt_h & TM_CNTH_ENABLE)) {
            continue;
        }
        if (i > 0 && (cnt_h & TM_CNTH_CASCADE)) {
            /* No consume ciclos propios: solo avanza via cascada desde
             * el desborde del canal anterior (tick_once lo maneja). */
            continue;
        }
        uint32_t shift = PRESCALER_SHIFT[cnt_h & TM_CNTH_PRESCALER_MASK];
        CH[i].subticks += cycles;
        uint32_t ticks = CH[i].subticks >> shift;
        CH[i].subticks &= (1u << shift) - 1u;
        for (uint32_t t = 0; t < ticks; t++) {
            tick_once(i);
        }
    }
}
