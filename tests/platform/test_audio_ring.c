/* Test del control de RITMO del audio (src/platform/audio_ring.c).
 *
 * Por que existe. El 2026-12-08, con el audio recien arreglado, el
 * usuario reporto: "la musica a veces tiene retrasos o saltos, como
 * artefactos, como si tuviera un poco de delay pero despues se ajusta,
 * como que no suena limpio". No era el contenido ni la frecuencia (el
 * productor entrega 16396 Hz contra 16384 nominales, 0,07% de desvio):
 * era que el anillo arrancaba VACIO, con lo cual su nivel quedaba pegado
 * a cero y cada bloque que pedia la placa se vaciaba a mitad de camino y
 * sostenia la ultima muestra el resto.
 *
 * El arreglo (colchon + cebado + correccion de deriva de un cuadro por
 * bloque + re-cebado si se vacia) es logica chica pero facil de
 * equivocar, y equivocarla se OYE y no se ve. Asi que se saco de
 * sdl_platform.c, donde no se podia probar, a un archivo sin dependencia
 * de SDL -- y esto la ejercita con el MISMO patron de rafagas que tiene
 * el juego de verdad, no con un flujo parejo que no existe en la
 * practica.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "audio_ring.h"

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        long long a_ = (long long)(actual);                                  \
        long long e_ = (long long)(expected);                                \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=%lld, esperado=%lld)\n", desc, a_, e_); \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

/* Patron real del juego: el emulador entrega el trabajo de un frame de
 * golpe (~274 cuadros cada 16,7 ms) y la placa pide bloques de 512. A
 * 16384 Hz, un bloque de 512 cuadros dura lo que 1,87 frames del
 * emulador. Se simula con un acumulador en punto fijo para no asumir una
 * relacion entera, que es justamente lo que no se da. */
#define BLOCK 512u
#define BURST 274u

static int16_t g_out[BLOCK * 2u];

/* Corre `blocks` bloques de la placa, alimentando el anillo con rafagas
 * de `burst` cuadros al ritmo real. `rate_num/rate_den` permite simular
 * un productor levemente rapido o lento. */
static void run(AudioRing *r, uint32_t blocks, uint32_t burst,
                uint32_t rate_num, uint32_t rate_den) {
    /* Cuadros producidos por cuadro consumido, en punto fijo. */
    uint64_t credit = 0;
    for (uint32_t b = 0; b < blocks; b++) {
        /* Cuantos cuadros tendria que haber producido el emulador durante
         * este bloque, en rafagas de `burst`. */
        credit += (uint64_t)BLOCK * rate_num;
        while (credit >= (uint64_t)burst * rate_den) {
            credit -= (uint64_t)burst * rate_den;
            for (uint32_t i = 0; i < burst; i++) {
                /* Una rampa, para poder ver discontinuidades si hiciera
                 * falta; el valor exacto no importa para estos chequeos. */
                int16_t v = (int16_t)(r->pushed & 0x7FFF);
                audio_ring_push(r, v, (int16_t)-v);
            }
        }
        audio_ring_pull(r, g_out, BLOCK);
    }
}

