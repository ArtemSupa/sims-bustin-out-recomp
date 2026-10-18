/* Dobles de prueba de FUN_080350b4 (96 bytes) y FUN_08035128 (18
 * bytes), las dos funciones que llama FUN_080350a4 en secuencia -- sin
 * investigar todavia, se stubean para probar solo el orden de llamada.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 4
uint32_t g_080350a4_call_history[HISTORY_MAX];
int g_080350a4_call_count = 0;

static void record(uint32_t id) {
    if (g_080350a4_call_count < HISTORY_MAX) {
        g_080350a4_call_history[g_080350a4_call_count] = id;
    }
    g_080350a4_call_count++;
}

void func_080350b4(CpuState *cpu);
void func_080350b4(CpuState *cpu) { (void)cpu; record(0x080350b4u); }

void func_08035128(CpuState *cpu);
void func_08035128(CpuState *cpu) { (void)cpu; record(0x08035128u); }
