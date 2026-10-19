/* Test funcional del controlador de interrupciones real (src/runtime/
 * irq.c, segundo subsistema de la Fase 4: "IRQ y VBlank"). Ejercita la
 * cadena REAL completa, por el bus REAL: irq_raise() -> irq_service()
 * -> func_03001ba0 (_user_irq_handler, ya lifteada y probada en Fase 3)
 * -> dispatch_call() real -> func_0801fa28 (la VCount, ya lifteada y
 * probada) -- mismo escenario que tests/runtime/test_func_03001ba0.c,
 * pero ahora a traves de irq.c y el bus real (src/runtime/bus.c), no el
 * doble de prueba ni una llamada directa a func_03001ba0.
 *
 * Por que VCount y no VBlank: el handler real de VBlank (FUN_0801f680,
 * 342 bytes) resulto ser una funcion grande de logica de juego (gestion
 * de "sims" + sonido + varias llamadas a 8 subsistemas sin investigar),
 * no un simple handler de hardware -- decodificarla queda
 * explicitamente diferida (ver docs/DECISIONS.md y docs/HARDWARE.md).
 * El camino de VCount ya tiene test real de punta a punta desde la Fase
 * 3 y alcanza para probar el CONTROLADOR de interrupciones en si (que es
 * el alcance de esta tarea) sin bloquearse en esa investigacion aparte.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "irq.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

#define EWRAM_BASE 0x02000000u

/* Mismas direcciones reales que test_func_03001ba0.c (ver ese archivo
 * para el detalle de la evidencia). */
#define TABLE_PTR_SLOT   0x03001ce4u
#define REAL_TABLE_BASE  0x03004290u
#define VCOUNT_SLOT_OFF  0x08u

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

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);

    /* Sin IME, sin IE: nada pendiente todavia. */
    check_true("irq_pending() falso sin nada configurado", !irq_pending());

    /* irq_raise() marca IF SIN importar IE/IME (igual que el hardware:
     * el periferico siempre deja su bit pendiente, es la CPU la que
     * decide si lo atiende). */
    irq_raise(IRQ_VCOUNT);
    CHECK("irq_raise(VCOUNT) marco IF", mem_read16(REG_IF), IRQ_VCOUNT);
    check_true("irq_pending() sigue falso (IME/IE en 0)", !irq_pending());

    /* Habilitar IME + IE(VCount) -- ahi si queda pendiente. */
    mem_write16(REG_IME, 1u);
    mem_write16(REG_IE, IRQ_VCOUNT);
    check_true("irq_pending() verdadero con IME+IE+IF", irq_pending());

    /* Setup real para que _user_irq_handler despache a la VCount real
     * (func_0801fa28) -- mismo escenario que test_func_03001ba0.c. */
    mem_write32(TABLE_PTR_SLOT, REAL_TABLE_BASE);
    mem_write32(REAL_TABLE_BASE + VCOUNT_SLOT_OFF, 0x0801fa29u);
    const uint32_t struct_ptr_slot = 0x03004280u;
    const uint32_t ie_shadow_addr = 0x03001da0u;
    const uint32_t struct_addr = EWRAM_BASE + 0x100;
    mem_write32(struct_ptr_slot, struct_addr);
    mem_write32(struct_addr + 0x8, 0);
    mem_write32(struct_addr + 0x28, 100);
    mem_write16(ie_shadow_addr, 0x0002);

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = EWRAM_BASE + 0x3000;

    irq_service(&cpu);

    /* Si la cadena real completa corrio, los efectos de func_0801fa28
     * tienen que verse (mismo assert que test_func_03001ba0.c). */
    CHECK("irq_service() disparo la cadena real: contador de VCount incrementado",
          mem_read32(struct_addr + 0x28), 101);

    /* IF debe quedar ACKEADO de verdad esta vez (write-1-clear real del
     * bus, a diferencia del doble de prueba que usa test_func_03001ba0.c) */
    CHECK("IF quedo en 0 tras el ack real (write-1-clear)", mem_read16(REG_IF), 0u);
    check_true("irq_pending() vuelve a falso despues del ack", !irq_pending());

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: controlador de IRQ real -- irq_raise()/irq_pending()/"
               "irq_service() disparan la cadena real _user_irq_handler -> "
               "dispatch_call -> VCount, con ack real de IF (write-1-clear) "
               "en el bus\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
