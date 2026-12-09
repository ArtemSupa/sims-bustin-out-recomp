#include "audio_ring.h"

#include <string.h>

#define RING_MASK (AUDIO_RING_FRAMES - 1u)

/* Una rafaga del productor es el trabajo de un frame del emulador:
 * 280896 ciclos / 1024 ciclos por muestra = ~274 cuadros, que entran
 * todos juntos. El colchon tiene que cubrir eso ademas del bloque. */
#define PRODUCER_BURST 274u

uint32_t audio_ring_level(const AudioRing *r) {
    return (r->write - r->read) & RING_MASK;
}

void audio_ring_init(AudioRing *r, uint32_t target_frames, uint32_t block_frames) {
    memset(r, 0, sizeof(*r));
    /* Piso del colchon: tiene que quedar comodamente POR ENCIMA del
     * margen bajo de audio_ring_pull (bloque + rafaga), o se estaria
     * duplicando cuadros todo el tiempo en regimen normal. */
    uint32_t minimum = block_frames + 2u * PRODUCER_BURST;
    if (target_frames < minimum) { target_frames = minimum; }
    if (target_frames > AUDIO_RING_FRAMES / 2u) { target_frames = AUDIO_RING_FRAMES / 2u; }
    r->target = target_frames;
    r->filling = 1;
}

void audio_ring_set_target(AudioRing *r, uint32_t target_frames, uint32_t block_frames) {
    uint32_t minimum = block_frames + 2u * PRODUCER_BURST;
    if (target_frames < minimum) { target_frames = minimum; }
    if (target_frames > AUDIO_RING_FRAMES / 2u) { target_frames = AUDIO_RING_FRAMES / 2u; }
    uint32_t antes = r->target;
    r->target = target_frames;
    if (target_frames > antes && audio_ring_level(r) < target_frames) {
        r->filling = 1;
    }
}

void audio_ring_request_resync(AudioRing *r) {
    r->resync = 1;
}

void audio_ring_push(AudioRing *r, int16_t left, int16_t right) {
    uint32_t w = r->write;
    uint32_t next = (w + 1u) & RING_MASK;
    /* Techo de latencia: por encima de esto el cuadro nuevo se tira. Lo que
     * se acumule de mas no es audio que alguien vaya a querer escuchar, es
     * retraso. Se deja el doble del objetivo para que la correccion suave
     * tenga lugar de actuar primero y esto no se dispare nunca en juego
     * normal (ahi el nivel oscila entre target-rafaga y target+rafaga). */
    if (next == r->read || audio_ring_level(r) >= r->target * 2u) {
        r->dropped++;
        return;
    }
    r->frames[w][0] = left;
    r->frames[w][1] = right;
    r->write = next;
    r->pushed++;

    if (r->filling && audio_ring_level(r) >= r->target) {
        r->filling = 0;
    }
}

