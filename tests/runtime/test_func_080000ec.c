/* Test funcional de generated/func_080000ec.c: el tramo del arranque que
 * copia las dos secciones de datos inicializados de la ROM a RAM (la
 * razon real detras de "código copiado a IWRAM en runtime" que investigó
 * la Fase 1 -- ver docs/HARDWARE.md) y despues salta a `main`.
 *
 * Llama a FUN_08000288 (la rutina tipo memcpy, ya lifteada y probada)
 * dos veces con los parametros reales leidos del literal pool de la ROM:
 *   1) ROM 0x08FDA478 -> IWRAM 0x03000000..0x030015B0 (5552 bytes)
 *   2) ROM 0x08FDBA28 -> EWRAM 0x02000000..0x020027F8 (10232 bytes)
 * y despues llama (via mov lr,pc; bx r1, que el p-code reconoce como
 * CALLIND real) al puntero de `main` en 0x0800012C -> 0x08025C0D.
 *
 * Si `main` "volviera" (no deberia pasar en un juego real, pero el
 * arranque original lo contempla como fail-safe), la ejecucion cae a un
 * "b 0x080000c0" que reinicia todo el arranque -- se traduce como un
 * segundo dispatch_call() encadenado. Por eso este test usa
 * dispatch_record_stub.c (que registra TODOS los destinos, no solo el
 * ultimo) en vez del dispatcher real.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080000ec(CpuState *cpu);
extern uint32_t g_last_dispatch_target;
extern int g_dispatch_call_count;
extern uint32_t g_dispatch_history[];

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

static void check_region_matches_rom(const char *label, uint32_t dest, uint32_t rom_src, uint32_t len) {
    uint32_t mismatches = 0;
    uint32_t first_bad = 0;
    for (uint32_t i = 0; i < len; i++) {
        if (mem_read8(dest + i) != mem_read8(rom_src + i)) {
            if (mismatches == 0) {
                first_bad = i;
            }
            mismatches++;
        }
    }
    if (mismatches != 0) {
        printf("FAIL: %s (%u bytes de %u no coinciden, primero en offset %u)\n",
               label, mismatches, len, first_bad);
        g_failures++;
    }
}

int main(void) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    g_last_dispatch_target = 0;
    g_dispatch_call_count = 0;

    func_080000ec(&cpu);

    check_region_matches_rom("copia ROM->IWRAM (0x08FDA478 -> 0x03000000, 5552 bytes)",
                              0x03000000u, 0x08fda478u, 0x15b0u);
    check_region_matches_rom("copia ROM->EWRAM (0x08FDBA28 -> 0x02000000, 10232 bytes)",
                              0x02000000u, 0x08fdba28u, 0x27f8u);

    CHECK("dispatch_call llamado 2 veces (main + loop-back de func_080000c0)",
          g_dispatch_call_count, 2);
    /* dispatch_call recibe la direccion de instruccion real (bit de Thumb
     * ya limpiado por el "bx" -- ese bit solo selecciona el modo, nunca
     * forma parte del valor de PC), no el puntero crudo del literal pool
     * (0x08025C0D con el bit puesto). */
    CHECK("primer salto: direccion real de main (0x08025C0C)",
          g_dispatch_history[0], 0x08025c0cu);
    CHECK("segundo salto: vuelve a 0x080000ec (loop-back tras func_080000c0)",
          g_dispatch_history[1], 0x080000ecu);

    if (g_failures == 0) {
        printf("OK: func_080000ec copia ROM->IWRAM/EWRAM igual que el hardware real\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
