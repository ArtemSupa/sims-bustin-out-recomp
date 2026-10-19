/* Test funcional de generated/func_08046ef0.c (44 bytes): dado
 * (r0=src, r1=count):
 *   *(0x03002250+0x2) halfword = count
 *   espera ocupado (busy-wait) mientras *(0x03002250+0x0) != 0 -- EL
 *   LOOP LEE EL VALOR UNA SOLA VEZ ANTES DE ENTRAR (no hay re-lectura
 *   de memoria dentro del cuerpo visible del loop), asi que en un test
 *   sincronico ESTE CAMPO DEBE ESTAR EN 0 DE ANTEMANO o el loop no
 *   termina nunca -- documentado igual que el patron ya visto en
 *   FUN_0803d850 (depende de un IRQ externo en el hardware real).
 *   FUN_08047084()                         (sin investigar, stub)
 *   memcpy(dest=0x03002304, src=r0, len=r1*16)   (FUN_08027ab4 REAL)
 *   *(0x03002304 - 0xb4) halfword = 1
 *
 * HALLAZGO: `0x03002304 - 0xB4 == 0x03002250`, es decir, el flag que
 * se pone en 1 al final es EL MISMO campo sobre el que se hizo el
 * busy-wait al principio -- confirma que ambos literales (0x8046f1c y
 * 0x8046f20) apuntan a la MISMA cabecera de estructura (offset 0 =
 * flag de ocupado/listo, offset 2 = contador). La funcion espera a que
 * el flag se limpie externamente (IRQ/DMA) y lo vuelve a poner en 1 al
 * terminar la copia.
 *
 * BUG DE TEST (encontrado y corregido): el primer intento preseteaba
 * el flag en 0 para salir del busy-wait y LUEGO volvia a escribir
 * 0xFFFF en "flag_addr" pensando que era una direccion distinta --
 * como es la MISMA direccion, eso deshacia el preset y el test
 * colgaba (timeout real, atrapado por el harness con `timeout`).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08046ef0(CpuState *cpu);

extern int g_08047084_call_count;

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
    cpu.lr = 0x08046fe0u | 1u;
    cpu.r4 = 0x44444444u;
    cpu.r5 = 0x55555555u;
    cpu.r6 = 0x66666666u;

    const uint32_t src = 0x03001200u;
    const uint32_t dest = 0x03002304u;
    const uint32_t flag_addr = dest - 0xB4u;

    for (uint32_t i = 0; i < 32u; i++) {
        mem_write8(src + i, (uint8_t)(0x10u + i));
    }
    mem_write32(dest, 0xFFFFFFFFu);
    mem_write32(dest + 4, 0xFFFFFFFFu);
    mem_write16(0x03002252u, 0xFFFFu);  /* *(0x03002250+2), debe quedar sobreescrito */
    /* flag_addr (dest-0xB4) ES la misma direccion que 0x03002250: la
     * escribimos UNA sola vez, en 0, para satisfacer el busy-wait. */
    mem_write16(flag_addr, 0u);

    g_08047084_call_count = 0;

    cpu.r0 = src;
    cpu.r1 = 2u; /* count -> len = 2*16 = 32 bytes */

    func_08046ef0(&cpu);

    CHECK("*(0x03002250+2) = count", mem_read16(0x03002252u), 2u);
    CHECK("FUN_08047084 se llamo 1 vez", g_08047084_call_count, 1);
    for (uint32_t i = 0; i < 32u; i++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "memcpy byte %u copiado", i);
        CHECK(desc, mem_read8(dest + i), (uint8_t)(0x10u + i));
    }
    CHECK("*(dest - 0xB4) halfword = 1", mem_read16(flag_addr), 1u);
    CHECK("r4 restaurado (callee-saved)", cpu.r4, 0x44444444u);
    CHECK("r5 restaurado (callee-saved)", cpu.r5, 0x55555555u);
    CHECK("r6 restaurado (callee-saved)", cpu.r6, 0x66666666u);
    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x08046fe0u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08046ef0 copia count*16 bytes a 0x03002304 y marca el flag en dest-0xB4, igual que el pcode original (busy-wait preseteado a 0 para que el test termine)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
