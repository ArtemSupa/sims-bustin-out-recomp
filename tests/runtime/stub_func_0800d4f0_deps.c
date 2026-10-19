/* Dobles de prueba de las dos dependencias de FUN_0800d4f0, sin
 * investigar todavia (su cuerpo real queda fuera de alcance -- solo
 * importa que el caller pasa el "delta" entero del eje en r0 y que
 * ese registro sobrevive intacto hasta despues de la llamada, que es
 * exactamente lo que el codigo generado de FUN_0800d4f0 asume: no
 * vuelve a leer el delta de memoria, reusa r0 tal cual quedo). Por
 * eso el stub NO toca ningun registro -- solo registra la llamada.
 */
#include <stdint.h>

#include "cpu.h"

int g_0802725c_call_count = 0;
uint32_t g_0802725c_arg_r0 = 0;

void func_0802725c(CpuState *cpu);
void func_0802725c(CpuState *cpu) {
    g_0802725c_call_count++;
    g_0802725c_arg_r0 = cpu->r0;
}

int g_08027218_call_count = 0;
uint32_t g_08027218_arg_r0 = 0;

void func_08027218(CpuState *cpu);
void func_08027218(CpuState *cpu) {
    g_08027218_call_count++;
    g_08027218_arg_r0 = cpu->r0;
}
