/* Doble de prueba de FUN_08000618 (562 bytes, sin investigar
 * todavia), que llama FUN_08001168. Registra la llamada y el
 * argumento (r0) recibido, y devuelve un valor controlable (el
 * caller solo usa el byte alto del retorno).
 */
#include <stdint.h>

#include "cpu.h"

int g_func_08000618_call_count = 0;
uint32_t g_func_08000618_arg_r0 = 0;
uint32_t g_func_08000618_return = 0;

void func_08000618(CpuState *cpu);
void func_08000618(CpuState *cpu) {
    g_func_08000618_call_count++;
    g_func_08000618_arg_r0 = cpu->r0;
    cpu->r0 = g_func_08000618_return;
}
