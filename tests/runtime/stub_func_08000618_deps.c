/* Dobles de prueba de las 9 dependencias grandes sin investigar de
 * FUN_08000618 (562 bytes, el orquestador mas grande del barrido de
 * "todo lo que falte"): FUN_08001ccc, FUN_080023e8, FUN_08002c98,
 * FUN_080031e4, FUN_08003248, FUN_080034d8, FUN_0802d010,
 * FUN_080305e4, FUN_08031164. Se stubean para probar solo la logica
 * de orquestacion propia de FUN_08000618 (orden de llamadas +
 * argumentos + recorrido de listas enlazadas), sin necesitar entender
 * esos 9 cuerpos todavia (cada uno es un subsistema separado,
 * candidato a su propia sesion futura).
 */
#include <stdint.h>

#include "cpu.h"

#define HISTORY_MAX 16

int g_08001ccc_call_count = 0;
uint32_t g_08001ccc_arg_r0_history[HISTORY_MAX];
uint32_t g_08001ccc_arg_r1_history[HISTORY_MAX];
void func_08001ccc(CpuState *cpu);
void func_08001ccc(CpuState *cpu) {
    if (g_08001ccc_call_count < HISTORY_MAX) {
        g_08001ccc_arg_r0_history[g_08001ccc_call_count] = cpu->r0;
        g_08001ccc_arg_r1_history[g_08001ccc_call_count] = cpu->r1;
    }
    g_08001ccc_call_count++;
}

int g_080023e8_call_count = 0;
uint32_t g_080023e8_arg_r0_history[HISTORY_MAX];
void func_080023e8(CpuState *cpu);
void func_080023e8(CpuState *cpu) {
    if (g_080023e8_call_count < HISTORY_MAX) {
        g_080023e8_arg_r0_history[g_080023e8_call_count] = cpu->r0;
    }
    g_080023e8_call_count++;
}

int g_08002c98_call_count = 0;
void func_08002c98(CpuState *cpu);
void func_08002c98(CpuState *cpu) { (void)cpu; g_08002c98_call_count++; }

int g_080031e4_call_count = 0;
void func_080031e4(CpuState *cpu);
void func_080031e4(CpuState *cpu) { (void)cpu; g_080031e4_call_count++; }

int g_08003248_call_count = 0;
void func_08003248(CpuState *cpu);
void func_08003248(CpuState *cpu) { (void)cpu; g_08003248_call_count++; }

int g_080034d8_call_count = 0;
void func_080034d8(CpuState *cpu);
void func_080034d8(CpuState *cpu) { (void)cpu; g_080034d8_call_count++; }

int g_0802d010_call_count = 0;
void func_0802d010(CpuState *cpu);
void func_0802d010(CpuState *cpu) { (void)cpu; g_0802d010_call_count++; }

int g_080305e4_call_count = 0;
void func_080305e4(CpuState *cpu);
void func_080305e4(CpuState *cpu) { (void)cpu; g_080305e4_call_count++; }

int g_08031164_call_count = 0;
void func_08031164(CpuState *cpu);
void func_08031164(CpuState *cpu) { (void)cpu; g_08031164_call_count++; }
