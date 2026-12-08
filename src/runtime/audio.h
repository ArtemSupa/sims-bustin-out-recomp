#ifndef RECOMP_AUDIO_H
#define RECOMP_AUDIO_H

#include <stdint.h>

/* Audio real del GBA (noveno y último subsistema de la Fase 4).
 * Acotado a proposito a DMA Sound / Direct Sound (canales A y B) --
 * es el ÚNICO mecanismo de audio que este juego usa de verdad,
 * confirmado desde Fase 1 ("el juego reproduce audio digital vía
 * Timer1+DMA1/DMA2", pipeline VBlank->secuenciador->mixer->DMA-Timer1
 * ya documentado en docs/HARDWARE.md). Los 4 canales PSG clásicos
 * (cuadrada x2, onda programable, ruido) NO tienen evidencia de uso en
 * este juego -- quedan deferidos, ver docs/DECISIONS.md (2026-10-19).
 *
 * Direcciones y bits reales (GBATEK "GBA Sound Channel A and B - DMA
 * Sound"), verificados contra documentación real antes de implementar:
 */
#define REG_SOUNDCNT_L UINT32_C(0x04000080) /* mezcla PSG clasica -- no usada por este juego, almacenamiento plano */
#define REG_SOUNDCNT_H UINT32_C(0x04000082)
#define REG_SOUNDCNT_X UINT32_C(0x04000084)
#define REG_SOUNDBIAS  UINT32_C(0x04000088)
#define REG_FIFO_A     UINT32_C(0x040000A0)
#define REG_FIFO_B     UINT32_C(0x040000A4)

#define SOUNDCNT_H_VOL_A      UINT16_C(0x0004) /* bit2: 0=50%, 1=100% */
#define SOUNDCNT_H_VOL_B      UINT16_C(0x0008) /* bit3 */
/* Ruteo a cada lado de la salida. El GBA es ESTEREO de verdad: cada
 * canal se habilita por separado hacia izquierda y derecha, y el DAC
 * saca dos valores de 10 bits independientes (GBATEK, SOUNDCNT_H).
 * Medido en este juego (2026-12-08): SOUNDCNT_H = 0x9a0c, o sea canal A
 * SOLO a la izquierda (bit9) y canal B SOLO a la derecha (bit12) -- el
 * motor de sonido usa A y B como los dos lados de una mezcla estereo,
 * NO como dos voces que se suman. */
#define SOUNDCNT_H_A_RIGHT    UINT16_C(0x0100) /* bit8 */
#define SOUNDCNT_H_A_LEFT     UINT16_C(0x0200) /* bit9 */
#define SOUNDCNT_H_B_RIGHT    UINT16_C(0x1000) /* bit12 */
#define SOUNDCNT_H_B_LEFT     UINT16_C(0x2000) /* bit13 */
#define SOUNDCNT_H_TIMER_A    UINT16_C(0x0400) /* bit10: 0=Timer0, 1=Timer1 */
#define SOUNDCNT_H_RESET_A    UINT16_C(0x0800) /* bit11: 1=vaciar el FIFO de A */
#define SOUNDCNT_H_TIMER_B    UINT16_C(0x4000) /* bit14 */
#define SOUNDCNT_H_RESET_B    UINT16_C(0x8000) /* bit15 */

#define SOUNDCNT_X_MASTER_ENABLE UINT16_C(0x0080) /* bit7 */

#define AUDIO_FIFO_CAPACITY UINT32_C(32) /* 8 words de 32 bits, GBATEK */
#define AUDIO_FIFO_REFILL_THRESHOLD UINT32_C(16) /* "medio lleno" real */

/* GBATEK ("Sound DMA Transfers using Timer/FIFO"): el pedido real de
 * recarga SIEMPRE mueve exactamente 4 words (16 bytes) -- el campo de
 * cantidad del canal (CNT_L) se IGNORA por completo para este puerto en
 * particular, a diferencia de cualquier otra transferencia de DMA. Por
 * eso dma.c usa esta constante en vez del `count` real del canal al
 * interceptar FIFO_A/FIFO_B (ver docs/DECISIONS.md 2026-10-19). */
#define AUDIO_FIFO_REFILL_WORDS UINT32_C(4)

/* Canal 0 = A, canal 1 = B (mismo índice que el array interno de
 * dma.c para DMA1/DMA2 -- A siempre va por DMA1, B por DMA2, la
 * convención universal real de todo juego/SDK de GBA). */

