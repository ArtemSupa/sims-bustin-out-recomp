/* Doble de prueba de FUN_08037fec (sin investigar todavia): registra
 * la llamada y sus argumentos r0/r1/r2 para probar FUN_08037f94 sin
 * necesitar entender ese cuerpo todavia (probablemente carga el
 * sector de guardado desde el chip antes de validar el checksum).
 */
#include <stdint.h>

#include "cpu.h"

int g_08037fec_call_count = 0;
uint32_t g_08037fec_arg_r0 = 0;
uint32_t g_08037fec_arg_r1 = 0;
uint32_t g_08037fec_arg_r2 = 0;

void func_08037fec(CpuState *cpu);
void func_08037fec(CpuState *cpu) {
    g_08037fec_call_count++;
    g_08037fec_arg_r0 = cpu->r0;
    g_08037fec_arg_r1 = cpu->r1;
    g_08037fec_arg_r2 = cpu->r2;
}
