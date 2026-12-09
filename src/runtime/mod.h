#ifndef RECOMP_MOD_H
#define RECOMP_MOD_H

#include <stdint.h>

/* Motor de mods: parches a los DATOS de la ROM, aplicados una sola vez
 * justo despues de cargarla y antes de que el juego corra una
 * instruccion.
 *
 * EN QUE SE DIFERENCIA DE UN CHEAT. Un cheat (src/runtime/cheat.c)
 * escribe RAM una vez por frame, peleandole al juego por una variable que
 * el juego recalcula. Un mod cambia la ROM: el juego lee el dato
 * cambiado y lo trata como si siempre hubiera sido asi. No hay pelea, no
 * hay costo por frame, y el cambio es permanente mientras el mod este
 * puesto. Son herramientas para cosas distintas: cheat para estado de la
 * partida, mod para contenido.
 *
 * ---------------------------------------------------------------------
 * LA LIMITACION IMPORTANTE, Y POR QUE ES INEVITABLE
 * ---------------------------------------------------------------------
 * Esto es una recompilacion estatica, no un emulador. El codigo ARM de la
 * ROM ya se tradujo a C y se compilo dentro del ejecutable; en tiempo de
 * ejecucion nadie vuelve a leer esos bytes. Entonces:
 *
 *   - Parchar bytes de DATOS funciona. Graficos, paletas, tablas,
 *     parametros: todo eso el juego lo lee por el bus, de g_rom, cada vez
 *     que lo necesita. Si cambiamos g_rom, cambia lo que ve el juego.
 *
 *   - Parchar bytes de CODIGO LIFTEADO no funciona. No "funciona a
 *     medias" ni "funciona raro": no hace absolutamente nada, porque la
 *     instruccion que se quiere cambiar ya no se lee de ahi. Es el precio
 *     de que el juego corra como codigo nativo.
 *
 *   - Parchar codigo que todavia corre INTERPRETADO si funciona, porque
 *     el interprete (src/runtime/interp.c) lee cada instruccion de la
 *     memoria viva por el bus, igual que el hardware. Es un detalle real
 *     pero no una base para construir: una funcion deja de ser
 *     interpretada en cuanto se liftea, y entonces el mod se apaga solo
 *     sin que nadie lo toque. Sirve para probar una idea, no para
 *     publicar un mod.
 *
 * Y eso es justo el modo de fallar mas cruel que podria tener esta
 * funcion: el parche carga, no da ningun error, y el juego se comporta
 * igual que antes. Quien lo intente va a buscar el error en su parche
 * durante horas.
 *
 * Por eso mod_apply_all() AVISA cuando un parche cae sobre codigo
 * lifteado, usando los limites reales de symbols/functions.csv
 * (mod_set_code_ranges(), que la capa de arriba le pasa desde la tabla
 * generada). No es una heuristica: son los mismos limites con los que se
 * tradujo cada funcion. El parche se aplica igual -- puede ser un dato
 * que quedo dentro de un rango mal delimitado, que en este proyecto ya
 * paso varias veces -- pero el aviso sale, y dice exactamente por que no
 * se va a ver nada.
 *
 * No depende de SDL ni de la plataforma: escribe en la ROM por
 * bus_rom_write(). Se prueba en tests/runtime/test_mod.c.
 */

#define MOD_MAX           32    /* mods distintos cargados a la vez */
#define MOD_NAME_MAX      64
#define MOD_MAX_PATCHES   512   /* trozos contiguos por mod */
#define MOD_MAX_SOURCES   8     /* archivos de parche referidos por mod */
#define MOD_SOURCE_MAX    192

/* Un trozo contiguo de bytes a escribir en un offset de la ROM. Los
 * bytes viven en un unico arena compartido (ver mod.c): un mod de
 * graficos puede ser un solo trozo de varios KB, y reservar eso por
 * parche multiplicado por MOD_MAX_PATCHES seria absurdo. */
typedef struct {
    uint32_t offset;      /* offset dentro de la ROM, no direccion 0x08... */
    uint32_t length;
    uint32_t data_at;     /* indice en el arena de bytes */
    uint8_t  from_file;   /* vino de un `parche = archivo`, no del texto */
} ModPatch;

