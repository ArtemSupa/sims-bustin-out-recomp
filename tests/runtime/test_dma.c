/* Test funcional del motor de DMA real (src/runtime/dma.c, tercer
 * subsistema de la Fase 4). Dos partes:
 *
 * 1. Un escenario sintetico de bajo nivel (sin funciones lifteadas):
 *    arma un DMA0 a mano (incremento en ambos extremos, 32 bits, sin
 *    repeat, con IRQ habilitada) y confirma la transferencia real byte
 *    a byte + el auto-clear del enable + el IRQ levantada.
 * 2. Reusa FUN_0803513c ("ClearGpuMemory" de VRAM, ya lifteada y
 *    confirmada en Fase 3 -- ver tests/runtime/test_func_0803513c.c)
 *    para demostrar la cadena REAL: la función arma DMA3SAD/DAD/CNT con
 *    el truco de "fuente fija" (ya verificado exacto contra datos reales
 *    del juego: 0x8100C000 = enable+fuente fija+16 bits+0xC000
 *    halfwords=96KB), y ahora que el motor de DMA existe, el efecto de
 *    verdad se ve: TODA la VRAM queda en cero.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "dma.h"
#include "irq.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

extern void func_0803513c(CpuState *cpu);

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

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);

    /* --- Parte 1: DMA0 sintetico, 4 words de 32 bits, incremento en
     * ambos extremos, IRQ habilitada, sin repeat. --- */
    const uint32_t src = 0x02000000u;
    const uint32_t dst = 0x02001000u;
    mem_write32(src + 0x0, 0x11111111u);
    mem_write32(src + 0x4, 0x22222222u);
    mem_write32(src + 0x8, 0x33333333u);
    mem_write32(src + 0xC, 0x44444444u);
    /* Destino con basura previa, para confirmar que SI se sobreescribe. */
    mem_write32(dst + 0x0, 0xDEADBEEFu);

    mem_write16(REG_IME, 1u);
    mem_write16(REG_IE, IRQ_DMA0);
    mem_write32(REG_DMA0SAD, src);
    mem_write32(REG_DMA0DAD, dst);
    mem_write32(REG_DMA0CNT_L, 4u); /* 4 words */
    /* CNT_H: enable(0x8000) | irq(0x4000) | 32bit(0x0400) | inmediato(timing=00) | inc/inc */
    mem_write16(REG_DMA0CNT_H, (uint16_t)(DMA_CNTH_ENABLE | DMA_CNTH_IRQ_ENABLE | DMA_CNTH_32BIT));

    CHECK("DMA0: word 0 copiado", mem_read32(dst + 0x0), 0x11111111u);
    CHECK("DMA0: word 1 copiado", mem_read32(dst + 0x4), 0x22222222u);
    CHECK("DMA0: word 2 copiado", mem_read32(dst + 0x8), 0x33333333u);
    CHECK("DMA0: word 3 copiado", mem_read32(dst + 0xC), 0x44444444u);
    CHECK("DMA0: enable se auto-limpio (sin repeat)",
          mem_read16(REG_DMA0CNT_H) & DMA_CNTH_ENABLE, 0u);
    CHECK("DMA0: IRQ levantada en IF", mem_read16(REG_IF), IRQ_DMA0);

    /* --- Parte 2: fuente fija (sin avanzar), 16 bits, 3 halfwords. --- */
    mem_write16(REG_IF, 0xFFFFu); /* limpia el IF anterior (ack real) */
    const uint32_t fixed_src = 0x02002000u;
    const uint32_t fixed_dst = 0x02003000u;
    mem_write16(fixed_src, 0xBEEFu);
    mem_write32(REG_DMA0SAD, fixed_src);
    mem_write32(REG_DMA0DAD, fixed_dst);
    mem_write32(REG_DMA0CNT_L, 3u);
    mem_write16(REG_DMA0CNT_H,
                (uint16_t)(DMA_CNTH_ENABLE | (2u << DMA_CNTH_SRC_CTRL_SHIFT) /* fuente fija */));
    CHECK("fuente fija: halfword 0", mem_read16(fixed_dst + 0), 0xBEEFu);
    CHECK("fuente fija: halfword 1 (mismo valor, fuente no avanzo)",
          mem_read16(fixed_dst + 2), 0xBEEFu);
    CHECK("fuente fija: halfword 2 (mismo valor)", mem_read16(fixed_dst + 4), 0xBEEFu);

    /* --- Parte 3: reusa FUN_0803513c real (ClearGpuMemory de VRAM). --- */
    for (uint32_t off = 0; off < 0x18000u; off += 4u) {
        mem_write32(0x06000000u + off, 0xCAFEF00Du);
    }
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    func_0803513c(&cpu);

    check_true("ClearGpuMemory real: primer word de VRAM en 0",
               mem_read32(0x06000000u) == 0u);
    check_true("ClearGpuMemory real: mitad de VRAM en 0",
               mem_read32(0x06000000u + 0xC000u) == 0u);
    check_true("ClearGpuMemory real: ultimo word de VRAM en 0",
               mem_read32(0x06000000u + 0x17FFCu) == 0u);

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: motor de DMA real -- transferencias inmediatas con "
               "control de direccion (incremento/fuente fija), IRQ y "
               "auto-clear del enable, confirmado ademas con "
               "FUN_0803513c (ClearGpuMemory) real limpiando toda la "
               "VRAM\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
