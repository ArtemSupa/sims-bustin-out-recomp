/* Test funcional de generated/func_080000c0.c: el arranque real de la
 * ROM (justo despues del header de 0xC0 bytes, adonde salta la unica
 * instruccion en 0x08000000). Configura los stack pointers de modo
 * IRQ y System/User, instala el vector de interrupcion inicial en
 * IWRAM 0x03007FFC (la MISMA direccion que usa la convencion de la BIOS
 * investigada en Fase 1 -- ver docs/HARDWARE.md), y salta a 0x080000ec
 * para continuar el arranque en Thumb.
 *
 * 0x080000ec no es una funcion catalogada en symbols/functions.csv
 * (probablemente sigue inline sin limite propio) -- este test usa
 * dispatch_record_stub.c en vez del dispatcher real, para verificar que
 * FUN_080000c0 intenta saltar a la direccion correcta sin necesitar que
 * ese destino ya este lifteado.
 *
 * Los valores de stack pointers y la direccion del vector de
 * interrupcion se leen de un literal pool en ROM (0x0800010c, 0x08000108,
 * 0x08000110) -- son constantes reales de la ROM, el doble de prueba ya
 * las sirve correctamente sin necesitar setup.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_080000c0(CpuState *cpu);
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
    /* Valores reales del literal pool en ROM (confirmados leyendo
     * rom/baserom.gba directo):
     *   0x0800010c -> 0x03007FA0 (stack de modo IRQ)
     *   0x08000108 -> 0x03007E00 (stack de modo System/User)
     *   0x08000110 -> 0x03007FFC (direccion del vector de interrupcion,
     *                 la misma convencion de la BIOS que ya investigamos
     *                 en Fase 1) */
    const uint32_t irq_vector_slot = 0x03007ffcu;

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    g_last_dispatch_target = 0;
    g_dispatch_call_count = 0;

    func_080000c0(&cpu);

    CHECK("modo final = System (0x1F)", cpu.cpsr & 0x1Fu, 0x1Fu);
    CHECK("sp = stack de System/User (0x03007E00)", cpu.sp, 0x03007e00u);
    CHECK("vector de interrupcion instalado en 0x03007FFC",
          mem_read32(irq_vector_slot), 0x08000160u);
    CHECK("dispatch_call llamado exactamente una vez", g_dispatch_call_count, 1);
    CHECK("salta a 0x080000ec (continuación del arranque en Thumb)",
          g_last_dispatch_target, 0x080000ecu);

    if (g_failures == 0) {
        printf("OK: func_080000c0 configura el arranque igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
