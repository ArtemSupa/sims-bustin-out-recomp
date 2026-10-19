/* Dobles minimos de las dependencias de FUN_0800d17c que NO
 * participan en los caminos de bit1/bit2/bit3 (son del camino de
 * tween, bit0, ya probado en test_func_0800d17c.c): FUN_0800d4f0,
 * FUN_080273a0 y FUN_0804cd2c. Se linkean como red de seguridad
 * para revelar una llamada inesperada en vez de fallar por simbolo
 * faltante. A diferencia de stub_func_0800d17c_unused_deps.c (que
 * tambien stubea FUN_080272a8/bc/d0), estos tests de bit1/2/3 SI
 * necesitan esas 3 funciones reales -- por eso este archivo no las
 * toca.
 */
#include <stdint.h>

#include "cpu.h"

int g_0800d4f0_unexpected_calls = 0;

void func_0800d4f0(CpuState *cpu);
void func_0800d4f0(CpuState *cpu) { (void)cpu; g_0800d4f0_unexpected_calls++; }

int g_080273a0_unexpected_calls = 0;

void func_080273a0(CpuState *cpu);
void func_080273a0(CpuState *cpu) { (void)cpu; g_080273a0_unexpected_calls++; }

int g_0804cd2c_unexpected_calls = 0;

void func_0804cd2c(CpuState *cpu);
void func_0804cd2c(CpuState *cpu) { (void)cpu; g_0804cd2c_unexpected_calls++; }
