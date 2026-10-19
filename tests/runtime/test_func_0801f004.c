/* Test funcional de generated/func_0801f004.c (22 bytes): "BeginRead(buffer)"
 * -- arma un iterador sobre un buffer con prefijo de longitud (patron
 * clasico de streams AGB SDK): dado un puntero `buffer` en r0, donde
 * *buffer es la longitud (en bytes) de los datos que siguen:
 *   *(0x03001b94) = buffer               (puntero "actual")
 *   *(0x03001b9c) = buffer + 4           (puntero "siguiente", salta el
 *                                         prefijo de longitud)
 *   *(0x03001b98) = buffer + *buffer     (puntero "fin")
 * Retorna r0 = 0. Sin llamadas.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f004(CpuState *cpu);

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
    cpu.lr = 0x0801f100u | 1u;

    mem_write32(0x03001000u, 0x00000020u); /* longitud del buffer: 32 bytes */
    cpu.r0 = 0x03001000u;

    func_0801f004(&cpu);

    CHECK("puntero actual = buffer", mem_read32(0x03001b94u), 0x03001000u);
    CHECK("puntero siguiente = buffer+4", mem_read32(0x03001b9cu), 0x03001004u);
    CHECK("puntero fin = buffer + *buffer", mem_read32(0x03001b98u), 0x03001020u);
    CHECK("r0 retorna 0", cpu.r0, 0u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x0801f100u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0801f004 arma el iterador BeginRead(buffer), igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
