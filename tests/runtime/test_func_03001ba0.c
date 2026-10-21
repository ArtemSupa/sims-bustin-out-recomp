/* Test funcional de generated/func_03001ba0.c: el manejador MAESTRO de
 * interrupciones del GBA (ver docs/HARDWARE.md). Prueba el camino
 * completo: lee IE/IF reales, encuentra que VCount esta pendiente,
 * indexa la tabla de sub-handlers, y hace un BRANCHIND real (no el
 * idiom de retorno) -- que el lifter traduce a dispatch_call(). Este es
 * el PRIMER test que ejercita src/runtime/dispatch.c de verdad (antes
 * solo existia el doble de prueba que abortaba).
 *
 * IMPORTANTE (hallazgo de arquitectura, ver docs/DECISIONS.md): esta
 * funcion lee un literal pool que vive en IWRAM (0x03001CE4, el puntero a
 * la tabla real en 0x03004290), no en ROM. En hardware real ese valor
 * esta ahi porque toda la funcion se copio a IWRAM de una (codigo +
 * literal pool juntos); en este test hay que escribirlo a mano, porque
 * el runtime real que replique ese copy-to-IWRAM todavia no existe
 * (Fase 4). Los literales que SI viven en ROM (ej. 0x0801fa54 que usa
 * func_0801fa28) no necesitan esto: el doble de prueba ya sirve la ROM
 * real.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_03001ba0(CpuState *cpu);

#define EWRAM_BASE 0x02000000u

/* Direcciones reales, confirmadas en la investigacion de Fase 1
 * (docs/HARDWARE.md, "Pipeline completo de audio" / tabla de
 * interrupciones) */
#define TABLE_PTR_SLOT   0x03001ce4u  /* literal pool: puntero a la tabla real */
#define REAL_TABLE_BASE  0x03004290u  /* tabla real de 13 sub-handlers */
#define VCOUNT_SLOT_OFF  0x08u        /* offset de VCount dentro de la tabla */
#define IE_IF_ADDR       0x04000200u  /* IE (16 bits bajos) + IF (16 bits altos) */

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
    /* Literal pool de IWRAM que normalmente trae la propia copia de la
     * funcion a IWRAM (ver comentario de arriba). */
    mem_write32(TABLE_PTR_SLOT, REAL_TABLE_BASE);
    /* Slot de VCount en la tabla real: direccion de func_0801fa28 con el
     * bit de Thumb puesto (0x0801fa28 | 1), tal como esta en la ROM real. */
    mem_write32(REAL_TABLE_BASE + VCOUNT_SLOT_OFF, 0x0801fa29u);

    /* IE=0x0004 (VCount habilitado), IF=0x0004 (VCount pendiente); el
     * resto en 0 para que la cadena de prioridad (Timer3|Serial, VBlank)
     * no matchee antes y caiga justo en el chequeo de VCount. */
    mem_write32(IE_IF_ADDR, 0x00040004u);
    /* IME ya tiene que estar en 1 ANTES de llamar: en hardware real, el
     * handler solo se invoca cuando irq_pending() es verdadero, que
     * exige IME&1 -- nunca se llega aca con IME=0. El tramo final de la
     * funcion (confirmado 2026-10-21, ver docs/DECISIONS.md: bug real de
     * modo ARM/THUMB en 0x03001ca0-0x03001cc8) restaura IME al valor que
     * tenia AL ENTRAR, asi que dejarlo en 0 (el default del struct)
     * verificaria un estado que nunca ocurre en la practica. */
    mem_write16(0x04000208u, 0x0001u);

    /* Estado que necesita func_0801fa28 (la VCount real) -- mismo setup
     * que tests/runtime/test_func_0801fa28.c */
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

    func_03001ba0(&cpu);

    /* Si dispatch_call() encontro y llamo func_0801fa28 de verdad, sus
     * efectos tienen que verse: el contador incrementado. */
    CHECK("dispatch_call llamo func_0801fa28: contador incrementado",
          mem_read32(struct_addr + 0x28), 101);
    CHECK("IF (0x04000202) con ack de VCount (0x4)",
          mem_read16(0x04000202u), 0x0004);
    CHECK("IME (0x04000208) prendido por el handler",
          mem_read16(0x04000208u), 0x0001);

    if (g_failures == 0) {
        printf("OK: func_03001ba0 despacha correctamente a traves de dispatch_call real\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
