#ifndef RECOMP_STACK_BALANCE_H
#define RECOMP_STACK_BALANCE_H

#include <stdint.h>

/* Chequeo de BALANCE DE PILA de cada funcion lifteada: toda funcion tiene
 * que retornar con `sp` valiendo lo mismo que al entrar.
 *
 * POR QUE EXISTE. Las fugas de pila son, con diferencia, la clase de bug
 * que mas veces freno este proyecto -- y siempre se encontraron del modo
 * mas caro posible, retrocediendo desde un sintoma lejano:
 *
 *   - El menu principal congelado: un `sp` que se iba arriba del tope de
 *     IWRAM, encontrado tras tres rondas de watchpoints y una hipotesis
 *     falsa. De ahi salio `cycle_check_stack()` (src/runtime/cycle_hook.h),
 *     que habria dado el frame exacto en segundos.
 *   - El cuelgue del frame 191: una fuga de 4 bytes por un `push` sin
 *     `pop`, que restauro `r11` del slot equivocado.
 *   - La pantalla de personalizacion (2026-11-26): una fuga de 12 bytes
 *     corrompe `r5`, que es callee-saved, dejandole un `lr`; el loop
 *     principal lee entonces `vblank_count` desde ROM, obtiene 0, y nunca
 *     puede salir de su espera. El sintoma visible estaba a SEIS niveles
 *     de distancia: "el bit BG2 de DISPCNT no se enciende".
 *
 * `cycle_check_stack()` solo avisa cuando `sp` ya se salio de IWRAM, o sea
 * cuando la fuga acumulada es enorme. Esto avisa en la PRIMERA funcion que
 * no cierra, con la direccion exacta y cuantos bytes.
 *
 * COMO DISTINGUE AL CULPABLE DE LAS VICTIMAS. Si A llama a B y B pierde
 * 12 bytes, A tambien retorna desbalanceada, y su llamador tambien, y asi
 * hasta arriba: un chequeo ingenuo reporta toda la cadena y no dice cual
 * es la causa. Aca se lleva la profundidad de llamada y se marca si algun
 * callee ya quedo desbalanceado durante ESTA invocacion; solo se reporta
 * como CULPABLE la funcion cuyo desbalance no se explica por un callee.
 * El resto se cuenta como arrastre, sin inundar la salida.
 *
 * NO ABORTA NUNCA. Un desbalance no siempre es un bug: los puntos de
 * entrada SECUNDARIOS (una direccion lifteada que entra a media funcion,
 * salteando el prologo) ejecutan el epilogo sin haber hecho el `push`
 * correspondiente, asi que legitimamente devuelven `sp` mas alto. Por eso
 * esto informa y deja que la persona lea la lista, en vez de romper un
 * test por algo que puede ser correcto. Mismo criterio que
 * cycle_check_stack().
 */

/* COMO SE HABILITA. El codigo generado llama a estas dos funciones
 * siempre, pero solo hacen algo real en los targets que definen
 * RECOMP_STACK_BALANCE y linkean stack_balance.c -- o sea la biblioteca
 * `generated_funcs` del CMakeLists, que es la que usan test_boot,
 * test_dispatch_table, test_interp_diff y sims_play (el juego completo).
 * Los ~120 tests de funcion individual compilan los generated/func_*.c
 * por su cuenta, sin esa definicion: ahi las dos llamadas quedan en nada
 * y esos tests mantienen su comportamiento EXACTO de antes. Mismo
 * criterio que ya usan cycle_set_tick_hook y dispatch_set_presync_hook:
 * el chequeo no se le impone a quien no necesita los subsistemas. */
/* ------------------------------------------------------------------ */
/* Consulta de resultados (para tests y herramientas)                  */
/* ------------------------------------------------------------------ */

typedef struct {
    uint32_t addr;        /* funcion lifteada */
    int32_t  delta;       /* sp_salida - sp_entrada, en bytes */
    uint64_t times;       /* cuantas veces retorno asi */
    int      is_culprit;  /* 1 = su propio cuerpo no cierra;
                           * 0 = arrastra el desbalance de un callee */
} StackBalanceEntry;

#ifdef RECOMP_STACK_BALANCE

/* Anota la entrada a una funcion lifteada. Devuelve el `sp` de entrada,
 * que el epilogo le pasa de vuelta a stack_balance_leave(). */
uint32_t stack_balance_enter(uint32_t sp_on_entry);

/* Anota la salida. Si `sp_on_exit` no coincide con `sp_on_entry`, lo
 * registra -- como culpable si ningun callee de esta invocacion quedo
 * desbalanceado, o como arrastre si si. */
void stack_balance_leave(uint32_t func_addr, uint32_t sp_on_entry, uint32_t sp_on_exit);

int                       stack_balance_count(void);
const StackBalanceEntry  *stack_balance_at(int index);

/* Cuantas veces se detecto un desbalance en total (incluido el arrastre y
 * lo que ya no entro en la tabla). Un 0 aca significa que ninguna funcion
 * lifteada perdio ni un byte de pila en toda la corrida. */
uint64_t stack_balance_total_events(void);

/* Imprime el informe ordenado (culpables primero, despues el arrastre) en
 * `path`, o por stderr si `path` es NULL. */
void stack_balance_write_report(const char *path);

/* Vuelve todo a cero. Hace falta despues de un `longjmp` que salte por
 * encima de epilogos lifteados (el arnes de test_boot al llegar al limite
 * de frames, el watchdog de test_interp_diff): esos saltos dejan la
 * profundidad de llamada sin cerrar. */
void stack_balance_reset(void);

#else /* !RECOMP_STACK_BALANCE -- version inerte */

static inline uint32_t stack_balance_enter(uint32_t sp_on_entry) {
    return sp_on_entry;
}
static inline void stack_balance_leave(uint32_t func_addr, uint32_t sp_on_entry,
                                       uint32_t sp_on_exit) {
    (void)func_addr; (void)sp_on_entry; (void)sp_on_exit;
}
static inline int stack_balance_count(void) { return 0; }
static inline const StackBalanceEntry *stack_balance_at(int index) {
    (void)index; return NULL;
}
static inline uint64_t stack_balance_total_events(void) { return 0; }
static inline void stack_balance_write_report(const char *path) { (void)path; }
static inline void stack_balance_reset(void) { }

#endif /* RECOMP_STACK_BALANCE */

#endif /* RECOMP_STACK_BALANCE_H */
