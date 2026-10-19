/* Test funcional de generated/func_0800d17c.c: las sub-ramas de
 * `flags` (entry+0x18) bit1 (0x2) y bit3 (0x8), hasta ahora sin
 * probar (documentadas como pendientes en docs/HARDWARE.md).
 *
 * **Hallazgo real: bit1 dispara bit3 en la MISMA llamada (OR 0x8 al
 * final de bit1, sin goto), y juntas implementan el algoritmo
 * clasico `ObjAffineSet` del SDK de GBA -- la matriz de rotacion 2x2
 * de un sprite afin, mas la compensacion de centro de rotacion
 * (formula estandar que usa las constantes de pantalla GBA: 240 y
 * 160, confirmadas EXACTAS en los literales `0xF0<<7` y `0xA0<<7`).**
 *
 * **bit1 (si `flags&0x2`):**
 *   1. `entry+0x46 += entry+0x48` (acumulador de fase de 16 bits,
 *      sin truncar explicitamente -- el `mem_write16` trunca).
 *   2. `flags |= 0x8` (dispara bit3 de inmediato).
 *
 * **bit3 (ahora activo, sigue en la MISMA llamada):**
 *   1. `angulo = (entry+0x46) >> 8` (byte, el mismo truco de
 *      extraer el byte alto del acumulador ya visto en
 *      `FUN_0800d4f0`).
 *   2. `radio = (int16_t)(entry+0x3e)`.
 *   3. `PA = entry[0x4e] = Q8mul(cos_q8(angulo), radio)`
 *   4. `PB = entry[0x50] = Q8mul(sin_q8(angulo), radio)`
 *   5. `PC = entry[0x52] = Q8mul(-sin_q8(angulo), radio)` (= -PB)
 *   6. `PD = entry[0x54] = Q8mul(cos_q8(angulo), radio)` (= PA)
 *   7. `V1 = (int16_t)(entry+0x4a)`, `V2 = (int16_t)(entry+0x4c)`
 *      (dos campos extra, significado exacto sin confirmar)
 *   8. `entry[0x58] = (240<<7) - PA*120 - V1*256 - PB*80`
 *   9. `entry[0x5c] = (160<<7) - PC*120 - V2*256 - PD*80`
 *   10. `flags = (flags & ~0x8) | 0x10` (bit3 se auto-limpia, marca
 *       bit4 -- fuera del alcance de `flags&0xF`, no investigado).
 *
 * Multiplicadores (120, 80, 256) y constantes de pantalla (240,160
 * = ancho/alto reales de la pantalla GBA) derivados leyendo CADA
 * instruccion del p-code, no adivinados. Las 6 funciones de
 * trig/vectores usadas ya estan confirmadas por separado
 * (`test_func_08027218.c` y las otras 5).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include "cpu.h"
#include "bus.h"

#define TEST_PI 3.14159265358979323846

extern void func_0800d17c(CpuState *cpu);

#define ARRAY_BASE 0x03002EF8u
#define ENTRY_STRIDE 0x6Cu

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        int32_t a_ = (int32_t)(actual);                                      \
        int32_t e_ = (int32_t)(expected);                                    \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=%d, esperado=%d)\n", desc, a_, e_);   \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void deactivate_other_entries(uint32_t keep_idx) {
    uint32_t i;
    for (i = 0; i < 4; i++) {
        if (i == keep_idx) continue;
        mem_write32(ARRAY_BASE + i * ENTRY_STRIDE + 0x18u, 0u);
    }
}

static int32_t q8_round(int32_t a_q8, int32_t b) {
    /* igual a func_080272d0: trunca hacia cero (division entera de C) */
    return (a_q8 * b) / 256;
}

int main(void) {
    CpuState cpu;
    const uint32_t idx = 0u;
    const uint32_t entry = ARRAY_BASE + idx * ENTRY_STRIDE;
    const int16_t phase0 = 0x0000;
    const int16_t inc = 0x4000; /* 16384: phase0+inc = 0x4000, angulo = 0x40 = 64 (90 grados) */
    const int16_t radio = 100;
    const int16_t V1 = 5;
    const int16_t V2 = 7;

    int32_t cos_q16_64 = (int32_t)(cos(64 * 2.0 * TEST_PI / 256.0) * 65536.0);
    int32_t sin_q16_64 = (int32_t)(sin(64 * 2.0 * TEST_PI / 256.0) * 65536.0);
    int32_t cos_q8_64 = cos_q16_64 >> 8; /* shift aritmetico, igual a func_080272a8/bc */
    int32_t sin_q8_64 = sin_q16_64 >> 8;

    int32_t PA = q8_round(cos_q8_64, radio);
    int32_t PB = q8_round(sin_q8_64, radio);
    int32_t PC = q8_round(-sin_q8_64, radio);
    int32_t PD = q8_round(cos_q8_64, radio);

    int32_t expected_0x58 = (240 << 7) - PA * 120 - (int32_t)V1 * 256 - PB * 80;
    int32_t expected_0x5c = (160 << 7) - PC * 120 - (int32_t)V2 * 256 - PD * 80;

    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    deactivate_other_entries(idx);

    mem_write32(entry + 0x18u, 0x2u); /* solo bit1 */
    mem_write16(entry + 0x46u, (uint16_t)phase0);
    mem_write16(entry + 0x48u, (uint16_t)inc);
    mem_write16(entry + 0x3eu, (uint16_t)radio);
    mem_write16(entry + 0x4au, (uint16_t)V1);
    mem_write16(entry + 0x4cu, (uint16_t)V2);

    func_0800d17c(&cpu);

    CHECK("entry+0x46: acumulador de fase = phase0+inc = 0x4000",
          (uint16_t)mem_read16(entry + 0x46u), (uint16_t)0x4000);
    CHECK("PA (entry+0x4e) = Q8mul(cos_q8(64)=0, radio) = 0", mem_read16(entry + 0x4eu), (uint16_t)PA);
    CHECK("PB (entry+0x50) = Q8mul(sin_q8(64)=256, radio) = 100", mem_read16(entry + 0x50u), (uint16_t)PB);
    CHECK("PC (entry+0x52) = -PB = -100", mem_read16(entry + 0x52u), (uint16_t)PC);
    CHECK("PD (entry+0x54) = PA = 0", mem_read16(entry + 0x54u), (uint16_t)PD);
    CHECK("entry+0x58 = 240<<7 - PA*120 - V1*256 - PB*80",
          mem_read32(entry + 0x58u), (uint32_t)expected_0x58);
    CHECK("entry+0x5c = 160<<7 - PC*120 - V2*256 - PD*80",
          mem_read32(entry + 0x5cu), (uint32_t)expected_0x5c);
    CHECK("flags: bit1 se mantiene, bit3 se autolimpia, bit4 queda puesto (0x2 -> 0x12)",
          mem_read32(entry + 0x18u), 0x12u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: bit1+bit3 de func_0800d17c implementan ObjAffineSet (matriz de rotacion 2x2 + centro de rotacion) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
