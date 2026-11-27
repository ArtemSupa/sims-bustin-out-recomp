/* Ver src/runtime/stack_balance.h para el POR QUE y el criterio de
 * culpable-vs-arrastre. */
/* Este archivo ES la implementacion real, asi que pide su propia version
 * activa del header sin depender de como lo compile el target. */
#ifndef RECOMP_STACK_BALANCE
#define RECOMP_STACK_BALANCE 1
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stack_balance.h"

/* Profundidad maxima de anidamiento que se sigue. La pila real del juego
 * vive en los ~1 KB altos de IWRAM y cada marco gasta decenas de bytes,
 * asi que 256 niveles es mas de lo que el hardware puede sostener; pasado
 * ese punto se deja de seguir la profundidad (no se pierde la deteccion,
 * solo la distincion culpable/arrastre). */
#define DEPTH_MAX 256

/* Cuantas funciones distintas se recuerdan. El informe interesa por las
 * primeras: una fuga real aparece en una o dos funciones, no en cien. */
#define ENTRIES_MAX 128

static StackBalanceEntry g_entries[ENTRIES_MAX];
static int               g_entry_count = 0;
static uint64_t          g_total_events = 0;
static int               g_overflow_warned = 0;

/* Un flag por nivel: "algun callee de la invocacion en curso en ESTE nivel
 * quedo desbalanceado". Se usa para no acusar a la funcion que solo
 * arrastra la fuga de otra. */
static unsigned char g_callee_unbalanced[DEPTH_MAX + 1];
static int           g_depth = 0;

uint32_t stack_balance_enter(uint32_t sp_on_entry) {
    if (g_depth < DEPTH_MAX) {
        g_depth++;
        g_callee_unbalanced[g_depth] = 0;
    }
    return sp_on_entry;
}

static void record(uint32_t addr, int32_t delta, int is_culprit) {
    for (int i = 0; i < g_entry_count; i++) {
        if (g_entries[i].addr == addr && g_entries[i].delta == delta) {
            g_entries[i].times++;
            /* Si alguna vez fue culpable, queda marcada como culpable: una
             * funcion puede arrastrar la fuga de un callee en una
             * invocacion y perder pila por su cuenta en otra, y lo que
             * interesa es que su propio cuerpo no cierre. */
            if (is_culprit) { g_entries[i].is_culprit = 1; }
            return;
        }
    }
    if (g_entry_count >= ENTRIES_MAX) {
        if (!g_overflow_warned) {
            g_overflow_warned = 1;
            fprintf(stderr,
                "stack_balance: mas de %d funciones distintas con la pila "
                "desbalanceada -- se deja de registrar (con tantas, el "
                "problema no es una fuga puntual)\n", ENTRIES_MAX);
        }
        return;
    }
    g_entries[g_entry_count].addr = addr;
    g_entries[g_entry_count].delta = delta;
    g_entries[g_entry_count].times = 1;
    g_entries[g_entry_count].is_culprit = is_culprit;
    g_entry_count++;

    if (is_culprit) {
        /* Una linea por funcion culpable nueva, directo a stderr: es el
         * aviso que convierte seis niveles de investigacion en una
         * corrida. El arrastre NO se imprime (seria toda la cadena de
         * llamadas); queda en la tabla y en el informe. */
        fprintf(stderr,
            "stack_balance: func_%08x retorna con sp %s%d bytes "
            "(su propio cuerpo no cierra la pila)\n",
            addr, delta > 0 ? "+" : "", delta);
    }
}

void stack_balance_leave(uint32_t func_addr, uint32_t sp_on_entry, uint32_t sp_on_exit) {
    if (sp_on_exit != sp_on_entry) {
        g_total_events++;
        int blamed_callee = (g_depth > 0 && g_depth <= DEPTH_MAX)
                            ? g_callee_unbalanced[g_depth] : 0;
        record(func_addr, (int32_t)(sp_on_exit - sp_on_entry), !blamed_callee);
        /* Avisarle al llamador que su propio desbalance ya tiene dueño. */
        if (g_depth >= 1 && g_depth <= DEPTH_MAX) {
            g_callee_unbalanced[g_depth - 1] = 1;
        }
    }
    if (g_depth > 0) { g_depth--; }
}

int stack_balance_count(void) { return g_entry_count; }

const StackBalanceEntry *stack_balance_at(int index) {
    if (index < 0 || index >= g_entry_count) { return NULL; }
    return &g_entries[index];
}

uint64_t stack_balance_total_events(void) { return g_total_events; }

void stack_balance_write_report(const char *path) {
    FILE *f = path ? fopen(path, "w") : stderr;
    if (!f) { f = stderr; }

    fprintf(f, "# balance de pila de las funciones lifteadas\n");
    fprintf(f, "# total de retornos desbalanceados: %llu\n",
            (unsigned long long)g_total_events);
    if (g_entry_count == 0) {
        fprintf(f, "# ninguna funcion perdio ni un byte de pila en esta corrida.\n");
        if (f != stderr) { fclose(f); }
        return;
    }
    fprintf(f, "#\n# CULPABLES (su propio cuerpo no cierra la pila):\n");
    fprintf(f, "address,delta_bytes,veces\n");
    for (int i = 0; i < g_entry_count; i++) {
        if (g_entries[i].is_culprit) {
            fprintf(f, "0x%08X,%+d,%llu\n", g_entries[i].addr,
                    g_entries[i].delta, (unsigned long long)g_entries[i].times);
        }
    }
    fprintf(f, "#\n# ARRASTRE (solo propagan la fuga de un callee; no son la causa):\n");
    for (int i = 0; i < g_entry_count; i++) {
        if (!g_entries[i].is_culprit) {
            fprintf(f, "0x%08X,%+d,%llu\n", g_entries[i].addr,
                    g_entries[i].delta, (unsigned long long)g_entries[i].times);
        }
    }
    if (f != stderr) { fclose(f); }
}

void stack_balance_reset(void) {
    memset(g_entries, 0, sizeof(g_entries));
    memset(g_callee_unbalanced, 0, sizeof(g_callee_unbalanced));
    g_entry_count = 0;
    g_total_events = 0;
    g_overflow_warned = 0;
    g_depth = 0;
}
