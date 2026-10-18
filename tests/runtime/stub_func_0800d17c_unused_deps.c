/* Dobles de las OTRAS 5 dependencias de FUN_0800d17c, sin investigar
 * todavia. FUN_0800d4f0 SI se llama en el camino de "tween" probado en
 * test_func_0800d17c.c (con r0=indice de la entrada) -- se registra su
 * argumento. Las otras 4 (FUN_080272a8/bc/d0, FUN_080273a0) NO deberian
 * llamarse en ese camino (confirmado leyendo el p-code) -- se linkean
 * como red de seguridad: si alguna se llama inesperadamente, el
 * contador lo revela en vez de fallar silencioso o crashear por
 * simbolo faltante.
 */
#include <stdint.h>

#include "cpu.h"

int g_0800d4f0_call_count = 0;
uint32_t g_0800d4f0_arg_r0 = 0xFFFFFFFFu;
int g_080272a8_unexpected_calls = 0;
int g_080272bc_unexpected_calls = 0;
int g_080272d0_unexpected_calls = 0;
int g_080273a0_unexpected_calls = 0;

void func_0800d4f0(CpuState *cpu);
void func_0800d4f0(CpuState *cpu) {
    g_0800d4f0_call_count++;
    g_0800d4f0_arg_r0 = cpu->r0;
}

void func_080272a8(CpuState *cpu);
void func_080272a8(CpuState *cpu) { (void)cpu; g_080272a8_unexpected_calls++; }

void func_080272bc(CpuState *cpu);
void func_080272bc(CpuState *cpu) { (void)cpu; g_080272bc_unexpected_calls++; }

void func_080272d0(CpuState *cpu);
void func_080272d0(CpuState *cpu) { (void)cpu; g_080272d0_unexpected_calls++; }

void func_080273a0(CpuState *cpu);
void func_080273a0(CpuState *cpu) { (void)cpu; g_080273a0_unexpected_calls++; }
