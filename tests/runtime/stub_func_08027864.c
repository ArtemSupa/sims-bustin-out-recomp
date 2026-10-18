/* Doble de prueba de FUN_08027864 (120 bytes, sin investigar todavia):
 * registra la llamada y el argumento recibido (r0), y devuelve un
 * valor controlable desde el test via g_func_08027864_return -- para
 * poder probar la logica PROPIA de FUN_0803530c (que pasa un argumento
 * fijo y guarda el valor de retorno en una direccion fija) sin
 * necesitar entender ese cuerpo todavia.
 */
#include <stdint.h>

#include "cpu.h"

int g_func_08027864_call_count = 0;
uint32_t g_func_08027864_arg_r0 = 0;
uint32_t g_func_08027864_return = 0;

void func_08027864(CpuState *cpu);
void func_08027864(CpuState *cpu) {
    g_func_08027864_call_count++;
    g_func_08027864_arg_r0 = cpu->r0;
    cpu->r0 = g_func_08027864_return;
}
