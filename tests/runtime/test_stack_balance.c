/* Test del chequeo de balance de pila (src/runtime/stack_balance.c).
 *
 * Lo que de verdad hay que verificar aca no es "detecta que sp cambio"
 * -- eso es una comparacion -- sino la parte que NO es obvia: distinguir
 * al CULPABLE de las VICTIMAS. Si A llama a B y B pierde 12 bytes, A
 * tambien retorna desbalanceada, y su llamador tambien, y asi hasta
 * arriba. Un chequeo ingenuo reporta la cadena entera y no dice cual es
 * la causa, que es precisamente el problema que esta herramienta existe
 * para resolver (ver docs/PROGRESS.md 2026-11-26: la causa real estaba a
 * seis niveles del sintoma visible).
 *
 * Los casos de abajo simulan las formas en que esa cadena puede
 * aparecer, llamando a stack_balance_enter/leave igual que lo hace el
 * codigo generado por el lifter.
 */
#include <stdint.h>
#include <stdio.h>

#include "stack_balance.h"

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

/* Busca una funcion en la tabla y devuelve su entrada, o NULL. */
static const StackBalanceEntry *find(uint32_t addr) {
    for (int i = 0; i < stack_balance_count(); i++) {
        const StackBalanceEntry *e = stack_balance_at(i);
        if (e && e->addr == addr) { return e; }
    }
    return NULL;
}

/* Una funcion que cierra bien: entra y sale con el mismo sp. */
static void balanced(uint32_t addr, uint32_t sp) {
    uint32_t in = stack_balance_enter(sp);
    stack_balance_leave(addr, in, sp);
}

/* Una funcion que pierde `leak` bytes de pila. */
static void leaky(uint32_t addr, uint32_t sp, int32_t leak) {
    uint32_t in = stack_balance_enter(sp);
    stack_balance_leave(addr, in, (uint32_t)((int32_t)sp + leak));
}

