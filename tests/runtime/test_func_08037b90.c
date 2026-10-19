/* Test funcional de generated/func_08037b90.c (114 bytes): recorre 4
 * slots (indice 0..3, gotcha "LS" limite 3 -> 4 vueltas) del buffer
 * de guardado (0x03005d90):
 *   - llama FUN_08037e9c(indice) [retorno ignorado] y
 *     FUN_08037e6c(indice) [retorno leido pero -- HALLAZGO REAL --
 *     nunca afecta el control de flujo: el "loop interno" que lo
 *     consulta arranca su contador en 0, asi que jamas itera de
 *     verdad y siempre cae al mismo lugar sin importar el valor]
 *   - lee el byte flag en 0x03005d90+0xB4+indice
 *   - si flag != 0: escribe un "staging" fijo (*(0x03005d90+0xBC) =
 *     *(0x03005d90+0x10), *(0x03005d90+0xC0) = 0) y llama a
 *     FUN_0801bb68(direccion = 0x03005da4 + indice*40)
 *   - si flag == 0: memset(direccion, 0, 40) via la FUN_08027a48 real
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08037b90(CpuState *cpu);

extern int g_08037e9c_call_count;
extern uint32_t g_08037e9c_arg_history[];
extern int g_08037e6c_call_count;
extern uint32_t g_08037e6c_arg_history[];
extern uint32_t g_08037e6c_return_value;
extern int g_0801bb68_call_count;
extern uint32_t g_0801bb68_arg_history[];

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
    cpu.lr = 0x08037c10u | 1u;

    const uint32_t save_base = 0x03005d90u;
    const uint32_t slots_base = 0x03005da4u;
    const uint32_t flags_base = save_base + 0xB4u; /* 0x03005e44 */
    const uint32_t staging_src = save_base + 0x10u;
    const uint32_t staging_dst = save_base + 0xBCu;
    const uint32_t staging_dst2 = save_base + 0xC0u;

    /* slot0: flag=0 (memset); slot1: flag=5 (procesar); slot2: flag=0
     * (memset); slot3: flag=0xFF (procesar) */
    mem_write8(flags_base + 0u, 0x00u);
    mem_write8(flags_base + 1u, 0x05u);
    mem_write8(flags_base + 2u, 0x00u);
    mem_write8(flags_base + 3u, 0xFFu);
    mem_write32(staging_src, 0xCAFEBABEu);
    mem_write32(staging_dst, 0x11111111u);
    mem_write32(staging_dst2, 0x22222222u);
    for (uint32_t i = 0; i < 4u; i++) {
        for (uint32_t b = 0; b < 40u; b++) {
            mem_write8(slots_base + i * 40u + b, 0xAAu);
        }
    }

    g_08037e9c_call_count = 0;
    g_08037e6c_call_count = 0;
    g_08037e6c_return_value = 0x7Fu; /* no deberia importar */
    g_0801bb68_call_count = 0;

    func_08037b90(&cpu);

    CHECK("FUN_08037e9c se llamo 4 veces", g_08037e9c_call_count, 4);
    for (uint32_t i = 0; i < 4u; i++) {
        char desc[48];
        snprintf(desc, sizeof(desc), "FUN_08037e9c vuelta %u arg=indice", i);
        CHECK(desc, g_08037e9c_arg_history[i], i);
    }
    CHECK("FUN_08037e6c se llamo 4 veces", g_08037e6c_call_count, 4);
    for (uint32_t i = 0; i < 4u; i++) {
        char desc[48];
        snprintf(desc, sizeof(desc), "FUN_08037e6c vuelta %u arg=indice", i);
        CHECK(desc, g_08037e6c_arg_history[i], i);
    }

    CHECK("slot0 (flag=0): memset aplicado (byte0=0)",
          mem_read8(slots_base + 0u * 40u), 0u);
    CHECK("slot2 (flag=0): memset aplicado (byte0=0)",
          mem_read8(slots_base + 2u * 40u), 0u);

    CHECK("FUN_0801bb68 se llamo 2 veces (slots 1 y 3)", g_0801bb68_call_count, 2);
    CHECK("1ra llamada: direccion de slot1", g_0801bb68_arg_history[0], slots_base + 1u * 40u);
    CHECK("2da llamada: direccion de slot3", g_0801bb68_arg_history[1], slots_base + 3u * 40u);
    CHECK("slot1 NO fue tocado por memset (sigue 0xAA)",
          mem_read8(slots_base + 1u * 40u), 0xAAu);
    CHECK("slot3 NO fue tocado por memset (sigue 0xAA)",
          mem_read8(slots_base + 3u * 40u), 0xAAu);

    CHECK("staging dest = staging src (ultima vez que corrio, slot3)",
          mem_read32(staging_dst), 0xCAFEBABEu);
    CHECK("staging dest2 = 0", mem_read32(staging_dst2), 0u);

    CHECK("pc = lr sin bit de Thumb", cpu.pc, 0x08037c10u);
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08037b90 recorre los 4 slots del buffer de guardado, procesando o limpiando cada uno segun su flag, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
