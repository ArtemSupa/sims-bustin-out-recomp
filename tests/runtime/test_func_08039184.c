/* Test funcional de generated/func_08039184.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Exactamente el mismo patron
 * que FUN_0800ad04 (mismo argumento 0x2000, mismo callee sin
 * investigar), solo cambia la direccion destino: 0x03005E5C.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08039184(CpuState *cpu);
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
    const uint32_t target_addr = 0x03005e5cu; /* 0x8039198 -> 0x03005E5C */

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_func_08027864_call_count = 0;
    g_func_08027864_arg_r0 = 0;
    g_func_08027864_return = 0x11223344u;

    func_08039184(&cpu);

    CHECK("FUN_08027864 llamado exactamente una vez", (uint32_t)g_func_08027864_call_count, 1u);
    CHECK("FUN_08027864 recibe 0x2000 (0x80<<6)", g_func_08027864_arg_r0, 0x2000u);
    CHECK("valor de retorno guardado en 0x03005E5C", mem_read32(target_addr), 0x11223344u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08039184 pasa el argumento correcto y guarda el retorno igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
