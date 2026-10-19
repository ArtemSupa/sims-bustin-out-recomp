/* Test funcional de generated/func_08037f94.c (74 bytes): valida el
 * sector de guardado en 0x03005d90 -- llama primero a FUN_08037fec
 * (sin investigar, stubeada), despues calcula el MISMO checksum de
 * complemento-a-16-bits que escribe FUN_08037f54 (8 halfwords,
 * 0..14); si la suma no da 0, retorna 0 (invalido) de inmediato. Si
 * da 0, compara 8 bytes del buffer contra la plantilla REAL de la ROM
 * en 0x0806a17c (gotcha "LS" otra vez: limite 7 -> 8 comparaciones);
 * si TODOS coinciden, retorna 1 (valido); si alguno difiere, retorna
 * 0.
 *
 * Estrategia de test: en vez de fabricar un checksum valido a mano,
 * se usa la FUN_08037f54 REAL (ya confirmada) para formatear el mismo
 * buffer primero -- deja un checksum valido Y los primeros bytes
 * iguales a la plantilla por construccion, asi se prueba el camino
 * "valido" sin duplicar aritmetica. Para el camino "invalido" se
 * corrompe un byte despues de formatear.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08037f94(CpuState *cpu);
extern void func_08037f54(CpuState *cpu);

extern int g_08037fec_call_count;
extern uint32_t g_08037fec_arg_r0;
extern uint32_t g_08037fec_arg_r1;
extern uint32_t g_08037fec_arg_r2;
extern int g_0803804c_call_count;
extern int g_0804ccb0_call_count;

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

static void format_buffer(void) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08037fe0u | 1u;
    mem_write16(0x03005d80u, 0u);
    mem_write16(0x04000004u, 0u);
    g_0803804c_call_count = 0;
    g_0804ccb0_call_count = 0;
    func_08037f54(&cpu);
}

int main(void) {
    const uint32_t buf = 0x03005d90u;

    /* Caso 1: buffer recien formateado -> valido (retorna 1) */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08037fc0u | 1u;
        cpu.r4 = 0x44444444u;

        format_buffer();
        g_08037fec_call_count = 0;

        func_08037f94(&cpu);

        CHECK("caso1: FUN_08037fec se llamo 1 vez", g_08037fec_call_count, 1);
        CHECK("caso1: FUN_08037fec arg r0=0", g_08037fec_arg_r0, 0u);
        CHECK("caso1: FUN_08037fec arg r1=2", g_08037fec_arg_r1, 2u);
        CHECK("caso1: FUN_08037fec arg r2=buf", g_08037fec_arg_r2, buf);
        CHECK("caso1: buffer valido -> r0=1", cpu.r0, 1u);
        CHECK("caso1: r4 restaurado", cpu.r4, 0x44444444u);
        CHECK("caso1: pc = lr sin bit de Thumb", cpu.pc, 0x08037fc0u);
        CHECK("caso1: sp restaurado", cpu.sp, 0x03007f00u);
    }

    /* Caso 2: checksum sigue valido (0) pero la firma difiere --
     * compensa +1 en el byte 0 con -1 en el byte 2 (misma suma de
     * halfwords, contenido distinto) para aislar el camino de
     * comparacion de firma del de checksum. */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08037fc0u | 1u;

        format_buffer();
        mem_write8(buf + 0u, (uint8_t)(mem_read8(buf + 0u) + 1u));
        mem_write8(buf + 2u, (uint8_t)(mem_read8(buf + 2u) - 1u));
        g_08037fec_call_count = 0;

        uint16_t sum = 0;
        for (uint32_t i = 0; i < 8u; i++) {
            sum = (uint16_t)(sum + mem_read16(buf + i * 2u));
        }
        CHECK("caso2 setup: checksum sigue en 0 tras la compensacion", sum, 0u);

        func_08037f94(&cpu);

        CHECK("caso2: firma distinta con checksum valido -> r0=0", cpu.r0, 0u);
    }

    /* Caso 3: checksum corrompido (sin tocar la firma) -> invalido */
    {
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        cpu.lr = 0x08037fc0u | 1u;

        format_buffer();
        mem_write16(buf + 0xEu, (uint16_t)(mem_read16(buf + 0xEu) ^ 0x1u));
        g_08037fec_call_count = 0;

        func_08037f94(&cpu);

        CHECK("caso3: checksum corrompido -> r0=0", cpu.r0, 0u);
    }

    if (g_failures == 0) {
        printf("OK: func_08037f94 valida checksum + firma del sector de guardado contra la plantilla real de la ROM, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
