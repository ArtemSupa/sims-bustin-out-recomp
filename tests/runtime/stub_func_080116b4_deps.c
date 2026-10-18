/* Dobles de prueba de las 3 funciones que llama FUN_080116b4, sin
 * investigar todavia: FUN_0801155c (208 bytes), FUN_080119b0 (24
 * bytes, llamada DOS veces con argumentos distintos) y FUN_080117bc
 * (20 bytes). Registran orden/argumentos para probar la logica propia
 * de FUN_080116b4 sin necesitar entender esos cuerpos todavia.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 8
uint32_t g_080116b4_call_history[HISTORY_MAX];
int g_080116b4_call_count = 0;

static void record(uint32_t id) {
    if (g_080116b4_call_count < HISTORY_MAX) {
        g_080116b4_call_history[g_080116b4_call_count] = id;
    }
    g_080116b4_call_count++;
}

uint32_t g_0801155c_arg_r0 = 0;
void func_0801155c(CpuState *cpu);
void func_0801155c(CpuState *cpu) {
    record(0x0801155cu);
    g_0801155c_arg_r0 = cpu->r0;
}

#define PALETTE_HISTORY_MAX 4
uint32_t g_080119b0_arg_r0_history[PALETTE_HISTORY_MAX];
uint32_t g_080119b0_arg_r1_history[PALETTE_HISTORY_MAX];
int g_080119b0_call_count = 0;
void func_080119b0(CpuState *cpu);
void func_080119b0(CpuState *cpu) {
    record(0x080119b0u);
    if (g_080119b0_call_count < PALETTE_HISTORY_MAX) {
        g_080119b0_arg_r0_history[g_080119b0_call_count] = cpu->r0;
        g_080119b0_arg_r1_history[g_080119b0_call_count] = cpu->r1;
    }
    g_080119b0_call_count++;
}

void func_080117bc(CpuState *cpu);
void func_080117bc(CpuState *cpu) { (void)cpu; record(0x080117bcu); }
