/* Test funcional de generated/func_08037f54.c (54 bytes): "formatea"
 * un sector de 16 bytes del buffer de guardado en 0x03005d90 con la
 * plantilla REAL de la ROM en 0x0806a17c (via memcpy real,
 * FUN_08027ab4), calcula un checksum de complemento-a-16-bits sobre
 * las 8 halfwords del bloque (0,2,4,...,14) y lo escribe en el ultimo
 * halfword (offset 0xE) -- patron clasico: la suma de las 8
 * halfwords (incluyendo el complemento recien escrito) da 0 modulo
 * 65536. Termina llamando a la FUN_0803801c real con
 * (startVal=0, count=2, ptr=0x03005d90).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08037f54(CpuState *cpu);

extern int g_0803804c_call_count;
extern uint32_t g_0803804c_arg_r0;
extern uint32_t g_0803804c_arg_r1;
extern uint32_t g_0803804c_arg_r2;
extern int g_0804ccb0_call_count;
extern uint32_t g_0804ccb0_arg_r0_history[];
extern uint32_t g_0804ccb0_arg_r1_history[];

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
    cpu.lr = 0x08037fe0u | 1u;
    cpu.r4 = 0x44444444u;

    const uint32_t buf = 0x03005d90u;
    const uint32_t rom_template = 0x0806a17cu;

    for (uint32_t i = 0; i < 16u; i++) {
        mem_write8(buf + i, 0xFFu);
    }
    mem_write16(0x03005d80u, 0u);
    mem_write16(0x04000004u, 0u);
    g_0803804c_call_count = 0;
    g_0804ccb0_call_count = 0;

    func_08037f54(&cpu);

    for (uint32_t i = 0; i < 14u; i++) {
        char desc[48];
        snprintf(desc, sizeof(desc), "buf byte %u copiado de la plantilla real", i);
        CHECK(desc, mem_read8(buf + i), mem_read8(rom_template + i));
    }

    uint16_t sum = 0;
    for (uint32_t i = 0; i < 8u; i++) {
        sum = (uint16_t)(sum + mem_read16(buf + i * 2u));
    }
    CHECK("suma de las 8 halfwords = 0 (checksum valido)", sum, 0u);

    CHECK("FUN_0803804c (real via FUN_0803801c) se llamo 1 vez", g_0803804c_call_count, 1);
    CHECK("FUN_0803804c arg r0=startVal=0", g_0803804c_arg_r0, 0u);
    CHECK("FUN_0803804c arg r1=count=2", g_0803804c_arg_r1, 2u);
    CHECK("FUN_0803804c arg r2=ptr=buf", g_0803804c_arg_r2, buf);
    CHECK("FUN_0804ccb0 se llamo 2 veces", g_0804ccb0_call_count, 2);
    CHECK("1ra vuelta startVal=0", g_0804ccb0_arg_r0_history[0], 0u);
    CHECK("1ra vuelta ptr=buf", g_0804ccb0_arg_r1_history[0], buf);
    CHECK("2da vuelta startVal=1", g_0804ccb0_arg_r0_history[1], 1u);
    CHECK("2da vuelta ptr=buf+8", g_0804ccb0_arg_r1_history[1], buf + 8u);
    CHECK("r4 restaurado (callee-saved)", cpu.r4, 0x44444444u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x08037fe0u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08037f54 formatea el sector con la plantilla real y escribe un checksum valido, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