typedef struct {
    char     name[MOD_NAME_MAX];
    int      enabled;
    int      patch_count;
    uint32_t bytes_total;      /* suma de los length, para informar */
    ModPatch patches[MOD_MAX_PATCHES];
    /* Archivos de parche que este mod referencio, tal cual se escribieron
     * en la lista. Se guardan para que mod_save_file() pueda volver a
     * emitir la linea `parche = ...` en vez de intentar volcar los bytes:
     * un .ips de graficos son megabytes de hexadecimal que nadie va a
     * editar, y escribirlos como texto ademas PERDERIA el parche la
     * proxima vez que se lea (el volcado se recorta). */
    char     sources[MOD_MAX_SOURCES][MOD_SOURCE_MAX];
    int      source_count;
} Mod;

/* Un rango de la ROM que el lifter tradujo a C. */
typedef struct {
    uint32_t start;   /* offset dentro de la ROM */
    uint32_t end;     /* exclusivo */
} ModCodeRange;

/* Vacia la lista de mods y el arena de bytes. */
void mod_reset(void);

int        mod_count(void);
const Mod *mod_at(int index);

/* Prende o apaga el mod `index`. Devuelve 1 si existia.
 *
 * OJO: apagarlo DESPUES de mod_apply_all() no deshace nada, porque el
 * parche ya esta en la ROM en memoria. Sirve para elegir que se aplica en
 * el proximo arranque, igual que una lista de mods de PC. El menu lo dice
 * asi. */
int mod_set_enabled(int index, int enabled);

/* Agrega un mod vacio y devuelve su indice, o -1 si no hay lugar. */
int mod_add(const char *name, int enabled);

/* Le agrega un trozo al mod `index`. Copia `data`. Devuelve 1 si entro,
 * 0 si el offset/largo se sale de la ROM o no queda arena, -1 si el
 * indice es invalido o ya no entran mas trozos. */
int mod_add_patch(int index, uint32_t offset, const uint8_t *data,
                  uint32_t length);

/* Le da al motor los limites de las funciones que el lifter tradujo a C,
 * para poder avisar cuando un parche cae sobre codigo (ver arriba). El
 * arreglo tiene que seguir vivo mientras se use el motor (la tabla
 * generada es estatica, asi que alcanza con pasarla). Pasar NULL/0
 * desactiva el aviso.
 *
 * Se inyecta en vez de incluirse para que mod.c no dependa de
 * generated/: asi el test puede armar sus propios rangos y verificar el
 * aviso sin linkear las 540 funciones. */
void mod_set_code_ranges(const ModCodeRange *ranges, int count);

/* Los rangos reales de este build. La DEFINE generated/dispatch_table.c
 * (ver tools/lifter/gen_dispatch_table.py), que es quien sabe que
 * funciones se tradujeron de verdad. Se declara aca, donde se usa, para
 * que la capa de arriba solo tenga que hacer:
 *
 *     int n; mod_set_code_ranges(mod_lifted_code_ranges(&n), n);
 *
 * Los binarios que linkean mod.c sin la tabla generada (los tests) no la
 * llaman y no la necesitan. */
const ModCodeRange *mod_lifted_code_ranges(int *count);

/* Cuantos bytes de `offset`..`offset+length` caen dentro de codigo
 * lifteado. 0 si no hay rangos cargados. */
uint32_t mod_code_overlap(uint32_t offset, uint32_t length);

/* Escribe en la ROM todos los parches de los mods activos, en el orden en
 * que se cargaron (el ultimo gana si dos se pisan, como cualquier gestor
 * de mods). Devuelve la cantidad de bytes escritos, o -1 si la ROM no
 * esta cargada.
 *
 * Avisa por stderr: cuantos mods y bytes se aplicaron, y por cada parche
 * que cae sobre codigo lifteado, que no va a tener efecto. */
long mod_apply_all(void);

/* 1 si ya se llamo a mod_apply_all() (el menu lo usa para explicar que
 * prender o apagar algo recien se nota al reiniciar). */
int mod_applied(void);

/* Cuantos bytes del ultimo mod_apply_all() cayeron sobre codigo lifteado,
 * o sea cuantos no van a tener ningun efecto.
 *
 * Existe para que el aviso se pueda VERIFICAR. Un mensaje por stderr es
 * invisible para un test, y el aviso es tan parte del contrato de esta
 * funcion como la escritura misma (ver la explicacion larga arriba): sin
 * algo que mirar, el test solo podria comprobar que no crashea. El menu
 * tambien lo usa para marcar en pantalla el mod que no va a hacer nada. */
