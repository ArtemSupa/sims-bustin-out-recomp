/* Dobles de prueba de FUN_0802d0b8 (98 bytes, toca REG_DMA3SAD -- ver
 * docs/HARDWARE.md) y FUN_0802d130 (28 bytes), las dos funciones que
 * llama FUN_0802ce7c entre sus dos copias de memoria. Sin investigar
 * todavia, se stubean para aislar la logica propia de FUN_0802ce7c.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 4
uint32_t g_0802ce7c_call_history[HISTORY_MAX];
int g_0802ce7c_call_count = 0;

static void record(uint32_t id) {
    if (g_0802ce7c_call_count < HISTORY_MAX) {
        g_0802ce7c_call_history[g_0802ce7c_call_count] = id;
    }
    g_0802ce7c_call_count++;
}

void func_0802d0b8(CpuState *cpu);
void func_0802d0b8(CpuState *cpu) { (void)cpu; record(0x0802d0b8u); }

void func_0802d130(CpuState *cpu);
void func_0802d130(CpuState *cpu) { (void)cpu; record(0x0802d130u); }
