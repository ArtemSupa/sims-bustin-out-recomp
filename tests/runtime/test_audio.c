/* Test funcional del motor de audio real (src/runtime/audio.c, noveno y
 * ultimo subsistema de la Fase 4). Acotado a proposito a DMA Sound
 * (canales A y B) -- ver audio.h para la justificacion completa de por
 * que los 4 canales PSG clasicos quedan deferidos.
 *
 * Ejercita el camino REAL de punta a punta igual que test_save.c: arma
 * los datos en RAM y los manda por un canal de DMA real (DMA1 para A,
 * DMA2 para B) apuntando al puerto fijo FIFO_A/FIFO_B, dejando que
 * dma.c lo detecte e intercepte -- nunca llama a audio_fifo_dma_append
 * directo. El consumo (audio_on_timer_overflow) y la mezcla final
 * (audio_mix_output) si se llaman directo, porque son las primitivas
 * reales que timer.c y el futuro mixer de audio de Fase 5/platform van
 * a llamar.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "bus.h"
#include "dma.h"
#include "timer.h"
#include "audio.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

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

/* Escribe `n` bytes `data[]` en RAM a partir de `addr`, de a 4 (para que
 * los words de 32 bits que lee audio_fifo_dma_append calcen byte a byte
 * con el orden real little-endian del GBA). */
static void write_bytes(uint32_t addr, const uint8_t *data, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        mem_write8(addr + i, data[i]);
    }
}

/* Dispara una transferencia INMEDIATA (timing=0) de DMA1 o DMA2 hacia el
 * puerto FIFO correspondiente -- usada para probar la intercepcion de
 * dma.c en dst==FIFO_A/B sin depender todavia del disparador real por
 * Timer (ese se prueba aparte, con DMA armado en timing "Especial"). */
