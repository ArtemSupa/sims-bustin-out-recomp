/* Test funcional de generated/func_0801f8ec.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia (la llama con
 * r0=0x0801F9E5, ver test_func_08025c0c.c). Es un "SetCallback":
 * instala o resetea un puntero a funcion en el campo `+0x00` del
 * mismo struct de estado global en IWRAM que usan `main`/
 * `FUN_08027cac`/los handlers de IRQ (apuntado por `0x03004280`,
 * tambien fijo en el literal pool de esta funcion):
 *   - si `r0` (parametro) != 0: instala ese puntero directo en
 *     `struct+0x00`.
 *   - si `r0` == 0: resetea `struct+0x00` al handler "default" de
 *     2 bytes (`FUN_0801fab0`, con el bit de Thumb puesto -- el mismo
 *     handler generico de 7 slots de IRQ sin uso, ver docs/HARDWARE.md
 *     -- sugiere que este campo del struct global SI se usa como
 *     callback real desde algun lado sin identificar todavia).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f8ec(CpuState *cpu);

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
    const uint32_t state_ptr_slot = 0x03004280u;
    const uint32_t struct_addr = 0x03005000u;
    CpuState cpu;

    /* Caso 1: r0 = 0x0801F9E5 (callback real, el que pasa main()) */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(state_ptr_slot, struct_addr);
    mem_write32(struct_addr + 0x0u, 0u);
    cpu.r0 = 0x0801f9e5u;
    func_0801f8ec(&cpu);
    CHECK("r0!=0: instala el callback directo en struct+0x00",
          mem_read32(struct_addr + 0x0u), 0x0801f9e5u);
    CHECK("r0!=0: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 2: r0 = 0 (resetea al handler default) */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    mem_write32(state_ptr_slot, struct_addr);
    mem_write32(struct_addr + 0x0u, 0x0801f9e5u); /* ya tenia un callback puesto */
    cpu.r0 = 0u;
    func_0801f8ec(&cpu);
    CHECK("r0==0: resetea struct+0x00 al handler default (FUN_0801fab0, 0x0801FAB1 con bit Thumb)",
          mem_read32(struct_addr + 0x0u), 0x0801fab1u);
    CHECK("r0==0: sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0801f8ec instala/resetea el callback igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