int main(void) {
    /* --- Caso 1: todo cierra. No tiene que reportar NADA. Es el camino
     * comun y el que importa que no genere ruido: si una herramienta de
     * diagnostico avisa siempre, se la ignora. --- */
    stack_balance_reset();
    balanced(UINT32_C(0x08000100), UINT32_C(0x03007F00));
    balanced(UINT32_C(0x08000200), UINT32_C(0x03007EF0));
    CHECK("todo balanceado: cero eventos", stack_balance_total_events(), 0);
    CHECK("todo balanceado: cero funciones en la tabla", stack_balance_count(), 0);

    /* --- Caso 2: el caso real. A llama a B, B pierde 12 bytes, y A
     * arrastra ese desbalance hasta su propio retorno. B es la causa; A
     * es victima. Esta es exactamente la forma que tenia el bug de
     * `frame_scene_object_tick`. --- */
    stack_balance_reset();
    {
        const uint32_t sp_a = UINT32_C(0x03007F00);
        uint32_t in_a = stack_balance_enter(sp_a);
        leaky(UINT32_C(0x08027fd4), UINT32_C(0x03007EE0), -12); /* el callee pierde */
        /* A cierra bien lo suyo, pero hereda los 12 bytes del callee. */
        stack_balance_leave(UINT32_C(0x08001168), in_a, sp_a - 12u);
    }
    const StackBalanceEntry *culpable = find(UINT32_C(0x08027fd4));
    const StackBalanceEntry *victima  = find(UINT32_C(0x08001168));
    CHECK("cadena: se registraron las dos funciones", stack_balance_count(), 2);
    if (!culpable || !victima) {
        printf("FAIL: cadena: falta una de las dos funciones en la tabla\n");
        g_failures++;
    } else {
        CHECK("cadena: el callee queda marcado CULPABLE", culpable->is_culprit, 1);
        CHECK("cadena: el callee reporta -12 bytes", culpable->delta, -12);
        CHECK("cadena: el llamador NO queda marcado culpable", victima->is_culprit, 0);
        CHECK("cadena: el llamador tambien reporta -12", victima->delta, -12);
    }
    CHECK("cadena: dos retornos desbalanceados en total",
          stack_balance_total_events(), 2);

    /* --- Caso 3: dos niveles de arrastre. C pierde, B y A lo heredan.
     * Solo C puede ser culpable: si el criterio fuera "el mas profundo
     * que esta desbalanceado" sin llevar la cuenta por nivel, B tambien
     * se acusaria. --- */
    stack_balance_reset();
    {
        const uint32_t sp_a = UINT32_C(0x03007F00);
        uint32_t in_a = stack_balance_enter(sp_a);
        {
            const uint32_t sp_b = UINT32_C(0x03007EE0);
            uint32_t in_b = stack_balance_enter(sp_b);
            leaky(UINT32_C(0x0800C000), UINT32_C(0x03007EC0), -4);
            stack_balance_leave(UINT32_C(0x0800B000), in_b, sp_b - 4u);
        }
        stack_balance_leave(UINT32_C(0x0800A000), in_a, sp_a - 4u);
    }
    CHECK("tres niveles: solo el mas profundo es culpable",
          find(UINT32_C(0x0800C000)) && find(UINT32_C(0x0800C000))->is_culprit, 1);
    CHECK("tres niveles: el del medio es arrastre",
          find(UINT32_C(0x0800B000)) && !find(UINT32_C(0x0800B000))->is_culprit, 1);
    CHECK("tres niveles: el de arriba es arrastre",
          find(UINT32_C(0x0800A000)) && !find(UINT32_C(0x0800A000))->is_culprit, 1);

    /* --- Caso 4: un llamador que pierde pila POR SU CUENTA, con un
     * callee que cierra bien, SI es culpable. Es la contraparte del caso
     * 2: el criterio tiene que mirar si hubo un callee desbalanceado, no
     * simplemente "tengo callees". --- */
    stack_balance_reset();
    {
        const uint32_t sp_a = UINT32_C(0x03007F00);
        uint32_t in_a = stack_balance_enter(sp_a);
        balanced(UINT32_C(0x0800D000), UINT32_C(0x03007EE0)); /* el callee cierra bien */
        stack_balance_leave(UINT32_C(0x0800E000), in_a, sp_a - 8u);
    }
    CHECK("llamador con callee sano: el llamador ES culpable",
          find(UINT32_C(0x0800E000)) && find(UINT32_C(0x0800E000))->is_culprit, 1);
    CHECK("llamador con callee sano: el callee no aparece",
          find(UINT32_C(0x0800D000)) == NULL, 1);

    /* --- Caso 5: la MISMA funcion desbalanceada muchas veces se cuenta,
     * no se duplica. En el juego real una fuga aparece cientos de veces
     * por segundo; la tabla tiene que resumir, no desbordarse. --- */
    stack_balance_reset();
    for (int i = 0; i < 500; i++) {
        leaky(UINT32_C(0x0800F000), UINT32_C(0x03007F00), -12);
    }
    CHECK("repeticion: una sola fila", stack_balance_count(), 1);
    CHECK("repeticion: 500 veces contadas",
          find(UINT32_C(0x0800F000)) ? (long long)find(UINT32_C(0x0800F000))->times : -1,
          500);
    CHECK("repeticion: 500 eventos", stack_balance_total_events(), 500);

    /* --- Caso 6: una funcion que pierde pila con dos deltas DISTINTOS
     * (caminos de retorno distintos) se registra por separado: el delta
     * es parte de la identidad del sintoma. --- */
    stack_balance_reset();
    leaky(UINT32_C(0x08010000), UINT32_C(0x03007F00), -12);
    leaky(UINT32_C(0x08010000), UINT32_C(0x03007F00), +4);
    CHECK("dos deltas distintos: dos filas", stack_balance_count(), 2);

    /* --- Caso 7: reset deja todo limpio. --- */
    stack_balance_reset();
    CHECK("reset: tabla vacia", stack_balance_count(), 0);
    CHECK("reset: contador en cero", stack_balance_total_events(), 0);

    if (g_failures == 0) {
        printf("OK: balance de pila -- el camino balanceado no genera ruido, y "
               "en una cadena de llamadas solo la funcion cuyo PROPIO cuerpo no "
               "cierra queda marcada como culpable (verificado con arrastre de "
               "uno y de dos niveles, con el caso inverso de un llamador que "
               "pierde pila teniendo callees sanos, con repeticion y con dos "
               "deltas distintos)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
