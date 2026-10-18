/* Dobles de prueba de las dos dependencias de FUN_0803a41c, sin
 * investigar todavia (solo se infiere su firma por como las llama el
 * caller, no se leyo su cuerpo):
 *   - FUN_08027a48(r0=puntero, r1=valor, r2=tamanio): parece un
 *     memset(dest, valor, tamanio) -- ya se vio el mismo patron de
 *     llamada en otra funcion de main() (`FUN_0801adf8`, con
 *     argumentos (0x03001A20, 0, 0x3C)).
 *   - FUN_08027ab4(r0=destino, r1=origen, r2=tamanio): parece un
 *     memcpy(dest, src, tamanio) -- mismo patron visto en
 *     `FUN_08046eb0` (argumentos (0x03002254, 0x03002254+0xB0, 0xB0)).
 * Ninguno de los dos stubs ejecuta la copia/llenado real -- solo
 * registran los argumentos, para no inventar semantica que no esta
 * confirmada leyendo el cuerpo real de esas funciones.
 */
#include <stdint.h>

#include "cpu.h"

int g_08027a48_call_count = 0;
uint32_t g_08027a48_arg_r0 = 0;
uint32_t g_08027a48_arg_r1 = 0;
uint32_t g_08027a48_arg_r2 = 0;

void func_08027a48(CpuState *cpu);
void func_08027a48(CpuState *cpu) {
    g_08027a48_call_count++;
    g_08027a48_arg_r0 = cpu->r0;
    g_08027a48_arg_r1 = cpu->r1;
    g_08027a48_arg_r2 = cpu->r2;
}

int g_08027ab4_call_count = 0;
uint32_t g_08027ab4_arg_r0 = 0;
uint32_t g_08027ab4_arg_r1 = 0;
uint32_t g_08027ab4_arg_r2 = 0;

void func_08027ab4(CpuState *cpu);
void func_08027ab4(CpuState *cpu) {
    g_08027ab4_call_count++;
    g_08027ab4_arg_r0 = cpu->r0;
    g_08027ab4_arg_r1 = cpu->r1;
    g_08027ab4_arg_r2 = cpu->r2;
}
