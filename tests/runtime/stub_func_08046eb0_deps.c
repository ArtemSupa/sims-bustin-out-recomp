/* Dobles de prueba de las 5 funciones que llama FUN_08046eb0, sin
 * investigar todavia. Registran orden de llamada y los argumentos que
 * importan, para probar la logica propia de FUN_08046eb0 (el setup de
 * cada llamada) sin necesitar entender esos cuerpos todavia.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 8
uint32_t g_08046eb0_call_history[HISTORY_MAX];
int g_08046eb0_call_count = 0;

static void record(uint32_t id) {
    if (g_08046eb0_call_count < HISTORY_MAX) {
        g_08046eb0_call_history[g_08046eb0_call_count] = id;
    }
    g_08046eb0_call_count++;
}

void func_08047084(CpuState *cpu);
void func_08047084(CpuState *cpu) { (void)cpu; record(0x08047084u); }

uint32_t g_08046ef0_arg_r0 = 0;
uint32_t g_08046ef0_arg_r1 = 0;
void func_08046ef0(CpuState *cpu);
void func_08046ef0(CpuState *cpu) {
    record(0x08046ef0u);
    g_08046ef0_arg_r0 = cpu->r0;
    g_08046ef0_arg_r1 = cpu->r1;
}

uint32_t g_08027ab4_arg_r0 = 0;
uint32_t g_08027ab4_arg_r1 = 0;
uint32_t g_08027ab4_arg_r2 = 0;
void func_08027ab4(CpuState *cpu);
void func_08027ab4(CpuState *cpu) {
    record(0x08027ab4u);
    g_08027ab4_arg_r0 = cpu->r0;
    g_08027ab4_arg_r1 = cpu->r1;
    g_08027ab4_arg_r2 = cpu->r2;
}

uint32_t g_0801f944_arg_r0 = 0;
void func_0801f944(CpuState *cpu);
void func_0801f944(CpuState *cpu) {
    record(0x0801f944u);
    g_0801f944_arg_r0 = cpu->r0;
}

void func_08046fb0(CpuState *cpu);
void func_08046fb0(CpuState *cpu) { (void)cpu; record(0x08046fb0u); }
