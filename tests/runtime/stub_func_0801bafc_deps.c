/* Dobles de prueba de las 4 funciones que llama FUN_0801bafc en
 * secuencia (sin argumentos ni logica propia, puro trampolin) -- sin
 * investigar todavia, se stubean para confirmar el orden exacto.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 8
uint32_t g_0801bafc_call_history[HISTORY_MAX];
int g_0801bafc_call_count = 0;

static void record(uint32_t id) {
    if (g_0801bafc_call_count < HISTORY_MAX) {
        g_0801bafc_call_history[g_0801bafc_call_count] = id;
    }
    g_0801bafc_call_count++;
}

void func_0802c6b0(CpuState *cpu);
void func_0802c6b0(CpuState *cpu) { (void)cpu; record(0x0802c6b0u); }

void func_0802ead8(CpuState *cpu);
void func_0802ead8(CpuState *cpu) { (void)cpu; record(0x0802ead8u); }

void func_0803c58c(CpuState *cpu);
void func_0803c58c(CpuState *cpu) { (void)cpu; record(0x0803c58cu); }

void func_0803bfc4(CpuState *cpu);
void func_0803bfc4(CpuState *cpu) { (void)cpu; record(0x0803bfc4u); }
