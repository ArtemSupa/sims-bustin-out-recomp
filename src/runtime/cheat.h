#ifndef RECOMP_CHEAT_H
#define RECOMP_CHEAT_H

#include <stdint.h>

/* Motor de cheats: escribe valores fijos en la RAM del juego una vez por
 * frame.
 *
 * POR QUE UNA VEZ POR FRAME Y NO UNA SOLA VEZ. Es como funcionan los
 * cheats de verdad en cualquier emulador, y el motivo es el juego: su
 * propio codigo recalcula y pisa esos valores todo el tiempo. Un "dinero
 * infinito" que se escribe una vez dura hasta que el juego vuelva a tocar
 * esa variable, o sea nada. Escribiendolo cada frame, el valor gana.
 *
 * DONDE SE PUEDE ESCRIBIR. Solo RAM: EWRAM, IWRAM, paleta, VRAM y OAM. Se
 * rechaza la ROM (es de solo lectura, escribirla no hace nada y esconde el
 * error de tipeo) y se rechazan los registros de I/O (0x04000000): una
 * direccion mal puesta ahi puede disparar un DMA o reprogramar un timer, y
 * el sintoma seria indistinguible de un bug del emulador. Esa clase de
 * confusion cuesta horas, asi que mejor que el cheat no cargue.
 *
 * El motor no depende de SDL ni de la plataforma: escribe por el bus, que
 * es por donde pasa todo lo demas. Se prueba en tests/runtime/test_cheat.c.
 */

#define CHEAT_MAX          64   /* cheats distintos */
#define CHEAT_MAX_POKES    32   /* escrituras por cheat */
#define CHEAT_NAME_MAX     48

typedef struct {
    uint32_t address;
    uint32_t value;
    uint8_t  width;   /* 8, 16 o 32 bits */
} CheatPoke;

typedef struct {
    char      name[CHEAT_NAME_MAX];
    int       enabled;
    int       poke_count;
    CheatPoke pokes[CHEAT_MAX_POKES];
} Cheat;

/* Vacia la lista. */
void cheat_reset(void);

/* Cuantos cheats hay cargados, y acceso a cada uno (para el menu). */
int          cheat_count(void);
const Cheat *cheat_at(int index);

/* Prende o apaga el cheat `index`. Devuelve 1 si existia. */
int cheat_set_enabled(int index, int enabled);

/* Agrega un cheat vacio y devuelve su indice, o -1 si no hay lugar. */
int cheat_add(const char *name, int enabled);

/* Interpreta un codigo GameShark de dos palabras ("13003954", "0000FFFF")
 * y lo deja en `*out`. Devuelve 1 si el tipo es uno de los de escritura
 * directa y la direccion es RAM; 0 si no. */
int cheat_parse_gameshark(uint32_t word1, uint32_t word2, CheatPoke *out);

/* Le agrega una escritura al cheat `index`. Devuelve 1 si se agrego, 0 si
 * la direccion no es RAM escribible o el ancho no es 8/16/32, -1 si el
 * indice es invalido o ya no entran mas. */
int cheat_add_poke(int index, uint32_t address, uint32_t value, uint8_t width);

/* Aplica TODOS los cheats activos. La capa de plataforma la llama una vez
 * por frame. */
void cheat_apply(void);

/* Cuantas escrituras hizo `cheat_apply` en total, para diagnostico. */
uint64_t cheat_pokes_applied(void);

/* ------------------------------------------------------------------ */
/* Archivo de cheats                                                   */
/* ------------------------------------------------------------------ */
/* Formato de texto, pensado para editarse a mano:
 *
 *     # lo que empieza con # o ; es comentario
 *     [Dinero al maximo]
 *     activo = 1
 *     02001234:32 = 999999
 *
 *     [Necesidades llenas]
 *     activo = 0
 *     02005678:8 = 100
 *     02005679:8 = 100
 *
 * El nombre entre corchetes abre un cheat; las lineas de
 * `direccion:ancho = valor` que siguen son suyas.
 *
 * La DIRECCION siempre se lee en hexadecimal, con o sin `0x`: es la
 * convencion universal de los cheats de consola. El VALOR se lee en
 * decimal salvo que lleve `0x` adelante o `h` atras, porque un "999999"
 * de dinero se escribe en decimal y un "0xFF" de un contador no.
 *
 * Tambien se aceptan CODIGOS GAMESHARK tal cual se publican, en una linea
 * de dos palabras hexadecimales:
 *
 *     [Dinero ilimitado]
 *     activo = 1
 *     13003954 0000FFFF
 *
 * Formato de GameShark Advance: el primer digito es el tipo (0 = escribir
 * 8 bits, 1 = 16 bits, 2 = 32 bits), los 7 que siguen son la direccion, y
 * la segunda palabra es el valor. Ese ejemplo es "escribir 0xFFFF de 16
 * bits en 0x03003954".
 *
 * Limitacion importante: muchos codigos de GBA publicados estan CIFRADOS
 * (GameShark Advance v3 / Action Replay v3) y no se pueden usar asi. Se
 * reconocen porque su direccion no cae en ninguna region de RAM; en ese
 * caso el cheat se rechaza con un aviso que lo dice, en vez de escribir en
 * cualquier lado.
 *
 * Mismo criterio de robustez que la configuracion: una linea mal escrita
 * se ignora con un aviso y el resto del archivo se sigue leyendo. */

/* Carga `path` SOBRE la lista actual (no la vacia: llamar cheat_reset()
 * antes si se quiere reemplazar). Devuelve la cantidad de cheats leidos,
 * 0 si el archivo no existe (no es error), -1 si existe y no se pudo
 * abrir. Los errores de formato se avisan por stderr y no detienen la
 * lectura. */
int cheat_load_file(const char *path);

/* Reescribe `path` con la lista actual, conservando que esta activo y que
 * no. Devuelve 1 si escribio, -1 si fallo. */
int cheat_save_file(const char *path);

#endif /* RECOMP_CHEAT_H */