int main(void) {
    /* --- 1. Cebado: hasta juntar el colchon no se consume nada. --- */
    {
        AudioRing r;
        audio_ring_init(&r, 1024u, BLOCK);
        check_true("init: el objetivo cubre un bloque mas una rafaga",
                   r.target >= BLOCK + BURST);
        check_true("init: arranca en modo de llenado", r.filling == 1);

        /* Un solo frame de produccion: muy por debajo del objetivo. */
        for (uint32_t i = 0; i < BURST; i++) { audio_ring_push(&r, 100, -100); }
        check_true("sigue llenando con una sola rafaga", r.filling == 1);

        audio_ring_pull(&r, g_out, BLOCK);
        CHECK("mientras llena NO consume nada", audio_ring_level(&r), BURST);
        CHECK("mientras llena, el bloque entero sale sostenido", r.held, BLOCK);

        /* Produciendo hasta pasar el objetivo, deja de llenar. */
        while (r.filling) { audio_ring_push(&r, 100, -100); }
        check_true("al llegar al objetivo deja de llenar", r.filling == 0);
        check_true("y lo hace justo al alcanzarlo, no mucho despues",
                   audio_ring_level(&r) == r.target);
    }

    /* --- 2. Regimen con el ritmo exacto: ni un cuadro sostenido.
     * Este es EL chequeo que la version anterior no pasaba: con el
     * anillo pegado a cero, cada bloque sostenia cientos de cuadros. --- */
    {
        AudioRing r;
        audio_ring_init(&r, 1024u, BLOCK);
        /* Cebado. */
        while (r.filling) { audio_ring_push(&r, 1, -1); }
        uint64_t held_tras_cebado = r.held;

        run(&r, 2000u, BURST, 1u, 1u); /* ~62 segundos de audio */

        CHECK("regimen: ni un cuadro sostenido por falta de datos",
              r.held - held_tras_cebado, 0);
        CHECK("regimen: ningun re-cebado", r.refills, 0);
        CHECK("regimen: ningun cuadro descartado", r.dropped, 0);
        check_true("regimen: el nivel se queda cerca del objetivo",
                   audio_ring_level(&r) >= BLOCK &&
                   audio_ring_level(&r) <= r.target * 2u);
    }

    /* --- 3. Deriva REALISTA (0,1%): el emulador mide 0,07% de desvio
     * contra el reloj nominal del juego, asi que esto cubre con margen el
     * caso normal. Lo que importa aca es que se corrija MUY poco: una
     * correccion cada mil cuadros es inaudible, cientos no. --- */
    {
        AudioRing r;
        audio_ring_init(&r, 1024u, BLOCK);
        while (r.filling) { audio_ring_push(&r, 1, -1); }
        uint64_t held_tras_cebado = r.held;

        run(&r, 4000u, BURST, 1001u, 1000u);

        CHECK("deriva realista: ni un cuadro sostenido",
              r.held - held_tras_cebado, 0);
        CHECK("deriva realista: ningun re-cebado", r.refills, 0);
        CHECK("deriva realista: nada descartado", r.dropped, 0);
        check_true("deriva realista: menos de 2 correcciones por mil cuadros",
                   (r.skip + r.dup) * 1000u < r.out * 2u);
    }

    /* --- 4. Deriva EXTREMA, 0,5% en los dos sentidos. No es el desvio del
     * emulador (que esta medido en 0,07%) sino el del reloj de la placa
     * del usuario, que puede estar bastante mas lejos. El requisito es
     * sobrevivir: nivel acotado, sin vaciarse ni desbordar.
     *
     * Este es el caso que encontro el bug de autoridad: corrigiendo un
     * cuadro fijo por bloque (0,2%) el nivel se escapaba igual, nada mas
     * que despacio. La correccion ahora es proporcional al error. --- */
    {
        AudioRing r;
        audio_ring_init(&r, 1024u, BLOCK);
        while (r.filling) { audio_ring_push(&r, 1, -1); }

        run(&r, 4000u, BURST, 1005u, 1000u); /* productor mas RAPIDO */

        check_true("mas rapido: hubo correccion por salteo", r.skip > 0);
        CHECK("mas rapido: nada descartado por anillo lleno", r.dropped, 0);
        check_true("mas rapido: el nivel queda acotado",
                   audio_ring_level(&r) <= r.target * 2u);
        check_true("mas rapido: la correccion no excede el 1% de los cuadros",
                   r.skip * 100u < r.out);
    }
    {
        AudioRing r;
        audio_ring_init(&r, 1024u, BLOCK);
        while (r.filling) { audio_ring_push(&r, 1, -1); }
        uint64_t held_tras_cebado = r.held;

        run(&r, 4000u, BURST, 995u, 1000u); /* productor mas LENTO */

        check_true("mas lento: hubo correccion por repeticion", r.dup > 0);
        CHECK("mas lento: el anillo nunca se vacio del todo",
              r.held - held_tras_cebado, 0);
        CHECK("mas lento: ningun re-cebado", r.refills, 0);
        check_true("mas lento: la correccion no excede el 1% de los cuadros",
                   r.dup * 100u < r.out);
    }

    /* --- 5. Hipo del sistema: el productor se detiene un rato. Tiene que
     * re-cebar UNA vez y despues volver a andar limpio, en vez de quedar
     * raspando el fondo. --- */
    {
        AudioRing r;
        audio_ring_init(&r, 1024u, BLOCK);
        while (r.filling) { audio_ring_push(&r, 1, -1); }

        /* El productor no entrega nada durante varios bloques. */
        for (int b = 0; b < 8; b++) { audio_ring_pull(&r, g_out, BLOCK); }
        CHECK("hipo: re-cebo exactamente una vez", r.refills, 1);
        check_true("hipo: quedo en modo de llenado", r.filling == 1);

        /* Vuelve a producir: se rearma el colchon y sigue limpio. */
        uint64_t held_tras_hipo;
        while (r.filling) { audio_ring_push(&r, 2, -2); }
        held_tras_hipo = r.held;
        run(&r, 1000u, BURST, 1u, 1u);
        CHECK("tras el hipo: ni un cuadro sostenido mas",
              r.held - held_tras_hipo, 0);
        CHECK("tras el hipo: no volvio a re-cebar", r.refills, 1);
    }

    /* --- 6. TECHO DE LATENCIA: produciendo sin parar, el nivel NO se va
     * al tamanio del anillo. Antes si, y ese era el bug del turbo: con el
     * emulador produciendo 4x mas rapido que la placa, el anillo se
     * llenaba hasta 32767 cuadros (2 segundos) y al volver a velocidad
     * normal esos 2 segundos se seguian reproduciendo mientras el juego ya
     * habia avanzado. El usuario lo reporto exacto: "cuando dejo de
     * apretar turbo, el audio se desfasa de lo que va pasando". --- */
    {
        AudioRing r;
        audio_ring_init(&r, 1024u, BLOCK);
        uint32_t read_antes = r.read;
        for (uint32_t i = 0; i < AUDIO_RING_FRAMES + 100u; i++) {
            audio_ring_push(&r, (int16_t)i, (int16_t)-(int16_t)i);
        }
        check_true("techo: el nivel queda acotado, no llena el anillo",
                   audio_ring_level(&r) <= r.target * 2u);
        check_true("techo: y el acotado es de verdad chico en tiempo",
                   audio_ring_level(&r) * 1000u / 16384u <= 200u);
        check_true("techo: hubo descartes", r.dropped > 0);
        CHECK("techo: el indice de lectura no se movio", r.read, read_antes);

        /* Lo que se descarta es lo NUEVO, asi que lo que sale sigue siendo
         * el principio de lo que entro y en orden. */
        audio_ring_pull(&r, g_out, 16u);
        check_true("techo: lo que sale arranca cerca del principio",
                   g_out[0] >= 0 && g_out[0] < 64);
        int contigua = 1;
        for (uint32_t i = 1; i < 16u; i++) {
            if (g_out[i * 2u] != (int16_t)(g_out[0] + (int16_t)i)) { contigua = 0; }
        }
        check_true("techo: la secuencia que sale es contigua", contigua);
    }

    /* --- 6b. TURBO: el productor va 4x mas rapido un rato y despues
     * vuelve a la normalidad. Lo que importa es cuanto retraso queda
     * cuando vuelve -- eso es lo que el usuario escucha como desfase. --- */
    {
        AudioRing r;
        audio_ring_init(&r, 1024u, BLOCK);
        while (r.filling) { audio_ring_push(&r, 1, -1); }

        run(&r, 300u, BURST, 4000u, 1000u);  /* turbo 4x durante ~10 s */
        check_true("turbo: el retraso queda acotado por el techo",
                   audio_ring_level(&r) <= r.target * 2u);

        /* Sin resincronizar, volver a 1x deja el retraso ahi un buen rato:
         * la correccion suave son ~8 cuadros por bloque. */
        uint32_t sin_resync = audio_ring_level(&r);
        run(&r, 30u, BURST, 1000u, 1000u);
        check_true("sin resincronizar, el retraso baja MUY despacio",
                   audio_ring_level(&r) > r.target);

        /* Con la resincronizacion, el retraso se va de una. */
        audio_ring_request_resync(&r);
        run(&r, 1u, BURST, 1000u, 1000u);
        check_true("resincronizar deja el nivel en el objetivo",
                   audio_ring_level(&r) <= r.target + BURST);
        CHECK("y queda anotado", r.resyncs, 1);
        check_true("la resincronizacion sirvio de algo",
                   sin_resync > audio_ring_level(&r));

        /* Y despues sigue andando limpio. */
        uint64_t held_antes = r.held;
        run(&r, 500u, BURST, 1000u, 1000u);
        CHECK("tras resincronizar: ni un cuadro sostenido",
              r.held - held_antes, 0);
    }

    /* --- 7. Sostener, no chasquear: sin un solo cuadro producido, la
     * salida es el ultimo valor servido (silencio al arrancar), nunca
     * basura sin inicializar. --- */
    {
        AudioRing r;
        audio_ring_init(&r, 1024u, BLOCK);
        memset(g_out, 0x5A, sizeof(g_out));
        audio_ring_pull(&r, g_out, BLOCK);
        int todo_cero = 1;
        for (uint32_t i = 0; i < BLOCK * 2u; i++) {
            if (g_out[i] != 0) { todo_cero = 0; }
        }
        check_true("sin datos: sale silencio sostenido, no basura", todo_cero);
    }

    if (g_failures == 0) {
        printf("OK: ritmo del audio -- cebado del colchon, regimen sin "
               "sostener ni un cuadro, deriva realista corregida con menos "
               "de 2 cuadros por mil, deriva extrema (0,5%%) en los dos "
               "sentidos sin vaciarse ni desbordar, re-cebado unico tras un "
               "hipo del sistema, techo de latencia que acota el retraso "
               "cuando el emulador produce de mas (el turbo), y "
               "resincronizacion que lo borra de una al volver a velocidad "
               "normal\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
