#ifndef RECOMP_AUDIO_RING_H
#define RECOMP_AUDIO_RING_H

#include <stdint.h>

/* Buffer circular + control de RITMO entre el emulador y la placa de
 * sonido. Vive aparte de sdl_platform.c a proposito: no depende de SDL,
 * asi que se puede probar de verdad (tests/platform/test_audio_ring.c).
 * La logica es chica pero sutil, y equivocarla se OYE -- es exactamente
 * lo que paso el 2026-12-08.
 *
 * EL PROBLEMA. Las dos puntas son a rafagas y con granos distintos:
 *
 *   - El productor es el hilo del emulador. Corre el trabajo de un frame
 *     lo mas rapido que puede y despues duerme hasta el proximo: entrega
 *     ~274 cuadros DE GOLPE cada 16,7 ms.
 *   - El consumidor es el callback de la placa, que pide un bloque
 *     entero de una sola vez cada vez que le toca.
 *
 * La primera version arrancaba con el anillo VACIO y el dispositivo ya
 * andando. Con eso el nivel se queda pegado a cero: cada llamada lo
 * vacia y sostiene la ultima muestra el resto del bloque. El usuario lo
 * escucho y lo describio exacto: "la musica a veces tiene retrasos o
 * saltos, como artefactos, como si tuviera un poco de delay pero despues
 * se ajusta, como que no suena limpio".
 *
 * Importante para no buscar donde no esta: NO era un problema de
 * frecuencia. Medido, el productor entrega 16396 Hz contra los 16384 Hz
 * nominales del juego -- 0,07% de desvio.
 *
 * LA SOLUCION, tres piezas:
 *
 *   1. COLCHON Y CEBADO. No se consume nada hasta que el anillo junta
 *      `target_frames`. El colchon tiene que cubrir un bloque entero MAS
 *      una rafaga del productor, o se vacia igual.
 *   2. CORRECCION DE DERIVA SUAVE. Si el nivel se va del objetivo se
 *      corrige UN cuadro por bloque (saltear uno o repetir uno). Un
 *      cuadro suelto de 61 us es inaudible; tirar o sostener cientos de
 *      golpe es lo que se oia.
 *   3. RE-CEBADO SI SE VACIA DEL TODO. Si llega a cero (el sistema del
 *      usuario hizo un hipo) se vuelve a juntar el colchon antes de
 *      seguir. Cuesta UN hueco -- el que ya paso -- en vez de una
 *      seguidilla mientras el nivel raspa el fondo.
 *
 * Disciplina de hilos: `push` lo llama SOLO el hilo del emulador y
 * `pull` SOLO el de la placa. Cada indice lo escribe un unico hilo.
 */

#define AUDIO_RING_FRAMES 32768u /* potencia de 2: el modulo es un AND */

typedef struct {
    int16_t frames[AUDIO_RING_FRAMES][2];
    volatile uint32_t write;   /* lo mueve SOLO el productor */
    volatile uint32_t read;    /* lo mueve SOLO el consumidor */
    volatile int filling;      /* 1 = juntando colchon, no consumir */
    int16_t last[2];           /* ultimo cuadro servido, para sostener */
    uint32_t target;           /* nivel objetivo, en cuadros */

    /* Diagnostico: que "no suena limpio" sea medible y no impresionista. */
    uint64_t pushed;
    uint64_t out;              /* cuadros entregados a la placa */
    uint64_t dup;              /* repetidos por correccion de deriva */
    uint64_t skip;             /* salteados por correccion de deriva */
    uint64_t held;             /* sostenidos por falta de datos */
    uint64_t refills;          /* veces que hubo que re-cebar */
    uint64_t dropped;          /* descartados por techo de latencia */
    uint64_t resyncs;          /* veces que se tiro el exceso de una */
    volatile int resync;       /* 1 = tirar el exceso en el proximo pull */
} AudioRing;

/* `target_frames` se acota a algo util: nunca menos de un bloque mas una
 * rafaga del productor, nunca mas de la mitad del anillo. */
void audio_ring_init(AudioRing *r, uint32_t target_frames, uint32_t block_frames);

/* Productor. Si el nivel ya paso el TECHO de latencia descarta el cuadro
 * NUEVO (no el viejo: tocar el indice de lectura desde aca seria una
 * carrera) y nunca bloquea al emulador.
 *
 * El techo importa y no estaba: antes solo se descartaba con el anillo
 * LITERALMENTE lleno, o sea con 2 segundos de audio acumulado. Cuando el
 * emulador produce mas rapido que la placa -- con el turbo, por ejemplo --
 * el anillo se llenaba hasta ahi y al volver a velocidad normal esos 2
 * segundos se seguian reproduciendo mientras el juego ya habia avanzado.
 * El usuario lo reporto exacto (2026-12-08): "cuando dejo de apretar turbo,
 * el audio se desfasa de lo que va pasando". */
void audio_ring_push(AudioRing *r, int16_t left, int16_t right);

/* Pide tirar el exceso de una, dejando el nivel en el objetivo. Para
 * cambios de MODO (salir del turbo, volver de una pausa): ahi la latencia
 * acumulada es un hecho consumado y corregirla de a un cuadro por bloque
 * tardaria segundos. Cuesta un salto audible -- una vez -- en vez de
 * segundos de desfase.
 *
 * La llama el productor, pero el trabajo lo hace el consumidor en el
 * proximo `pull`: el indice de lectura tiene un solo duenio. */
void audio_ring_request_resync(AudioRing *r);

/* Consumidor. Escribe `frames` cuadros intercalados (L,R,L,R...) en
 * `out`. Nunca deja el buffer sin escribir: si no hay datos sostiene el
 * ultimo cuadro, que suena mucho mejor que un cero de golpe. */
void audio_ring_pull(AudioRing *r, int16_t *out, uint32_t frames);

/* Nivel actual, en cuadros. */
uint32_t audio_ring_level(const AudioRing *r);

/* Cambia el colchon objetivo EN VIVO, con el mismo acotado que
 * audio_ring_init. No hace falta reiniciar nada: la correccion de deriva
 * converge sola al objetivo nuevo, un cuadro por bloque. Si el nuevo es
 * mas alto, se vuelve a cebar para juntar el colchon de una en vez de
 * raspar el fondo mientras converge. */
void audio_ring_set_target(AudioRing *r, uint32_t target_frames, uint32_t block_frames);

#endif /* RECOMP_AUDIO_RING_H */
