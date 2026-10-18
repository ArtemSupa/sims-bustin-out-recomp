/* Test funcional de generated/func_0801fa88.c: el sub-handler de IRQ
 * combinado de Timer3|Serial, identificado por posicion en la tabla
 * real de 0x03004290 + el bit de IE/IF que escribe (0x40 = Timer3
 * segun GBATEK) -- ver docs/HARDWARE.md. Mismo patrón simple que
 * Timer0: sin rama condicional ni llamada a otra función.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801fa88(CpuState *cpu);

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
    /* Direcciones reales del literal pool:
     *   0x0801faa4 -> 0x03004280 (puntero de estado compartido)
     *   0x0801faa8 -> 0x04000202 (REG_IF)
     *   0x0801faac -> 0x03001da0 (IE shadow en IWRAM) */
    const uint32_t struct_ptr_slot = 0x03004280u;
    const uint32_t ie_shadow_addr = 0x03001da0u;
    const uint32_t struct_addr = EWRAM_BASE + 0x100;

    mem_write32(struct_ptr_slot, struct_addr);
    mem_write32(struct_addr + 0x18, 9); /* contador de Timer3|Serial a incrementar */
    mem_write16(ie_shadow_addr, 0x000Eu); /* VCount+HBlank+Timer0 ya prendidos */

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));

    func_0801fa88(&cpu);

    CHECK("contador de Timer3|Serial incrementado (struct+0x18)", mem_read32(struct_addr + 0x18), 10);
    CHECK("IE shadow con bit de Timer3 seteado (0x40), preservando el resto (0x0E)",
          mem_read16(ie_shadow_addr), 0x004Eu);
    CHECK("REG_IF escrito con 0x40 (ack Timer3|Serial)", mem_read16(0x04000202u), 0x0040u);

    if (g_failures == 0) {
        printf("OK: func_0801fa88 (Timer3|Serial) se comporta igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