/* Llamada por bus.c DESPUÉS de una escritura plana a SOUNDCNT_H: si el
 * bit de "Reset FIFO" de un canal viene prendido en el valor recién
 * escrito, vacía ese FIFO (GBATEK). */
void audio_notify_soundcnt_h_write(void);

/* Llamada por dma.c en vez del bucle genérico cuando el destino de una
 * transferencia es el puerto FIFO_A o FIFO_B: agrega hasta
 * `word_count` words de 32 bits (4 bytes cada uno, leídos de
 * `src_addr`) al FIFO circular real de ese canal, hasta su capacidad
 * real de 32 bytes (el exceso se descarta -- no hay evidencia de qué
 * hace hardware real si se le escribe un FIFO ya lleno, GBATEK no lo
 * documenta, ver docs/DECISIONS.md). En el pedido real de recarga por
 * Timer/FIFO, dma.c siempre pasa `AUDIO_FIFO_REFILL_WORDS` (4) sin
 * importar lo que diga CNT_L del canal (ver esa constante). */
void audio_fifo_dma_append(int channel, uint32_t src_addr, uint32_t word_count);

/* Llamada por timer.c cuando TM0 o TM1 desborda (`timer_index` 0 o 1).
 * Si SOUNDCNT_H tiene ese canal configurado para usar justo este
 * timer, consume un byte real del FIFO (la "muestra actual" de ese
 * canal hasta el próximo tick) y, si el FIFO quedó en la mitad o
 * menos, dispara el pedido real de recarga por DMA (DMA1 para A, DMA2
 * para B, GBATEK). */
void audio_on_timer_overflow(int timer_index);

/* Salida ESTEREO real del DAC: dos valores de 10 bits sin signo
 * (0-0x3FF) -- uno por lado. Cada lado suma solo los canales que
 * SOUNDCNT_H tiene habilitados HACIA ESE LADO, con el volumen real del
 * canal, mas `SOUNDBIAS`, y se recorta a 10 bits igual que el DAC
 * (GBATEK). Los dos quedan en 0 si el sonido maestro esta apagado
 * (`SOUNDCNT_X` bit7).
 *
 * POR QUE IMPORTA QUE SEA ESTEREO. Este juego manda el canal A solo a
 * la izquierda y el B solo a la derecha (medido: SOUNDCNT_H=0x9a0c).
 * Sumarlos en un unico valor mono, como se hacia hasta 2026-12-08, da
 * el DOBLE de amplitud que cualquiera de los dos lados reales y recorta
 * contra los dos extremos del DAC: medido, el rango de salida se iba a
 * 0x018..0x3FC (los topes son 0x000 y 0x3FF) en cuanto los dos canales
 * tuvieron audio de verdad. Con los lados separados, cada uno se queda
 * holgadamente dentro de rango.
 *
 * El volumen por canal (bit2/bit3: 0=50%, 1=100%) se aplica con la
 * relacion documentada de 2:1 entre 100% y 50%. La ESCALA ABSOLUTA de
 * esos dos valores no esta verificada contra audio real capturado --
 * afecta cuan fuerte suena, no la forma de onda (ver docs/DECISIONS.md).
 */
void audio_mix_output_lr(uint16_t *left, uint16_t *right);

/* Mezcla MONO: el promedio de los dos lados reales. No es algo que el
 * hardware produzca -- es la bajada a un canal, para quien no pueda o no
 * quiera manejar dos (y para los tests que ya existian). */
uint16_t audio_mix_output(void);

/* Hook de MUESTRA: se llama una vez por tick real del reloj de muestreo
 * (o sea, cada vez que un desborde de timer hace consumir un byte del
 * FIFO), con los dos lados ya mezclados de `audio_mix_output_lr()`.
 *
 * Es el punto donde una capa de plataforma puede sacar el audio por un
 * parlante. Va como hook registrable, igual que bios_set_vblank_wait_hook
 * y cycle_set_tick_hook, por la misma razon de siempre: `audio.c` no
 * tiene que saber que existe SDL, y los tests que no quieren sonido no
 * pagan nada (por defecto es NULL y no se llama a nadie).
 *
 * El ritmo lo marca el juego, no nosotros: el timer que alimenta el FIFO
 * es el que define la frecuencia de muestreo real, y cambia segun lo que
 * el juego configure. Quien reciba las muestras tiene que tolerar eso.
 */
typedef void (*AudioSampleHook)(uint16_t left, uint16_t right);
void audio_set_sample_hook(AudioSampleHook hook);

#endif /* RECOMP_AUDIO_H */
