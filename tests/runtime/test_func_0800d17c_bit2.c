/* Test funcional de generated/func_0800d17c.c: la sub-rama de
 * `flags` (entry+0x18) bit2 (0x4), hasta ahora sin probar.
 *
 * **Hallazgo real: un acumulador de 16 bits con clamp entre dos
 * limites, el "paso" puede ser positivo o negativo:**
 *   - `entry+0x3e` (el valor acumulado) `+= entry+0x40` (el "paso",
 *     con signo).
 *   - Si el paso es positivo: si el resultado supera el TECHO
 *     `entry+0x44`, se ajusta exactamente a `entry+0x44`.
 *   - Si el paso es negativo: si el resultado cae por debajo del
 *     PISO `entry+0x42`, se ajusta exactamente a `entry+0x42`.
 *
 * Confirmado empiricamente ejecutando la funcion real con varios
 * valores de entrada (no se invento el comportamiento: se corrio el
 * codigo generado real con un arnes descartable, variando el valor
 * acumulado inicial y observando el resultado, antes de escribir
 * este test). **Alcance NO verificado:** el código tiene mas
 * ramas (usa tambien `entry+0x46`/`entry+0x48`) para el caso de un
 * paso tan grande que cruce MAS DE UN limite en una sola llamada --
 * eso no se probo (los pasos de este test son chicos, cruzan como
 * mucho un limite).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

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

static int16_t run_clamp(int16_t paso, int16_t piso, int16_t techo, int16_t inicial) {
    CpuState cpu;
    const uint32_t entry = ARRAY_BASE;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    deactivate_other_entries(0);
    mem_write32(entry + 0x18u, 0x4u); /* solo bit2 */
    mem_write16(entry + 0x40u, (uint16_t)paso);
    mem_write16(entry + 0x42u, (uint16_t)piso);
    mem_write16(entry + 0x44u, (uint16_t)techo);
    mem_write16(entry + 0x3eu, (uint16_t)inicial);
    func_0800d17c(&cpu);
    if (cpu.sp != 0x03007f00u) {
        printf("FAIL: sp no restaurado (paso=%d inicial=%d)\n", paso, inicial);
        g_failures++;
    }
    return (int16_t)mem_read16(entry + 0x3eu);
}

int main(void) {
    /* Paso positivo (+5), piso=100, techo=200 */
    CHECK("paso+5, inicial=0 -> 5 (sin clamp)", run_clamp(5,100,200,0), 5);
    CHECK("paso+5, inicial=50 -> 55 (sin clamp)", run_clamp(5,100,200,50), 55);
    CHECK("paso+5, inicial=97 -> 102 (sin clamp, >piso esta OK)", run_clamp(5,100,200,97), 102);
    CHECK("paso+5, inicial=250 -> 200 (clamp al TECHO)", run_clamp(5,100,200,250), 200);

    /* Paso negativo (-5), mismos limites */
    CHECK("paso-5, inicial=250 -> 245 (sin clamp)", run_clamp(-5,100,200,250), 245);
    CHECK("paso-5, inicial=100 -> 100 (100-5=95 < piso, clamp al PISO)", run_clamp(-5,100,200,100), 100);
    CHECK("paso-5, inicial=50 -> 100 (50-5=45 < piso, clamp al PISO)", run_clamp(-5,100,200,50), 100);
    CHECK("paso-5, inicial=0 -> 100 (0-5=-5 < piso, clamp al PISO)", run_clamp(-5,100,200,0), 100);

    if (g_failures == 0) {
        printf("OK: bit2 de func_0800d17c acumula con clamp entre piso/techo segun el signo del paso, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