void audio_ring_pull(AudioRing *r, int16_t *out, uint32_t frames) {
    if (frames == 0u) { return; }
    r->out += frames;

    /* Resincronizacion pedida: tirar el exceso de una. Se hace ANTES de
     * todo lo demas para que el bloque que sale ya tenga la latencia
     * correcta. */
    if (r->resync) {
        r->resync = 0;
        uint32_t level = audio_ring_level(r);
        if (level > r->target) {
            uint32_t exceso = level - r->target;
            r->read = (r->read + exceso) & RING_MASK;
            r->skip += exceso;
            r->resyncs++;
        }
    }

    /* Todavia juntando colchon: sostener sin consumir. */
    if (r->filling) {
        r->held += frames;
        for (uint32_t i = 0; i < frames; i++) {
            out[i * 2u + 0u] = r->last[0];
            out[i * 2u + 1u] = r->last[1];
        }
        return;
    }

    /* Correccion de deriva, PROPORCIONAL al error.
     *
     * Hay una banda muerta a proposito: el nivel oscila solo, en
     * +-PRODUCER_BURST, porque el productor entrega a rafagas; corregir
     * por ese ruido de fase seria peor que no corregir. Medido, con el
     * ritmo exacto la correccion queda en 0,00%.
     *
     * Pasada la banda, la correccion tiene que ser proporcional y no de
     * un cuadro fijo por bloque. Un cuadro por bloque son 0,2% de
     * autoridad sobre el ritmo, y alcanza para el 0,07% de desvio medido
     * del propio emulador -- pero NO para el reloj de la placa del
     * usuario, que puede estar bastante mas lejos. Con autoridad
     * insuficiente el nivel se escapa igual, nada mas que despacio: fue
     * exactamente lo que encontraron los tests de este archivo. El tope
     * de `frames/64` (1,5%) deja margen de sobra para cualquier desvio
     * realista y sigue siendo inaudible: son cuadros SUELTOS de 61 us,
     * repartidos a lo largo del bloque, no un salto junto. */
    uint32_t level = audio_ring_level(r);
    uint32_t max_corr = frames / 64u;
    if (max_corr == 0u) { max_corr = 1u; }

    /* Los dos lados NO son simetricos, y esto tambien lo encontraron los
     * tests. Quedarse con mas latencia de la deseada es solo una
     * molestia; quedarse corto es un hueco audible. Asi que:
     *
     *   - Lado BAJO: margen ABSOLUTO, atado al bloque y a la rafaga, no
     *     una fraccion del objetivo. Con un disparo proporcional
     *     (`target/2`) un colchon chico lo deja por DEBAJO del tamanio de
     *     un bloque: el nivel caia a 491 cuadros con bloques de 512 y el
     *     anillo se vaciaba a mitad de camino. Medido con objetivos de
     *     923 y 1100 cuadros: 10.000 cuadros sostenidos y 10-19
     *     re-cebados en 2 millones. Con el margen absoluto, cero.
     *   - Lado ALTO: proporcional, porque ahi lo unico que se corrige es
     *     latencia de mas. */
    uint32_t low_mark = frames + PRODUCER_BURST;
    int32_t high_mark = (int32_t)r->target + (int32_t)(r->target / 2u);

    uint32_t skip_n = 0, dup_n = 0;
    if ((int32_t)level > high_mark) {
        skip_n = (uint32_t)((int32_t)level - high_mark) / 16u + 1u;
        if (skip_n > max_corr) { skip_n = max_corr; }
    } else if (level < low_mark) {
        dup_n = (low_mark - level) / 16u + 1u;
        if (dup_n > max_corr) { dup_n = max_corr; }
    }
    /* Repartidas a lo largo del bloque, no todas juntas al principio. */
    uint32_t corr_total = skip_n + dup_n;
    uint32_t corr_every = corr_total ? (frames / corr_total) : 0u;

    for (uint32_t i = 0; i < frames; i++) {
        int correct_here = corr_every && (i % corr_every) == 0u;

        if (correct_here && skip_n > 0u) {
            /* Saltear un cuadro: baja la latencia un paso. */
            if (audio_ring_level(r) > 1u) {
                r->read = (r->read + 1u) & RING_MASK;
                r->skip++;
                skip_n--;
            } else {
                skip_n = 0;
            }
        }
        if (correct_here && dup_n > 0u) {
            /* Repetir un cuadro: no se avanza el indice de lectura. */
            dup_n--;
            r->dup++;
        } else if (audio_ring_level(r) != 0u) {
            uint32_t rd = r->read;
            r->last[0] = r->frames[rd][0];
            r->last[1] = r->frames[rd][1];
            r->read = (rd + 1u) & RING_MASK;
        } else {
            /* Se vacio del todo: sostener y volver a juntar colchon antes
             * de seguir, en vez de raspar el fondo bloque tras bloque. */
            r->held++;
            if (!r->filling) {
                r->filling = 1;
                r->refills++;
            }
        }
        out[i * 2u + 0u] = r->last[0];
        out[i * 2u + 1u] = r->last[1];
    }
}
