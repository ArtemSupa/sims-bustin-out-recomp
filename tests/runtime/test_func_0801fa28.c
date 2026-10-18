/* Test funcional de generated/func_0801fa28.c (manejador de interrupcion
 * VCount, ver docs/HARDWARE.md) + generated/func_0804ccf0.c (su
 * dependencia directa). Confirma:
 *   - lectura de constantes reales del literal pool en ROM
 *     (0x0801fa54/0x58/0x5c), via el mecanismo RAM-como-dereferencia
 *     implicita del lifter
 *   - push/pop multi-paso (mult_addr) funcionando para guardar/restaurar
 *     registros
 *   - el heuristico de BRANCHIND final = "return" (no dispatcher) cuando
 *     la funcion guardo lr en la pila
 *
 * NO prueba la rama que llama a func_0804ccf0 (si el campo "interrupcion
 * pendiente" del struct es distinto de cero): esa funcion es un trampolin
 * "bx r0" genuino cuyo destino depende de contexto real del juego que
 * todavia no se investigo -- se fuerza el campo a 0 para tomar siempre la
 * rama que lo salta, dejando ese caso para cuando haga falta.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801fa28(CpuState *cpu);

#define EWRAM_BASE 0x02000000u
#define IWRAM_BASE 0x03000000u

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
    /* Direcciones reales, leidas del literal pool de la ROM (ver
     * docs/HARDWARE.md / investigacion de la tabla de interrupciones):
     *   0x0801fa54 -> 0x03004280 (puntero a una estructura en IWRAM)
     *   0x0801fa58 -> 0x04000202 (REG_IF)
     *   0x0801fa5c -> 0x03001da0 (otra direccion IWRAM, copia de IE) */
    const uint32_t struct_ptr_slot = 0x03004280u;
    const uint32_t ie_shadow_addr = 0x03001da0u;
    const uint32_t struct_addr = EWRAM_BASE + 0x100;

    mem_write32(struct_ptr_slot, struct_addr);
    mem_write32(struct_addr + 0x8, 0);       /* "interrupcion pendiente" = 0, salta el call */
    mem_write32(struct_addr + 0x28, 100);    /* contador a incrementar */
    mem_write16(ie_shadow_addr, 0x0002);

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = EWRAM_BASE + 0x2000;
    cpu.lr = 0x08010000; /* ARM, bit0=0; no se usa en esta rama */

    func_0801fa28(&cpu);

    CHECK("contador incrementado", mem_read32(struct_addr + 0x28), 101);
    CHECK("IE shadow con bit de VCount seteado (0x4)", mem_read16(ie_shadow_addr), 0x0006);
    CHECK("REG_IF escrito con 0x4 (ack VCount)", mem_read16(0x04000202u), 0x0004);
    CHECK("sp restaurado", cpu.sp, EWRAM_BASE + 0x2000);

    if (g_failures == 0) {
        printf("OK: func_0801fa28 se comporta igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
