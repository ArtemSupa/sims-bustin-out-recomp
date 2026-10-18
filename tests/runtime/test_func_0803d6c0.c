/* Test funcional de generated/func_0803d6c0.c: la secuencia de "reset"
 * del link de GameCube, llamada desde algun lugar de main()/IRQ cuando
 * el bit5 (0x20) del flags compartido en 0x03004310 esta puesto.
 * **Hallazgo real:** si ese bit NO esta puesto, la funcion no hace nada
 * (retorna de inmediato). Si esta puesto, llama a FUN_0803d850 (328
 * bytes, sin investigar) y usa SOLO el byte bajo de su retorno:
 *   - si byte_bajo != 1: rama "link no activo", que llama a
 *     FUN_0803a41c con un argumento (r2) leido de un slot de stack
 *     (sp+4) que el caller nunca inicializa en este camino -- demasiado
 *     ambiguo para testear sin mas investigacion, se deja sin probar.
 *   - si byte_bajo == 1 (el camino que SI se prueba aqui): ejecuta la
 *     secuencia de reset real:
 *       - 0x03004310 &= ~0x20   (limpia el bit5 que disparo todo esto)
 *       - 0x03007334 &= ~0x4    (bit2 de otro word de estado, "addrB")
 *       - 0x03002CB0 = 0xFFFFFFFF
 *       - REG_SIOCNT (0x04000128) bit2: si esta LIMPIO, tambien se
 *         limpia el bit6 (0x40) de REG_IE (0x04000200) antes de lo
 *         siguiente; si esta PUESTO, ese paso se saltea (polaridad
 *         confirmada leyendo el pcode con cuidado, el primer intento
 *         asumio la polaridad opuesta).
 *       - REG_IE &= ~0x80 (bit7), esto SIEMPRE se hace, sin condicion.
 *       - REG_SIODATA8 (0x0400012A) = 0xFFFF
 *       - 0x03002CB4 (addrC+4) = 0x00
 *       - 0x03002CB5 (addrC+5) = 0xFF
 *     y NO llama a FUN_0803a41c en este camino.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803d6c0(CpuState *cpu);

extern int g_0803d850_call_count;
extern uint32_t g_0803d850_return;
extern int g_0803a41c_unexpected_calls;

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
    g_0803d850_call_count = 0;
    g_0803a41c_unexpected_calls = 0;
    g_0803d850_return = 0x101u; /* byte bajo == 1, resto ignorado */

    mem_write32(0x03004310u, 0x20u);
    mem_write32(0x03007334u, 0x07u);
    mem_write32(0x03002CB0u, 0u);
    mem_write16(0x04000128u, 0x00u); /* SIOCNT: bit2 limpio -> tambien limpia bit6 de IE */
    mem_write16(0x04000200u, 0xC0u); /* IE: bit6 (0x40) y bit7 (0x80) puestos */
    mem_write16(0x0400012Au, 0u);

    func_0803d6c0(&cpu);

    CHECK("FUN_0803d850 llamado una vez", (uint32_t)g_0803d850_call_count, 1u);
    CHECK("FUN_0803a41c NO llamado en el camino de link activo",
          (uint32_t)g_0803a41c_unexpected_calls, 0u);
    CHECK("0x03004310: bit5 limpiado", mem_read32(0x03004310u), 0u);
    CHECK("0x03007334: bit2 limpiado", mem_read32(0x03007334u), 0x03u);
    CHECK("0x03002CB0 = 0xFFFFFFFF", mem_read32(0x03002CB0u), 0xFFFFFFFFu);
    CHECK("REG_IE: bit6 limpiado (SIOCNT bit2 estaba limpio) y bit7 siempre limpiado",
          mem_read16(0x04000200u), 0x00u);
    CHECK("REG_SIODATA8 = 0xFFFF", mem_read16(0x0400012Au), 0xFFFFu);
    CHECK("0x03002CB4 = 0x00", mem_read8(0x03002CB4u), 0x00u);
    CHECK("0x03002CB5 = 0xFF", mem_read8(0x03002CB5u), 0xFFu);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 2: SIOCNT bit2 PUESTO -> el paso de limpiar bit6 de IE se
     * saltea; solo se limpia bit7. */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_0803d850_call_count = 0;
    g_0803a41c_unexpected_calls = 0;
    g_0803d850_return = 1u;

    mem_write32(0x03004310u, 0x20u);
    mem_write32(0x03007334u, 0x04u);
    mem_write32(0x03002CB0u, 0u);
    mem_write16(0x04000128u, 0x04u); /* SIOCNT: bit2 puesto -> salta el paso del bit6 */
    mem_write16(0x04000200u, 0xC0u);
    mem_write16(0x0400012Au, 0u);

    func_0803d6c0(&cpu);

    CHECK("caso2: REG_IE: bit6 NO limpiado (SIOCNT bit2 puesto), bit7 si limpiado",
          mem_read16(0x04000200u), 0x40u);
    CHECK("caso2: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 3: bit5 de 0x03004310 NO puesto -> no hace nada. */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_0803d850_call_count = 0;
    g_0803a41c_unexpected_calls = 0;

    mem_write32(0x03004310u, 0u);
    mem_write32(0x03007334u, 0x1234u);
    mem_write32(0x03002CB0u, 0x1234u);
    mem_write16(0x04000200u, 0xC0u);

    func_0803d6c0(&cpu);

    CHECK("caso3: FUN_0803d850 NO llamado (bit5 no estaba puesto)",
          (uint32_t)g_0803d850_call_count, 0u);
    CHECK("caso3: 0x03007334 sin cambios", mem_read32(0x03007334u), 0x1234u);
    CHECK("caso3: 0x03002CB0 sin cambios", mem_read32(0x03002CB0u), 0x1234u);
    CHECK("caso3: REG_IE sin cambios", mem_read16(0x04000200u), 0xC0u);
    CHECK("caso3: sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0803d6c0 ejecuta la secuencia de reset del link de GameCube igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
