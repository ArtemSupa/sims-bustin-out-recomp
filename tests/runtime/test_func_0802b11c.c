/* Test funcional de generated/func_0802b11c.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Llama a `FUN_08027864` (120
 * bytes, sin investigar -- se stubea con un doble que da un retorno
 * DISTINTO por llamada, ver tests/runtime/stub_func_08027864_multi.c)
 * tres veces con argumentos distintos, guardando cada retorno en una
 * direccion fija:
 *   1) FUN_08027864(0x2000) -> guardado en 0x030043FC
 *   2) FUN_08027864(0x2800) -> guardado en 0x03001DD8
 *   3) FUN_08027864(0x4000) -> guardado en 0x03001DDC
 * y despues lee de vuelta el resultado de la SEGUNDA llamada
 * (`*(0x03001DD8)`), le suma 4, y lo guarda en 0x03001DE0.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0802b11c(CpuState *cpu);
extern int g_func_08027864_call_count;
extern uint32_t g_func_08027864_arg_history[];
extern uint32_t g_func_08027864_return_history[];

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
    g_func_08027864_call_count = 0;
    g_func_08027864_return_history[0] = 0x11111111u;
    g_func_08027864_return_history[1] = 0x22222222u;
    g_func_08027864_return_history[2] = 0x33333333u;

    func_0802b11c(&cpu);

    CHECK("FUN_08027864 llamado 3 veces", (uint32_t)g_func_08027864_call_count, 3u);
    CHECK("1ra llamada: arg=0x2000", g_func_08027864_arg_history[0], 0x2000u);
    CHECK("2da llamada: arg=0x2800", g_func_08027864_arg_history[1], 0x2800u);
    CHECK("3ra llamada: arg=0x4000", g_func_08027864_arg_history[2], 0x4000u);

    CHECK("retorno 1 guardado en 0x030043FC", mem_read32(0x030043fcu), 0x11111111u);
    CHECK("retorno 2 guardado en 0x03001DD8", mem_read32(0x03001dd8u), 0x22222222u);
    CHECK("retorno 3 guardado en 0x03001DDC", mem_read32(0x03001ddcu), 0x33333333u);
    CHECK("0x03001DE0 = retorno2 + 4", mem_read32(0x03001de0u), 0x22222226u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0802b11c llama 3 veces a FUN_08027864 y combina el resultado igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
