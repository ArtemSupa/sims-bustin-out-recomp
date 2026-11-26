#ifndef RECOMP_INTERP_H
#define RECOMP_INTERP_H

#include <stdint.h>

#include "cpu.h"

/* Interprete ARM7TDMI (ARMv4T) de respaldo.
 *
 * POR QUE EXISTE (CLAUDE.md, Fase 3): "Saltos indirectos (`bx`, `mov pc`,
 * tablas): dispatcher por direccion. Si la direccion no esta en la tabla,
 * se registra en un log y se cae a un interprete de respaldo. Esas
 * direcciones se agregan luego a `symbols/`."
 *
 * Hasta ahora ese interprete no existia: `dispatch_call()` abortaba al no
 * encontrar la direccion (ver el comentario historico en
 * src/runtime/dispatch.c). Abortar fue una decision correcta mientras no
 * hubiera alternativa -- seguir sin saber que instruccion viene corrompe
 * el estado en silencio -- pero tiene un costo que se volvio el cuello de
 * botella real del proyecto: CADA destino nuevo detiene el juego por
 * completo, y encontrarlo cuesta una ronda entera de medicion contra
 * hardware real (ver docs/PROGRESS.md: la cadena pantalla -> DISPCNT ->
 * bloque sombra -> switch -> cabecera -> llamador convergio UN nivel por
 * ronda). Con el interprete, un destino desconocido pasa a ser una linea
 * de log y el juego sigue.
 *
 * NO reemplaza al lifter. Es red de seguridad y herramienta de
 * descubrimiento:
 *   - El codigo lifteado sigue siendo el camino principal (es el que se
 *     verifica funcion por funcion contra trazas).
 *   - Cuando el interprete encuentra un `bl` a una direccion que SI esta
 *     en la tabla de despacho, llama a la funcion lifteada en vez de
 *     interpretarla (ver interp_run_function()): asi el trabajo ya
 *     verificado se reusa y el modelo de ciclos no cambia de regimen a
 *     mitad de camino.
 *   - Las direcciones que interpreta quedan registradas para agregarlas
 *     despues a symbols/ y liftearlas de verdad.
 *
 * MODELO DE CICLOS: replica EXACTAMENTE el de `estimate_cycles()` de
 * tools/lifter/codegen.py (misma base por instruccion, mismos extras por
 * load/store/mult/branch/swi) y usa los MISMOS helpers de cycle_hook.h
 * (cycle_rom_fetch_cost, cycle_mem_access_extra, cycle_rom_mark_next_fetch_n,
 * cycle_rom_prefetch_credit). No es una segunda calibracion: si el modelo
 * cambia, cambia para los dos lados.
 */

/* Interpreta desde `entry` hasta que la funcion RETORNE, y deja el
 * resultado en `cpu` (misma convencion que una funcion lifteada: entra y
 * sale con el estado en el struct, nada de valores de retorno).
 *
 * "Retornar" se detecta igual que lo detecta el hardware: la funcion
 * retorna cuando el PC vuelve a valer el `lr` con el que se entro. Eso
 * cubre los tres idioms reales de esta ROM (`bx lr`, `pop {pc}`, y el
 * idiom Thumb-1 `pop {rN}; bx rN`) sin tener que reconocerlos por
 * patron, y tambien cubre el tail-call (la funcion destino retorna
 * directo al `lr` heredado).
 *
 * `thumb` es el modo de `entry`: 1 = Thumb, 0 = ARM. Es un parametro
 * explicito a proposito -- adivinar el modo mirando los bytes seria
 * exactamente la clase de suposicion que ya costo cuatro bugs en este
 * proyecto (ver docs/PROGRESS.md, "metadatos de funcion mal puestos").
 * Quien llama lo sabe: en un `bx` es el bit 0 del registro destino, y en
 * un `b`/`bl` directo es el modo del llamador (ARMv4T no tiene `blx`,
 * asi que una rama directa NUNCA cambia de modo).
 *
 * Devuelve 0 si retorno normalmente, no-cero si se corto por el limite
 * de seguridad de instrucciones (ver INTERP_MAX_INSNS en interp.c) -- eso
 * ultimo significa que `lr` no era una direccion de retorno valida, o sea
 * que el modo o la direccion de entrada estaban mal.
 */
