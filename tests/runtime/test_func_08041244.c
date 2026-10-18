/* Test funcional de generated/func_08041244.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia (ver docs/HARDWARE.md). Escribe
 * el byte 8 en el offset +4 de una direccion fija de IWRAM
 * (0x03007360, leida del literal pool) y despues llama a
 * `FUN_08041258` (62 bytes, sin investigar -- se stubea para aislar
 * solo la logica de esta funcion, ver tests/runtime/
 * stub_func_08041258.c).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08041244(CpuState *cpu);
extern int g_func_08041258_call_count;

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
    /* 0x8041254 -> 0x03007360 (direccion real del literal pool) */
    const uint32_t target_addr = 0x03007360u;

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_func_08041258_call_count = 0;

    func_08041244(&cpu);

    CHECK("byte 0x08 escrito en 0x03007360+4", mem_read8(target_addr + 4u), 0x08u);
    CHECK("FUN_08041258 llamado exactamente una vez", (uint32_t)g_func_08041258_call_count, 1u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08041244 escribe el byte correcto y llama a FUN_08041258 igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
