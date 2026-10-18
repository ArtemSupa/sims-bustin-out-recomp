/* Test funcional de generated/func_0802d054.c: una de las 7+1
 * funciones sin nombrar que llama `FUN_08027cac`. Sin dependencias
 * (100% auto-contenida, ningún call). Toca el MISMO struct de estado
 * global (`0x03004280`) y el MISMO "slot" de puntero que instala
 * `FUN_0802ce7c` (`0x03004D20`) ya documentados en `docs/HARDWARE.md`.
 *
 * Lee un índice inicial `r4` de `*(0x03004400)` (byte). Si `r4 > 0x7F`
 * (127), no hace nada más que el paso final. Si no, hace un loop de
 * `r4` hasta `127` inclusive (uno por cada índice): para cada `i`,
 * sobre un array de stride 8 bytes apuntado por `*(0x03004D20)`,
 * limpia los 2 bits bajos del byte en offset `+1` de la entrada `i` y
 * los fija a `2` (`(byte & ~3) | 2`) — tanto en la entrada `i` como en
 * la entrada `i` de un array PARALELO 1024 bytes más adelante
 * (`tabla + 0x400 + i*8`). Al final, siempre escribe `1` en el campo
 * `+0x38` del struct apuntado por `*(0x03004280)`.
 *
 * Se prueba con `r4` inicial en `126` para que el loop haga solo 2
 * vueltas (índices 126 y 127) y el test sea chico pero real.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0802d054(CpuState *cpu);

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
    const uint32_t start_idx_addr = 0x03004400u;
    const uint32_t state_ptr_slot = 0x03004280u;
    const uint32_t table_ptr_slot = 0x03004d20u;
    const uint32_t flags_struct = 0x03006100u;
    const uint32_t table_base = 0x03006000u;

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;

    mem_write8(start_idx_addr, 126u);
    mem_write32(state_ptr_slot, flags_struct);
    mem_write32(table_ptr_slot, table_base);
    mem_write16(flags_struct + 0x38u, 0u);

    const uint32_t entry126 = table_base + 126u * 8u;
    const uint32_t entry127 = table_base + 127u * 8u;
    const uint32_t entry126_par = table_base + 0x400u + 126u * 8u;
    const uint32_t entry127_par = table_base + 0x400u + 127u * 8u;
    mem_write8(entry126 + 1u, 0xFFu);
    mem_write8(entry127 + 1u, 0xFFu);
    mem_write8(entry126_par + 1u, 0xFFu);
    mem_write8(entry127_par + 1u, 0xFFu);

    func_0802d054(&cpu);

    CHECK("entrada 126: byte(+1) = 0xFE ((0xFF & ~3) | 2)", mem_read8(entry126 + 1u), 0xfeu);
    CHECK("entrada 127: byte(+1) = 0xFE", mem_read8(entry127 + 1u), 0xfeu);
    CHECK("entrada paralela 126 (+0x400): byte(+1) = 0xFE", mem_read8(entry126_par + 1u), 0xfeu);
    CHECK("entrada paralela 127 (+0x400): byte(+1) = 0xFE", mem_read8(entry127_par + 1u), 0xfeu);
    CHECK("flags_struct+0x38 = 1", mem_read16(flags_struct + 0x38u), 1u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0802d054 actualiza las entradas del loop y el flag final igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
