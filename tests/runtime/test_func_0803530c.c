/* Test funcional de generated/func_0803530c.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia (ver docs/HARDWARE.md). Pasa el
 * argumento fijo 0x9C4 (2500) a `FUN_08027864` (120 bytes, sin
 * investigar -- se stubea, ver tests/runtime/stub_func_08027864.c) y
 * guarda su valor de retorno en la direccion fija 0x03001F10.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803530c(CpuState *cpu);
extern int g_func_08027864_call_count;
extern uint32_t g_func_08027864_arg_r0;
extern uint32_t g_func_08027864_return;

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
    /* 0x8035320 -> 0x03001F10 (direccion destino)
     * 0x8035324 -> 0x9C4 (argumento fijo) */
    const uint32_t target_addr = 0x03001f10u;

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_func_08027864_call_count = 0;
    g_func_08027864_arg_r0 = 0;
    g_func_08027864_return = 0x12345678u;

    func_0803530c(&cpu);

    CHECK("FUN_08027864 llamado exactamente una vez", (uint32_t)g_func_08027864_call_count, 1u);
    CHECK("FUN_08027864 recibe 0x9C4", g_func_08027864_arg_r0, 0x9c4u);
    CHECK("valor de retorno guardado en 0x03001F10", mem_read32(target_addr), 0x12345678u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0803530c pasa el argumento correcto y guarda el retorno igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
