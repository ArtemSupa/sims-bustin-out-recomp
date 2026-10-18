/* Dobles de prueba de FUN_0801f314 (20 bytes) y FUN_0801f0e4 (100
 * bytes), las dos funciones que llama FUN_0801f304 en secuencia -- sin
 * investigar todavia, se stubean para probar solo el orden de llamada
 * de FUN_0801f304 (un trampolin de dos llamadas, sin argumentos ni
 * logica propia).
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 4
uint32_t g_0801f304_call_history[HISTORY_MAX];
int g_0801f304_call_count = 0;

static void record(uint32_t id) {
    if (g_0801f304_call_count < HISTORY_MAX) {
        g_0801f304_call_history[g_0801f304_call_count] = id;
    }
    g_0801f304_call_count++;
}

void func_0801f314(CpuState *cpu);
void func_0801f314(CpuState *cpu) { (void)cpu; record(0x0801f314u); }

void func_0801f0e4(CpuState *cpu);
void func_0801f0e4(CpuState *cpu) { (void)cpu; record(0x0801f0e4u); }
