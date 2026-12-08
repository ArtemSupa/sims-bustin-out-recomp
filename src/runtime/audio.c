#include "audio.h"
#include "bus.h"
#include "dma.h"

typedef struct {
    uint8_t data[AUDIO_FIFO_CAPACITY];
    uint32_t head;  /* indice del byte mas viejo (el proximo en salir) */
    uint32_t count; /* cuantos bytes reales hay guardados */
    int8_t current_sample; /* la "muestra actual", fija entre un tick de timer y el siguiente */
} AudioFifo;

static AudioFifo g_fifo[2]; /* [0]=A, [1]=B */

static void fifo_clear(int channel) {
    g_fifo[channel].head = 0;
    g_fifo[channel].count = 0;
    g_fifo[channel].current_sample = 0;
}

void audio_notify_soundcnt_h_write(void) {
    uint16_t cnt = mem_read16(REG_SOUNDCNT_H);
    if (cnt & SOUNDCNT_H_RESET_A) {
        fifo_clear(0);
    }
    if (cnt & SOUNDCNT_H_RESET_B) {
        fifo_clear(1);
    }
}

void audio_fifo_dma_append(int channel, uint32_t src_addr, uint32_t word_count) {
    AudioFifo *fifo = &g_fifo[channel];
    for (uint32_t w = 0; w < word_count; w++) {
        uint32_t word = mem_read32(src_addr + w * 4u);
        for (uint32_t b = 0; b < 4u; b++) {
            if (fifo->count >= AUDIO_FIFO_CAPACITY) {
                return; /* FIFO lleno: se descarta el resto (ver audio.h) */
            }
            uint32_t write_pos = (fifo->head + fifo->count) % AUDIO_FIFO_CAPACITY;
            fifo->data[write_pos] = (uint8_t)((word >> (b * 8u)) & 0xFFu);
            fifo->count++;
        }
    }
}

static int8_t fifo_pop(AudioFifo *fifo) {
    if (fifo->count == 0u) {
        return fifo->current_sample; /* vacio: repite la ultima muestra real, evita un salto audible */
    }
    uint8_t v = fifo->data[fifo->head];
    fifo->head = (fifo->head + 1u) % AUDIO_FIFO_CAPACITY;
    fifo->count--;
    return (int8_t)v;
}

static AudioSampleHook g_sample_hook = NULL;

void audio_set_sample_hook(AudioSampleHook hook) {
    g_sample_hook = hook;
}

void audio_on_timer_overflow(int timer_index) {
    uint16_t cnt = mem_read16(REG_SOUNDCNT_H);
    int consumed = 0;

    int a_uses_this_timer = ((cnt & SOUNDCNT_H_TIMER_A) ? 1 : 0) == timer_index;
    if (a_uses_this_timer) {
        g_fifo[0].current_sample = fifo_pop(&g_fifo[0]);
        consumed = 1;
        if (g_fifo[0].count <= AUDIO_FIFO_REFILL_THRESHOLD) {
            dma_trigger_channel_if_matching(1, 3u); /* DMA1 -> canal A, timing "Especial" */
        }
    }

    int b_uses_this_timer = ((cnt & SOUNDCNT_H_TIMER_B) ? 1 : 0) == timer_index;
    if (b_uses_this_timer) {
        g_fifo[1].current_sample = fifo_pop(&g_fifo[1]);
        consumed = 1;
        if (g_fifo[1].count <= AUDIO_FIFO_REFILL_THRESHOLD) {
            dma_trigger_channel_if_matching(2, 3u); /* DMA2 -> canal B */
        }
    }

    /* Una muestra por tick REAL del reloj de muestreo: solo si este
     * desborde le correspondia a algun canal. Un timer que no alimenta
     * ningun FIFO no produce audio. */
    if (consumed && g_sample_hook) {
        uint16_t l, r;
        audio_mix_output_lr(&l, &r);
        g_sample_hook(l, r);
    }
}

static uint16_t clamp_dac(int32_t v) {
    if (v < 0) { return 0u; }
    if (v > 0x3FF) { return (uint16_t)0x3FF; }
    return (uint16_t)v;
}

void audio_mix_output_lr(uint16_t *left, uint16_t *right) {
    uint16_t soundcnt_x = mem_read16(REG_SOUNDCNT_X);
    if (!(soundcnt_x & SOUNDCNT_X_MASTER_ENABLE)) {
        *left = 0u;
        *right = 0u;
        return;
    }
    uint16_t cnt = mem_read16(REG_SOUNDCNT_H);

    int32_t sample_a = (int32_t)g_fifo[0].current_sample * ((cnt & SOUNDCNT_H_VOL_A) ? 2 : 1);
    int32_t sample_b = (int32_t)g_fifo[1].current_sample * ((cnt & SOUNDCNT_H_VOL_B) ? 2 : 1);

    int32_t bias = (int32_t)(mem_read16(REG_SOUNDBIAS) & 0x3FFu);

    /* Cada lado suma SOLO los canales ruteados hacia ese lado. */
    int32_t l = bias;
    if (cnt & SOUNDCNT_H_A_LEFT)  { l += sample_a; }
    if (cnt & SOUNDCNT_H_B_LEFT)  { l += sample_b; }

    int32_t r = bias;
    if (cnt & SOUNDCNT_H_A_RIGHT) { r += sample_a; }
    if (cnt & SOUNDCNT_H_B_RIGHT) { r += sample_b; }

    *left = clamp_dac(l);
    *right = clamp_dac(r);
}

uint16_t audio_mix_output(void) {
    uint16_t l, r;
    audio_mix_output_lr(&l, &r);
    return (uint16_t)(((uint32_t)l + (uint32_t)r) / 2u);
}