uint32_t mod_last_code_bytes(void);

/* ------------------------------------------------------------------ */
/* Archivos de mod                                                     */
/* ------------------------------------------------------------------ */
/* FORMATO DE TEXTO (.txt), pensado para editarse a mano y para que un
 * parche chico se pueda leer en un diff:
 *
 *     # lo que empieza con # o ; es comentario
 *     [Paleta del menu en azul]
 *     activo = 1
 *     08eefcce = 00 00 1F 7C 0A 54 05 2C
 *
 *     [Otro cambio]
 *     activo = 0
 *     eefd00 = FF7F
 *
 *     [Un mod grande que vive en su propio archivo]
 *     activo = 1
 *     parche = graficos_nuevos.ips
 *
 * El nombre entre corchetes abre un mod; las lineas que siguen son
 * suyas, y pueden ser de dos clases: `direccion = bytes` para un cambio
 * chico escrito ahi mismo, o `parche = <archivo>` para traer los bytes de
 * un .ips (o de otro .txt) aparte. Un mod puede mezclar las dos.
 *
 * `parche` se resuelve RELATIVO al directorio del archivo de lista, no al
 * directorio actual: la lista y sus parches viajan juntos, y ya nos
 * costo un bug que una ruta dependiera de desde donde se lanza el juego
 * (ver docs/DECISIONS.md, 2026-12-09).
 *
 * La DIRECCION se lee siempre en hexadecimal, con o sin `0x`, y se acepta
 * tanto la direccion del mapa del GBA (`08eefcce`) como el offset crudo
 * dentro del archivo (`eefcce`): son el mismo lugar y las dos formas
 * circulan, asi que aceptar una sola seria una trampa de tipeo gratis.
 * Todo lo que caiga en la ventana de ROM se normaliza a offset.
 *
 * Los BYTES son hexadecimal, con o sin espacios: `00 1F 7C` y `001F7C`
 * son lo mismo. Tiene que haber una cantidad par de digitos.
 *
 * FORMATO IPS (.ips): el estandar de parches de ROM. Se acepta para poder
 * usar parches que ya existen y herramientas que ya existen, sin tener
 * que convertir nada a mano. Se soportan los trozos normales y los RLE
 * (largo 0), que es todo lo que define el formato. El truncado extendido
 * de 3 bytes al final se ignora con un aviso: agrandar o recortar la ROM
 * no tiene sentido acá, donde el codigo ya esta compilado.
 *
 * Mismo criterio de robustez que los cheats y la configuracion: una linea
 * o un trozo mal formado se avisa y se sigue leyendo el resto. */

/* Carga `path` SOBRE la lista actual (no la vacia). Elige el formato por
 * la extension: `.ips` -> IPS, cualquier otra -> texto. Devuelve la
 * cantidad de mods leidos, 0 si el archivo no existe (no es error), -1 si
 * existe y no se pudo leer. */
int mod_load_file(const char *path);

/* POR QUE UNA LISTA EN UN ARCHIVO Y NO "LEER UNA CARPETA DE MODS":
 * enumerar un directorio no se puede escribir en C portable (`dirent.h`
 * es POSIX y no existe en MSVC), y sacarlo a src/platform/ para esto
 * seria mover la decision de QUE se aplica y EN QUE ORDEN fuera del
 * motor, donde no se puede testear. Con una lista explicita el orden de
 * aplicacion es el mismo en cada arranque y en cualquier maquina, se ve
 * de un vistazo que hay puesto, y prender o apagar un mod es editar una
 * linea. Es como funciona cualquier gestor de mods serio.
 */

/* Reescribe `path` con la lista actual en formato de texto, conservando
 * que esta activo y que no. Devuelve 1 si escribio, -1 si fallo.
 *
 * Reescribe la LISTA, no los parches: los cambios chicos escritos a mano
 * salen como estaban y los `parche = archivo` vuelven a salir como
 * referencia al mismo archivo. Ningun .ips se toca.
 *
 * Es ida y vuelta: leer el archivo que esto escribe reconstruye la misma
 * lista. Lo verifica tests/runtime/test_mod.c, porque si no lo fuera, el
 * menu guardaria al salir y le borraria los mods al usuario. */
int mod_save_file(const char *path);

#endif /* RECOMP_MOD_H */