int interp_run_function(CpuState *cpu, uint32_t entry, int thumb);

/* Registro de direcciones que hubo que interpretar porque no estaban en
 * la tabla de despacho -- la "log" que pide CLAUDE.md. Se imprime cada
 * direccion UNA sola vez por stderr (sin inundar la salida de un juego
 * corriendo a 60 fps) y, si la variable de entorno RECOMP_INTERP_LOG
 * apunta a un archivo, tambien se acumula ahi en formato consumible por
 * tools/ (una linea `0x%08X,arm|thumb,%llu` por direccion, ordenable y
 * pegable en symbols/functions.csv).
 */
void interp_log_unresolved(uint32_t addr, int thumb);

/* Cuantas direcciones distintas se registraron, y cual es la n-esima
 * (para que un test o una herramienta pueda revisarlas sin parsear
 * stderr). `thumb_out` puede ser NULL. */
int      interp_unresolved_count(void);
uint32_t interp_unresolved_at(int index, int *thumb_out);

/* Contadores de diagnostico: cuantas instrucciones interpreto en total y
 * cuantas veces se entro al interprete. Sirven para medir cuanto del
 * juego esta corriendo interpretado (si crece sin parar, falta liftear). */
extern uint64_t g_interp_insns;
extern uint64_t g_interp_entries;

/* Ciclos que NINGUNO de los dos caminos cobra -- medidos, no cobrados --
 * por las cargas del literal pool en Thumb (`ldr rd,[pc,#imm]`).
 *
 * HALLAZGO (medido con tests/runtime/test_interp_diff.c, 2026-11-25):
 * GBATEK no distingue "acceso a dato" de "acceso a instruccion" para los
 * wait-states de ROM -- los dos pagan la misma tabla de WAITCNT -- asi que
 * una carga del literal pool DEBERIA pagarlos. El lifter no se los cobra:
 * Ghidra representa la forma Thumb de esa carga como la lectura DIRECTA de
 * un varnode RAM en vez de una operacion LOAD, y la rama de
 * `_translate_op()` (tools/lifter/codegen.py) que emite
 * `cycle_mem_access_extra()` es la de LOAD. En la forma ARM de la MISMA
 * instruccion Ghidra si emite un LOAD, asi que ahi el lifter SI los cobra:
 * la omision es ASIMETRICA entre modos, lo que confirma que es un artefacto
 * de como Ghidra representa la instruccion, no una decision de calibracion.
 *
 * El hueco tiene dos partes, las dos de la misma raiz: los wait-states del
 * dato (7 ciclos por carga de 32 bits con el WAITCNT que usa esta ROM) y,
 * encadenado, el costo de la fetch SIGUIENTE, que deberia ser N y no S
 * porque el acceso al dato rompe la secuencialidad del bus del GamePak
 * (2 ciclos mas, ver cycle_rom_fetch_cost() en cycle_hook.h).
 *
 * El interprete ESPEJA al lifter (no cobra ninguna de las dos partes) por
 * la razon que explica interp_load_thumb_literal() en interp.c: un solo
 * modelo de ciclos con dos implementaciones identicas vale mas que dos
 * modelos, uno de ellos mas correcto. Arreglarlo de verdad es trabajo de
 * la linea de calibracion, que mide contra hardware real.
 *
 * Este contador es la MEDICION que esa linea de trabajo necesita: cuanto
 * esta sin cobrar, acumulado. No afecta el reloj. */
extern uint64_t g_interp_thumb_literal_extra;

/* Vuelve todo a cero (contadores y registro de direcciones) -- para
 * tests que corren mas de un caso en el mismo proceso. */
void interp_reset(void);

#endif /* RECOMP_INTERP_H */
