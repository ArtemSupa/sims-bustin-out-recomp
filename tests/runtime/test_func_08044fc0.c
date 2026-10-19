/* Test funcional de generated/func_08044fc0.c (42 bytes): dado un modo
 * r0:
 *   *(0x030021f8) = (uint8_t)r0           (guarda el modo)
 *   tabla = *(0x08044fe4) = 0x08D7419C    (tabla REAL de la ROM)
 *   buffer = *(tabla + r0*4)              (lookup de puntero por modo,
 *                                          valor REAL de la ROM)
 *   FUN_0801f004(buffer)                  (BeginRead real, confirmada)
 *   si (uint8_t)r0 == 2: *(0x030021f9) = 0x20
 *   si no:                *(0x030021f9) = 0x2c
 * Se usa la tabla y los buffers REALES de la ROM (offsets 0x08044fe4 y
 * 0x08D7419C), no un doble, porque FUN_0801f004 ya esta confirmada
 * como real y sus efectos dependen de *buffer (la longitud) que solo
 * existe en la ROM. r4 es callee-saved.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08044fc0(CpuState *cpu);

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

static void run_case(const char *label, uint32_t mode, uint8_t expected_byte) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08044fa0u | 1u;
    cpu.r4 = 0x44444444u;
    cpu.r0 = mode;

    const uint32_t rom_table = 0x08D7419Cu;
    const uint32_t expected_buffer = mem_read32(rom_table + mode * 4u);
    const uint32_t expected_length = mem_read32(expected_buffer);

    mem_write8(0x030021f9u, 0xFFu);
    mem_write32(0x03001b94u, 0xDEADBEEFu);
    mem_write32(0x03001b98u, 0xDEADBEEFu);
    mem_write32(0x03001b9cu, 0xDEADBEEFu);

    func_08044fc0(&cpu);

    char desc[96];
    snprintf(desc, sizeof(desc), "%s: *(0x030021f8) = modo truncado a byte", label);
    CHECK(desc, mem_read8(0x030021f8u), (uint8_t)mode);
    snprintf(desc, sizeof(desc), "%s: BeginRead actual = buffer real de la tabla", label);
    CHECK(desc, mem_read32(0x03001b94u), expected_buffer);
    snprintf(desc, sizeof(desc), "%s: BeginRead siguiente = buffer+4", label);
    CHECK(desc, mem_read32(0x03001b9cu), expected_buffer + 4u);
    snprintf(desc, sizeof(desc), "%s: BeginRead fin = buffer + *buffer (longitud real)", label);
    CHECK(desc, mem_read32(0x03001b98u), expected_buffer + expected_length);
    snprintf(desc, sizeof(desc), "%s: *(0x030021f9) = 0x%02X segun el modo", label, expected_byte);
    CHECK(desc, mem_read8(0x030021f9u), expected_byte);
    snprintf(desc, sizeof(desc), "%s: r4 restaurado", label);
    CHECK(desc, cpu.r4, 0x44444444u);
    snprintf(desc, sizeof(desc), "%s: pc = lr sin bit de Thumb", label);
    CHECK(desc, cpu.pc, 0x08044fa0u);
}

int main(void) {
    run_case("modo==2", 2u, 0x20u);
    run_case("modo!=2 (0)", 0u, 0x2cu);
    run_case("modo!=2 (1)", 1u, 0x2cu);

    if (g_failures == 0) {
        printf("OK: func_08044fc0 guarda el modo, hace BeginRead sobre la tabla real de la ROM y setea el byte final segun el modo, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
