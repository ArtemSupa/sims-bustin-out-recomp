/* Test funcional de generated/func_0802ce7c.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Instala dos PUNTEROS (no copia
 * valores -- los dos literales leidos del literal pool son direcciones
 * que se guardan tal cual, sin dereferenciar) en dos "slots" fijos de
 * IWRAM, con dos llamadas en el medio a funciones sin investigar
 * todavia (`FUN_0802d0b8`, 98 bytes, toca `REG_DMA3SAD` -- ver
 * docs/HARDWARE.md; `FUN_0802d130`, 28 bytes) -- se stubean (ver
 * tests/runtime/stub_func_0802ce7c_deps.c) para aislar la logica
 * propia de esta funcion:
 *   1) *(0x03004D20) = 0x03004520 (guarda el puntero, no un valor)
 *   2) llama a FUN_0802d0b8
 *   3) llama a FUN_0802d130
 *   4) *(0x03004510) = 0x03004D60 (idem)
 *
 * Bug real de TEST encontrado y corregido: la primera version asumia
 * que estos literales eran VALORES a copiar desde las direcciones que
 * apuntan (como si fuera `*(0x03004D20) = *(0x03004520)`), pero el
 * p-code no dereferencia nada -- el literal YA ES el dato que se
 * escribe. Se confirmo leyendo el .c generado linea por linea antes de
 * "corregir" nada.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0802ce7c(CpuState *cpu);
extern uint32_t g_0802ce7c_call_history[];
extern int g_0802ce7c_call_count;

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
    cpu.sp = 0x03007f00u;
    g_0802ce7c_call_count = 0;

    mem_write32(0x03004d20u, 0u);
    mem_write32(0x03004510u, 0u);

    func_0802ce7c(&cpu);

    CHECK("instala el puntero 0x03004520 en 0x03004D20", mem_read32(0x03004d20u), 0x03004520u);
    CHECK("dos llamadas exactas", (uint32_t)g_0802ce7c_call_count, 2u);
    CHECK("1ra: FUN_0802d0b8", g_0802ce7c_call_history[0], 0x0802d0b8u);
    CHECK("2da: FUN_0802d130", g_0802ce7c_call_history[1], 0x0802d130u);
    CHECK("instala el puntero 0x03004D60 en 0x03004510", mem_read32(0x03004510u), 0x03004d60u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0802ce7c hace las dos copias y llama a sus dependencias igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
