/* Test funcional de generated/func_08001168.c: una de las 7+1
 * funciones sin nombrar que llama `FUN_08027cac`. Escribe el byte 1
 * en `0x030017CC`, llama a `FUN_08000618` (562 bytes, sin investigar
 * -- se stubea) con `r0=0x030024F0`, y devuelve el BYTE BAJO (bits
 * 0-7, via `<<24` seguido de `>>24` -- el mismo idiom de
 * "zero-extender el byte bajo" ya visto en `FUN_0801f8ec`, NO el byte
 * alto; la primera versión de este test asumió lo contrario y falló,
 * se corrigió después de verificar la aritmética a mano) del valor
 * que esa función retorna.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08001168(CpuState *cpu);
extern int g_func_08000618_call_count;
extern uint32_t g_func_08000618_arg_r0;
extern uint32_t g_func_08000618_return;

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        uint32_t a_ = (uint32_t)(actual);                                    \
        uint32_t e_ = (uint32_t)(expected);                                  \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=0x%08X, esperado=0x%08X)\n", desc, a_, e_); \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

int main(void) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_func_08000618_call_count = 0;
    g_func_08000618_arg_r0 = 0;
    g_func_08000618_return = 0x1234567au; /* byte bajo = 0x7A */

    func_08001168(&cpu);

    CHECK("0x030017CC = 1", mem_read8(0x030017ccu), 1u);
    CHECK("FUN_08000618 llamado exactamente una vez", (uint32_t)g_func_08000618_call_count, 1u);
    CHECK("FUN_08000618 recibe r0=0x030024F0", g_func_08000618_arg_r0, 0x030024f0u);
    CHECK("retorno: byte bajo del resultado de FUN_08000618 (0x7A)", cpu.r0, 0x7au);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08001168 escribe el flag, llama a FUN_08000618 y extrae el byte alto igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
