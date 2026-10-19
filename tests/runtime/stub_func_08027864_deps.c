/* Dobles de prueba de las 4 dependencias chicas de FUN_08027864/
 * FUN_080278e4 (el allocador tipo malloc/calloc sobre el sub-pool ya
 * confirmado de FUN_08027b20): FUN_08027b68 (calcula espacio libre
 * disponible desde un puntero actual), FUN_08027b88/FUN_08027b9c
 * (empalman el "resto" en dos listas enlazadas dobles intrusivas,
 * offsets +0x0/+0x4 y +0x8/+0xc del mismo nodo), FUN_08027c00
 * (desempalma un nodo de la segunda lista). Se stubean porque su
 * manejo exacto de listas enlazadas dobles es lo bastante complejo
 * (y con suficiente riesgo de estado inconsistente si se fabrica mal
 * en un test) como para tratarlas igual que las 9 dependencias
 * stubeadas de FUN_08000618 -- se prueba la orquestacion propia del
 * allocador, no la mecanica interna de estas 4.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 8

int g_08027b68_call_count = 0;
uint32_t g_08027b68_arg_r0_history[HISTORY_MAX];
uint32_t g_08027b68_arg_r1_history[HISTORY_MAX];
uint32_t g_08027b68_return_value = 0;
void func_08027b68(CpuState *cpu);
void func_08027b68(CpuState *cpu) {
    if (g_08027b68_call_count < HISTORY_MAX) {
        g_08027b68_arg_r0_history[g_08027b68_call_count] = cpu->r0;
        g_08027b68_arg_r1_history[g_08027b68_call_count] = cpu->r1;
    }
    g_08027b68_call_count++;
    cpu->r0 = g_08027b68_return_value;
}

int g_08027b88_call_count = 0;
uint32_t g_08027b88_arg_r0_history[HISTORY_MAX];
uint32_t g_08027b88_arg_r1_history[HISTORY_MAX];
void func_08027b88(CpuState *cpu);
void func_08027b88(CpuState *cpu) {
    if (g_08027b88_call_count < HISTORY_MAX) {
        g_08027b88_arg_r0_history[g_08027b88_call_count] = cpu->r0;
        g_08027b88_arg_r1_history[g_08027b88_call_count] = cpu->r1;
    }
    g_08027b88_call_count++;
}

int g_08027b9c_call_count = 0;
uint32_t g_08027b9c_arg_r0_history[HISTORY_MAX];
uint32_t g_08027b9c_arg_r1_history[HISTORY_MAX];
void func_08027b9c(CpuState *cpu);
void func_08027b9c(CpuState *cpu) {
    if (g_08027b9c_call_count < HISTORY_MAX) {
        g_08027b9c_arg_r0_history[g_08027b9c_call_count] = cpu->r0;
        g_08027b9c_arg_r1_history[g_08027b9c_call_count] = cpu->r1;
    }
    g_08027b9c_call_count++;
}

int g_08027c00_call_count = 0;
uint32_t g_08027c00_arg_r0_history[HISTORY_MAX];
uint32_t g_08027c00_arg_r1_history[HISTORY_MAX];
void func_08027c00(CpuState *cpu);
void func_08027c00(CpuState *cpu) {
    if (g_08027c00_call_count < HISTORY_MAX) {
        g_08027c00_arg_r0_history[g_08027c00_call_count] = cpu->r0;
        g_08027c00_arg_r1_history[g_08027c00_call_count] = cpu->r1;
    }
    g_08027c00_call_count++;
}