static void fifo_fill_immediate(int channel_is_b, uint32_t src_addr, uint32_t word_count) {
    uint32_t sad = channel_is_b ? REG_DMA2SAD : REG_DMA1SAD;
    uint32_t dad = channel_is_b ? REG_DMA2DAD : REG_DMA1DAD;
    uint32_t cnt_l = channel_is_b ? REG_DMA2CNT_L : REG_DMA1CNT_L;
    uint32_t cnt_h = channel_is_b ? REG_DMA2CNT_H : REG_DMA1CNT_H;
    mem_write32(sad, src_addr);
    mem_write32(dad, channel_is_b ? REG_FIFO_B : REG_FIFO_A);
    mem_write32(cnt_l, word_count); /* timing inmediato: SI se respeta (solo el disparo real "Especial" lo ignora, ver audio.h) */
    mem_write16(cnt_h, (uint16_t)(DMA_CNTH_ENABLE | DMA_CNTH_32BIT |
                                   (2u << DMA_CNTH_DST_CTRL_SHIFT))); /* dest fijo */
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);

    const uint32_t buf_a = 0x02000000u;
    const uint32_t buf_b = 0x02001000u;
    const uint32_t refill_buf = 0x02002000u;

    mem_write16(REG_SOUNDBIAS, 0x200u); /* valor real de reset, GBATEK */
    mem_write16(REG_SOUNDCNT_X, SOUNDCNT_X_MASTER_ENABLE);

    /* Config real: volumen 100% en A y B, A usa Timer0 (bit10=0), B usa
     * Timer1 (bit14=1) -- y de paso vacia los dos FIFOs (bits de reset),
     * como haria un driver real al inicializar.
     *
     * Los dos canales van a los DOS lados a proposito: asi los dos lados
     * reales del DAC valen lo mismo y la mezcla mono (su promedio) da
     * exactamente bias + A*volA + B*volB, que es lo que verifican los
     * escenarios de abajo. El ruteo por lado se prueba aparte, al final,
     * con la config estereo de verdad que usa este juego. */
    const uint16_t base_cnt_h = (uint16_t)(SOUNDCNT_H_VOL_A | SOUNDCNT_H_VOL_B |
                                           SOUNDCNT_H_A_LEFT | SOUNDCNT_H_A_RIGHT |
                                           SOUNDCNT_H_B_LEFT | SOUNDCNT_H_B_RIGHT |
                                           SOUNDCNT_H_TIMER_B);
    mem_write16(REG_SOUNDCNT_H, (uint16_t)(base_cnt_h | SOUNDCNT_H_RESET_A | SOUNDCNT_H_RESET_B));

    /* --- Con el maestro apagado, la mezcla es siempre 0. --- */
    mem_write16(REG_SOUNDCNT_X, 0u);
    CHECK("maestro apagado: mezcla = 0", audio_mix_output(), 0u);
    mem_write16(REG_SOUNDCNT_X, SOUNDCNT_X_MASTER_ENABLE);
    CHECK("FIFOs recien vaciados, maestro prendido: mezcla = solo el bias",
          audio_mix_output(), 0x200u);

    /* --- Escenario 1: llenar el FIFO A por DMA real (DMA1, puerto fijo)
     * y consumirlo de a un byte por desborde de Timer0, verificando la
     * mezcla final en cada paso (bias + muestra*volumen). --- */
    {
        uint8_t data[8] = {1, 2, 3, 4, 5, 6, 7, 8};
        write_bytes(buf_a, data, 8);
        fifo_fill_immediate(0, buf_a, 2u); /* 2 words = 8 bytes */

        for (int i = 0; i < 8; i++) {
            audio_on_timer_overflow(0); /* A usa Timer0 */
            uint32_t expected = 0x200u + (uint32_t)((i + 1) * 2); /* vol 100% = x2 */
            CHECK("A: mezcla refleja la muestra consumida en orden", audio_mix_output(), expected);
        }

        /* FIFO A vacio: repite la ultima muestra real (no salta a 0). */
        audio_on_timer_overflow(0);
        CHECK("A: FIFO vacio repite la ultima muestra real", audio_mix_output(), 0x200u + 16u);
    }

    /* --- Escenario 2: canal B, independiente de A, con su propio Timer
     * (Timer1). --- */
    {
        uint8_t data[4] = {10, 20, 30, 40};
        write_bytes(buf_b, data, 4);
        fifo_fill_immediate(1, buf_b, 1u); /* 1 word = 4 bytes */

        audio_on_timer_overflow(1); /* B usa Timer1 */
        CHECK("B: primera muestra consumida, A no se mueve (sigue en 8)",
              audio_mix_output(), 0x200u + 16u /* A x2 */ + 20u /* B x2 */);

        /* Un desborde de Timer0 (el de A) no debe mover el FIFO de B. */
        audio_on_timer_overflow(0);
        CHECK("B: desborde de Timer0 no afecta la muestra de B",
              audio_mix_output(), 0x200u + 16u + 20u);
    }

    /* --- Escenario 3: el bit de reset de SOUNDCNT_H vacia el FIFO (y la
     * muestra actual) de un solo canal, sin tocar el otro. --- */
    {
        mem_write16(REG_SOUNDCNT_H, (uint16_t)(base_cnt_h | SOUNDCNT_H_RESET_A));
        CHECK("reset de A: su muestra actual vuelve a 0, B sigue intacta",
              audio_mix_output(), 0x200u + 20u);
    }

    /* --- Escenario 4: disparo REAL de recarga por Timer/FIFO. DMA1
     * queda armado en timing "Especial" (no se dispara al escribir el
     * registro); cuando el FIFO de A cae a <=16 bytes tras consumir,
     * audio_on_timer_overflow debe disparar ese canal solo, agregando
     * SIEMPRE 4 words (16 bytes) sin importar CNT_L -- y la proxima
     * recarga debe seguir leyendo desde donde quedo (SAD avanzado), no
     * desde el principio del buffer. --- */
    {
        /* Vacia A de nuevo para arrancar este escenario desde cero. */
        mem_write16(REG_SOUNDCNT_H, (uint16_t)(base_cnt_h | SOUNDCNT_H_RESET_A));

        uint8_t initial[4] = {100, 101, 102, 103};
        write_bytes(buf_a, initial, 4);
        fifo_fill_immediate(0, buf_a, 1u); /* 1 word = 4 bytes, llenado inicial comun (timing inmediato: SI se respeta CNT_L) */

        /* Dos bloques de 16 bytes distintos en el buffer de recarga,
         * para confirmar que la segunda recarga no relee el primero. */
        uint8_t refill1[16], refill2[16];
        for (int i = 0; i < 16; i++) { refill1[i] = (uint8_t)(50 + i); }
        for (int i = 0; i < 16; i++) { refill2[i] = (uint8_t)(150 + i); }
        write_bytes(refill_buf, refill1, 16);
        write_bytes(refill_buf + 16u, refill2, 16);

        mem_write32(REG_DMA1SAD, refill_buf);
        mem_write32(REG_DMA1DAD, REG_FIFO_A);
        mem_write32(REG_DMA1CNT_L, 999u); /* se ignora para este puerto */
        mem_write16(REG_DMA1CNT_H,
                    (uint16_t)(DMA_CNTH_ENABLE | DMA_CNTH_REPEAT | DMA_CNTH_32BIT |
                               (2u << DMA_CNTH_DST_CTRL_SHIFT) |
                               (3u << DMA_CNTH_TIMING_SHIFT))); /* "Especial" */
        check_true("DMA1 timing Especial: queda armado, no se dispara al escribir",
                   mem_read16(REG_DMA1CNT_H) & DMA_CNTH_ENABLE);

        /* El FIFO solo tiene 4 bytes (muy por debajo del umbral real de
         * 16): ya en el PRIMER consumo cae a count=3, que es <=16, asi
         * que deberia disparar la primera recarga real (16 bytes de
         * refill1) antes de que el bucle termine de sacar estos 4. */
        /* Despeja la muestra real de A a partir de la mezcla final:
         * mix = bias + sampleA*2 + sampleB*2, y sampleA es SIGNED de 8
         * bits (algunos valores reales de este escenario, ej. 150-165,
         * se interpretan como negativos una vez en el FIFO) -- hay que
         * restar con aritmetica con signo o el underflow de un uint32_t
         * daria un resultado completamente distinto. */
        uint8_t consumed[4];
        for (int i = 0; i < 4; i++) {
            audio_on_timer_overflow(0);
            int32_t mix = (int32_t)audio_mix_output();
            int32_t sample_a = (mix - 0x200 - 20) / 2;
            consumed[i] = (uint8_t)(int8_t)sample_a;
        }
        CHECK("recarga real: los primeros 4 bytes siguen siendo los originales",
              consumed[0], 100u);
        CHECK("recarga real: 4to byte original", consumed[3], 103u);

        /* A esta altura ya se debe haber agregado refill1 (16 bytes) al
         * FIFO -- consumirlo entero y verificar que sale en orden. */
        int refill1_ok = 1;
        for (int i = 0; i < 16; i++) {
            audio_on_timer_overflow(0);
            int32_t mix = (int32_t)audio_mix_output();
            int8_t sample = (int8_t)((mix - 0x200 - 20) / 2);
            if ((uint8_t)sample != refill1[i]) { refill1_ok = 0; }
        }
        check_true("recarga real: refill1 completo sale en el orden correcto", refill1_ok);

        /* El FIFO volvio a caer <=16 al consumir refill1 entero -> debe
         * haber disparado la SEGUNDA recarga, leyendo refill2 (NO
         * releyendo refill1, que probaria que el SAD no avanzo). */
        int refill2_ok = 1;
        for (int i = 0; i < 16; i++) {
            audio_on_timer_overflow(0);
            int32_t mix = (int32_t)audio_mix_output();
            int8_t sample = (int8_t)((mix - 0x200 - 20) / 2);
            if ((uint8_t)sample != refill2[i]) { refill2_ok = 0; }
        }
        check_true("recarga real: refill2 (SAD avanzado, no repite refill1)", refill2_ok);

    /* --- Escenario 5: el SAD que avanza es una copia INTERNA, y el
     * re-encendido del canal REBOBINA al principio del buffer.
     *
     * GBATEK ("DMA Transfers"): "the internal source/destination
     * registers are loaded when the DMA is enabled". O sea que el
     * controlador real avanza una copia interna y NO toca el registro
     * SAD en memoria; el valor que escribio el juego sigue ahi, y vuelve
     * a cargarse en cada habilitacion.
     *
     * Esto no es un detalle teorico: es el UNICO mecanismo que tiene el
     * motor de sonido de este juego (Krawall) para rebobinar. Su rutina
     * de IWRAM 0x03000004 apaga y vuelve a prender DMA1/DMA2 cada vez
     * que se agota el buffer de mezcla, justo para eso. Antes
     * (2026-12-08) dma.c escribia la direccion avanzada DE VUELTA en
     * SAD, con lo cual el valor del juego se perdia y el origen trepaba
     * por la EWRAM para siempre leyendo lo que hubiera despues del
     * buffer: 94% de las muestras en silencio y el resto basura. Ningun
     * test lo atrapaba porque el escenario 4 solo mira que el SAD
     * AVANCE, que es verdad en los dos casos. --- */
        /* El registro SAD tiene que seguir valiendo lo que se le
         * escribio, despues de las dos recargas del escenario 4. */
        CHECK("SAD en memoria intacto tras avanzar (la copia es interna)",
              mem_read32(REG_DMA1SAD), refill_buf);

        /* Apagar y volver a prender: el proximo pedido de recarga tiene
         * que releer desde el PRINCIPIO del buffer (refill1), no desde
         * donde habia quedado. */
        mem_write16(REG_SOUNDCNT_H, (uint16_t)(base_cnt_h | SOUNDCNT_H_RESET_A));
        mem_write16(REG_DMA1CNT_H,
                    (uint16_t)(DMA_CNTH_REPEAT | DMA_CNTH_32BIT |
                               (2u << DMA_CNTH_DST_CTRL_SHIFT) |
                               (3u << DMA_CNTH_TIMING_SHIFT))); /* enable en 0 */
        mem_write16(REG_DMA1CNT_H,
                    (uint16_t)(DMA_CNTH_ENABLE | DMA_CNTH_REPEAT | DMA_CNTH_32BIT |
                               (2u << DMA_CNTH_DST_CTRL_SHIFT) |
                               (3u << DMA_CNTH_TIMING_SHIFT)));

        /* El FIFO quedo vacio: el primer desborde consume ANTES de
         * recargar (igual que en hardware real -- se saca la muestra y
         * recien entonces se mira si hay que pedir mas), asi que ese
         * primer tick devuelve la muestra vieja y es el que dispara la
         * recarga. Se descarta y se comparan los 16 siguientes. */
        audio_on_timer_overflow(0);
        int rewind_ok = 1;
        for (int i = 0; i < 16; i++) {
            audio_on_timer_overflow(0);
            int32_t mix = (int32_t)audio_mix_output();
            int8_t sample = (int8_t)((mix - 0x200 - 20) / 2);
            if ((uint8_t)sample != refill1[i]) { rewind_ok = 0; }
        }
        check_true("re-encender el canal rebobina el origen al principio del buffer",
                   rewind_ok);
    }

    /* --- Escenario 6: ruteo ESTEREO real. El GBA habilita cada canal
     * hacia izquierda y derecha por separado, y saca dos valores de 10
     * bits independientes (GBATEK). Este juego manda A solo a la
     * izquierda y B solo a la derecha: medido en hardware real,
     * SOUNDCNT_H = 0x9a0c. Sumar los dos en un solo valor mono, como se
     * hacia hasta 2026-12-08, da el doble de amplitud que cualquiera de
     * los lados reales. --- */
    {
        /* Deja una muestra conocida y distinta en cada canal. */
        mem_write16(REG_SOUNDCNT_H, (uint16_t)(base_cnt_h | SOUNDCNT_H_RESET_A | SOUNDCNT_H_RESET_B));
        uint8_t only_a[4] = {40, 40, 40, 40};
        uint8_t only_b[4] = {10, 10, 10, 10};
        write_bytes(buf_a, only_a, 4);
        write_bytes(buf_b, only_b, 4);
        fifo_fill_immediate(0, buf_a, 1u);
        fifo_fill_immediate(1, buf_b, 1u);

        /* Config real de ESTE juego: A solo izquierda, B solo derecha. */
        const uint16_t stereo_cnt_h = (uint16_t)(SOUNDCNT_H_VOL_A | SOUNDCNT_H_VOL_B |
                                                 SOUNDCNT_H_A_LEFT | SOUNDCNT_H_B_RIGHT |
                                                 SOUNDCNT_H_TIMER_B);
        mem_write16(REG_SOUNDCNT_H, stereo_cnt_h);
        audio_on_timer_overflow(0); /* consume A */
        audio_on_timer_overflow(1); /* consume B */

        uint16_t l = 0, r = 0;
        audio_mix_output_lr(&l, &r);
        CHECK("estereo: la izquierda lleva SOLO el canal A", l, 0x200u + 40u * 2u);
        CHECK("estereo: la derecha lleva SOLO el canal B", r, 0x200u + 10u * 2u);
        CHECK("mono = promedio de los dos lados reales",
              audio_mix_output(), (0x200u + 80u + 0x200u + 20u) / 2u);

        /* Un canal sin rutear a ningun lado no se oye por ninguno. */
        mem_write16(REG_SOUNDCNT_H,
                    (uint16_t)(SOUNDCNT_H_VOL_A | SOUNDCNT_H_VOL_B | SOUNDCNT_H_TIMER_B));
        audio_mix_output_lr(&l, &r);
        CHECK("sin bits de lado: la izquierda es solo el bias", l, 0x200u);
        CHECK("sin bits de lado: la derecha es solo el bias", r, 0x200u);
    }

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: motor de audio real (DMA Sound) -- llenado por DMA real "
               "hacia el puerto fijo FIFO_A/FIFO_B, consumo por desborde de "
               "Timer0/Timer1 independiente por canal, reset de FIFO via "
               "SOUNDCNT_H, mezcla final con volumen/bias/maestro, y el "
               "disparo real de recarga por Timer/FIFO (siempre 4 words, "
               "SAD persistente entre recargas sucesivas), copia INTERNA "
               "del origen que rebobina al re-habilitar el canal, y ruteo "
               "estereo real por lado\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
