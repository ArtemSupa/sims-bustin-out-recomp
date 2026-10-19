/* Dobles de prueba de las 3 dependencias sin investigar de
 * FUN_08037b90: FUN_08037e9c (24B, retorno ignorado por el llamador),
 * FUN_08037e6c (42B, retorno leido pero -- hallazgo real -- NUNCA
 * cambia el control de flujo: el "loop interno" que lo consulta
 * siempre converge al mismo destino sin importar el valor, porque su
 * contador arranca en 0 y nunca llega a iterar de verdad) y
 * FUN_0801bb68 (154B, llamada por slot cuando el flag esta activo).
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 8

int g_08037e9c_call_count = 0;
uint32_t g_08037e9c_arg_history[HISTORY_MAX];

int g_08037e6c_call_count = 0;
uint32_t g_08037e6c_arg_history[HISTORY_MAX];
uint32_t g_08037e6c_return_value = 0;

int g_0801bb68_call_count = 0;
uint32_t g_0801bb68_arg_history[HISTORY_MAX];

void func_08037e9c(CpuState *cpu);
void func_08037e9c(CpuState *cpu) {
    if (g_08037e9c_call_count < HISTORY_MAX) {
        g_08037e9c_arg_history[g_08037e9c_call_count] = cpu->r0;
    }
    g_08037e9c_call_count++;
}

void func_08037e6c(CpuState *cpu);
void func_08037e6c(CpuState *cpu) {
    if (g_08037e6c_call_count < HISTORY_MAX) {
        g_08037e6c_arg_history[g_08037e6c_call_count] = cpu->r0;
    }
    g_08037e6c_call_count++;
    cpu->r0 = g_08037e6c_return_value;
}

void func_0801bb68(CpuState *cpu);
void func_0801bb68(CpuState *cpu) {
    if (g_0801bb68_call_count < HISTORY_MAX) {
        g_0801bb68_arg_history[g_0801bb68_call_count] = cpu->r0;
    }
    g_0801bb68_call_count++;
}
