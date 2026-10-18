/* Test funcional de generated/func_08000000.c: la UNICA instruccion que
 * hay en la direccion 0x08000000 -- el verdadero primer punto de entrada
 * de toda la ROM (justo el branch que el hardware ejecuta al bootear, ver
 * docs/HARDWARE.md). Es un tail-call incondicional a FUN_080000c0 (el
 * arranque real, ya probado en test_func_080000c0.c); este test solo
 * confirma que la cadena funciona de punta a punta desde la direccion
 * 0x08000000 misma.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08000000(CpuState *cpu);
extern uint32_t g_last_dispatch_target;
extern int g_dispatch_call_count;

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
    g_last_dispatch_target = 0;
    g_dispatch_call_count = 0;

    func_08000000(&cpu);

    /* Mismas verificaciones que test_func_080000c0.c: si el tail-call
     * desde 0x08000000 funciona, el resultado tiene que ser identico. */
    CHECK("modo final = System (0x1F)", cpu.cpsr & 0x1Fu, 0x1Fu);
    CHECK("sp = stack de System/User (0x03007E00)", cpu.sp, 0x03007e00u);
    CHECK("vector de interrupcion instalado en 0x03007FFC",
          mem_read32(0x03007ffcu), 0x08000160u);
    CHECK("dispatch_call llamado exactamente una vez", g_dispatch_call_count, 1);
    CHECK("salta a 0x080000ec (continuación del arranque en Thumb)",
          g_last_dispatch_target, 0x080000ecu);

    if (g_failures == 0) {
        printf("OK: el punto de entrada real de la ROM (0x08000000) funciona de punta a punta\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
