/* Test funcional de generated/func_08027d54.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. Toca las MISMAS tres
 * direcciones de los buffers de 24 bytes del bloque de estado global
 * que ya se documentaron para `FUN_08027cac` (ver docs/HARDWARE.md):
 * `0x03004350` (fuente), `0x03004390` y `0x03004370` (los otros dos
 * slots). **Hallazgo real: parece ser la inicializacion que siembra
 * los tres buffers con el MISMO contenido** antes de que
 * `FUN_08027cac` los empiece a rotar cada frame:
 *   1) `*(0x03004350+0) = 0` (limpia el primer word de la fuente)
 *   2) copia 24 bytes de `0x03004350` a `0x03004390`
 *   3) copia esos MISMOS 24 bytes (con el word0 ya en 0) a `0x03004370`
 *   4) llama a `FUN_08026908` (sin investigar, se stubea)
 *   5) lee un byte de `*(0x03005D90+0xB)` y llama a `FUN_08027dc0`
 *      (sin investigar, se stubea) con `r0=0xC` si ese byte es 0, o
 *      `r0=3` si es distinto de 0.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027d54(CpuState *cpu);
extern uint32_t g_08027d54_call_history[];
extern int g_08027d54_call_count;
extern uint32_t g_08027dc0_arg_r0;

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

static void run_case(uint8_t flag_byte, uint32_t expected_arg, const char *label) {
    const uint32_t src = 0x03004350u;
    const uint32_t dest1 = 0x03004390u;
    const uint32_t dest2 = 0x03004370u;
    const uint32_t flags_struct = 0x03005d90u;
    static const uint32_t src_words[6] = {
        0xAAAAAAAAu, 0xBBBBBBBBu, 0xCCCCCCCCu, 0xDDDDDDDDu, 0xEEEEEEEEu, 0xFFFFFFFFu,
    };

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_08027d54_call_count = 0;
    g_08027dc0_arg_r0 = 0xFFFFFFFFu;

    for (int i = 0; i < 6; i++) {
        mem_write32(src + (uint32_t)i * 4u, src_words[i]);
    }
    mem_write8(flags_struct + 0xbu, flag_byte);

    func_08027d54(&cpu);

    char desc[96];
    snprintf(desc, sizeof(desc), "%s: src word0 quedo en 0 (limpiado antes de copiar)", label);
    CHECK(desc, mem_read32(src + 0u), 0u);

    for (int i = 1; i < 6; i++) {
        snprintf(desc, sizeof(desc), "%s: dest1 word%d = src_words[%d]", label, i, i);
        CHECK(desc, mem_read32(dest1 + (uint32_t)i * 4u), src_words[i]);
        snprintf(desc, sizeof(desc), "%s: dest2 word%d = src_words[%d]", label, i, i);
        CHECK(desc, mem_read32(dest2 + (uint32_t)i * 4u), src_words[i]);
    }
    snprintf(desc, sizeof(desc), "%s: dest1 word0 = 0", label);
    CHECK(desc, mem_read32(dest1 + 0u), 0u);
    snprintf(desc, sizeof(desc), "%s: dest2 word0 = 0", label);
    CHECK(desc, mem_read32(dest2 + 0u), 0u);

    snprintf(desc, sizeof(desc), "%s: dos llamadas (FUN_08026908 + FUN_08027dc0)", label);
    CHECK(desc, (uint32_t)g_08027d54_call_count, 2u);
    snprintf(desc, sizeof(desc), "%s: 1ra FUN_08026908", label);
    CHECK(desc, g_08027d54_call_history[0], 0x08026908u);
    snprintf(desc, sizeof(desc), "%s: 2da FUN_08027dc0", label);
    CHECK(desc, g_08027d54_call_history[1], 0x08027dc0u);
    snprintf(desc, sizeof(desc), "%s: FUN_08027dc0 recibe el argumento correcto", label);
    CHECK(desc, g_08027dc0_arg_r0, expected_arg);
    snprintf(desc, sizeof(desc), "%s: sp restaurado", label);
    CHECK(desc, cpu.sp, 0x03007f00u);
}

int main(void) {
    run_case(0, 0xcu, "flag=0");
    run_case(1, 0x3u, "flag!=0");

    if (g_failures == 0) {
        printf("OK: func_08027d54 siembra los tres buffers y llama a sus dependencias igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
