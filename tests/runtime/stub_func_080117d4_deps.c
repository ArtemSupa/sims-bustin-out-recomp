/* Dobles de prueba de las 2 funciones que llama FUN_080117d4 (uno de
 * los 7+1 subsistemas sin nombrar de FUN_08027cac), sin investigar
 * todavia: FUN_08011a48 (38 bytes) y FUN_08011c18 (64 bytes). Solo
 * registran orden de llamada -- este es un trampolin puro.
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 4
uint32_t g_080117d4_call_history[HISTORY_MAX];
int g_080117d4_call_count = 0;

static void record(uint32_t id) {
    if (g_080117d4_call_count < HISTORY_MAX) {
        g_080117d4_call_history[g_080117d4_call_count] = id;
    }
    g_080117d4_call_count++;
}

void func_08011a48(CpuState *cpu);
void func_08011a48(CpuState *cpu) { (void)cpu; record(0x08011a48u); }

void func_08011c18(CpuState *cpu);
void func_08011c18(CpuState *cpu) { (void)cpu; record(0x08011c18u); }
