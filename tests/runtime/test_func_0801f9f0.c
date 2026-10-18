/* Test funcional de generated/func_0801f9f0.c: el sub-handler de IRQ de
 * HBlank, identificado por posicion en la tabla real de 0x03004290 +
 * el bit de IE/IF que escribe (0x02 = HBlank segun GBATEK) -- ver
 * docs/HARDWARE.md, "Código copiado a IWRAM en runtime". Mismo patrón
 * que el handler de VCount ya confirmado (`FUN_0801fa28`,
 * test_func_0801fa28.c): usa el mismo puntero de estado en
 * `0x03004280` y la misma dirección de "IE shadow" en `0x03001da0`,
 * pero con su propio offset de "pendiente" (`+0x4`, no `+0x8` como
 * VCount) y su propio contador (`+0x24`, no `+0x28`).
 *
 * NO prueba la rama que llama a `func_0804ccf0` (mismo trampolín
 * `bx r0` que ya aparece en VCount, destino dependiente de contexto
 * real sin investigar todavía) -- se fuerza el campo "pendiente" a 0
 * para tomar siempre la rama que lo salta, igual que en el test de
 * VCount.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f9f0(CpuState *cpu);

#define EWRAM_BASE 0x02000000u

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
    /* Direcciones reales, leidas del literal pool de la ROM:
     *   0x0801fa1c -> 0x03004280 (puntero de estado, el mismo que usa
     *                 main() y FUN_08027cac -- ver docs/HARDWARE.md)
     *   0x0801fa20 -> 0x04000202 (REG_IF)
     *   0x0801fa24 -> 0x03001da0 (IE shadow en IWRAM) */
    const uint32_t struct_ptr_slot = 0x03004280u;
    const uint32_t ie_shadow_addr = 0x03001da0u;
    const uint32_t struct_addr = EWRAM_BASE + 0x100;

    mem_write32(struct_ptr_slot, struct_addr);
    mem_write32(struct_addr + 0x4, 0);     /* "pendiente" de HBlank = 0, salta el call */
    mem_write32(struct_addr + 0x24, 200);  /* contador de HBlank a incrementar */
    mem_write16(ie_shadow_addr, 0x0004);   /* ya tenia el bit de VCount prendido */

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = EWRAM_BASE + 0x2000;
    cpu.lr = 0x08010000;

    func_0801f9f0(&cpu);

    CHECK("contador de HBlank incrementado (struct+0x24)", mem_read32(struct_addr + 0x24), 201);
    CHECK("IE shadow con bit de HBlank seteado (0x02), preservando el de VCount (0x04)",
          mem_read16(ie_shadow_addr), 0x0006);
    CHECK("REG_IF escrito con 0x02 (ack HBlank)", mem_read16(0x04000202u), 0x0002);
    CHECK("sp restaurado", cpu.sp, EWRAM_BASE + 0x2000);

    if (g_failures == 0) {
        printf("OK: func_0801f9f0 (HBlank) se comporta igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
