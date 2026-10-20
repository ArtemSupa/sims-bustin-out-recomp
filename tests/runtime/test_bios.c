/* Test funcional del HLE de BIOS real (src/runtime/bios.c, quinto
 * subsistema de la Fase 4). Cubre las 3 SWI con HLE implementado hasta
 * ahora (ver docs/HARDWARE.md y docs/DECISIONS.md, 2026-10-19 — de las
 * 11 llamadas reales encontradas en toda la ROM, estas 3 son
 * deterministas y no dependen de ningún loop de ejecución que no existe
 * todavía):
 *   - swi 0x06 (Div): positivo/positivo, negativo/positivo, división
 *     exacta, divisor mayor que el dividendo, y división por cero
 *     (donde la BIOS real se CUELGA -- acá se devuelve un resultado
 *     seguro en vez de reproducir el cuelgue, ver bios.c).
 *   - swi 0x0B (CpuSet): copia de 16 y 32 bits, y modo "fuente fija"
 *     (fill, mismo truco que el motor de DMA).
 *   - swi 0x0C (CpuFastSet): copia de 32 bits, y el truncamiento real a
 *     múltiplo de 8 (el resto NO se copia, documentado en GBATEK).
 *
 * CpuSet/CpuFastSet tocan memoria real -- necesitan el bus real
 * (bus_init()), igual que los tests de dma/timer.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "bios.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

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

static CpuState run_div(int32_t number, int32_t divisor) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.r0 = (uint32_t)number;
    cpu.r1 = (uint32_t)divisor;
    bios_swi(&cpu, 0x06u);
    return cpu;
}

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

int main(void) {
    check_true("bus_init carga rom/baserom.gba", bus_init(ROM_PATH) == 0);

    /* 100/5 = 20 resto 0 */
    {
        CpuState c = run_div(100, 5);
        CHECK("100/5: cociente", c.r0, 20u);
        CHECK("100/5: resto", c.r1, 0u);
        CHECK("100/5: |cociente|", c.r3, 20u);
    }
    /* -100/5 = -20 resto 0 (trunca hacia cero, no hacia -infinito) */
    {
        CpuState c = run_div(-100, 5);
        CHECK("-100/5: cociente", c.r0, (uint32_t)(int32_t)-20);
        CHECK("-100/5: resto", c.r1, 0u);
        CHECK("-100/5: |cociente|", c.r3, 20u);
    }
    /* 7/2 = 3 resto 1 */
    {
        CpuState c = run_div(7, 2);
        CHECK("7/2: cociente", c.r0, 3u);
        CHECK("7/2: resto", c.r1, 1u);
        CHECK("7/2: |cociente|", c.r3, 3u);
    }
    /* -7/2 = -3 resto -1 (el resto tambien trunca hacia cero, con el
     * signo del dividendo -- igual que la division con signo de C) */
    {
        CpuState c = run_div(-7, 2);
        CHECK("-7/2: cociente", c.r0, (uint32_t)(int32_t)-3);
        CHECK("-7/2: resto", c.r1, (uint32_t)(int32_t)-1);
        CHECK("-7/2: |cociente|", c.r3, 3u);
    }
    /* 3/100 = 0 resto 3 (divisor mayor que el dividendo) */
    {
        CpuState c = run_div(3, 100);
        CHECK("3/100: cociente", c.r0, 0u);
        CHECK("3/100: resto", c.r1, 3u);
        CHECK("3/100: |cociente|", c.r3, 0u);
    }
    /* division por cero: la BIOS real se cuelga -- acá, resultado
     * seguro definido (no se reproduce el cuelgue, ver bios.c). */
    {
        CpuState c = run_div(42, 0);
        CHECK("42/0: cociente seguro (0, no cuelga)", c.r0, 0u);
        CHECK("42/0: resto = dividendo", c.r1, 42u);
        CHECK("42/0: |cociente| seguro", c.r3, 0u);
    }

    /* --- CpuSet (0x0B): copia de 32 bits, normal (sin fuente fija). --- */
    {
        const uint32_t src = 0x02000000u, dst = 0x02001000u;
        mem_write32(src + 0x0, 0x11111111u);
        mem_write32(src + 0x4, 0x22222222u);
        mem_write32(src + 0x8, 0x33333333u);
        mem_write32(dst + 0x0, 0xDEADBEEFu); /* basura previa */
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.r0 = src;
        cpu.r1 = dst;
        cpu.r2 = (uint32_t)(3u | (UINT32_C(1) << 26)); /* 3 words, 32 bits */
        bios_swi(&cpu, 0x0Bu);
        CHECK("CpuSet 32-bit: word 0", mem_read32(dst + 0x0), 0x11111111u);
        CHECK("CpuSet 32-bit: word 1", mem_read32(dst + 0x4), 0x22222222u);
        CHECK("CpuSet 32-bit: word 2", mem_read32(dst + 0x8), 0x33333333u);
    }

    /* --- CpuSet (0x0B): modo "fuente fija" (fill), 16 bits. --- */
    {
        const uint32_t src = 0x02002000u, dst = 0x02003000u;
        mem_write16(src, 0xBEEFu);
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.r0 = src;
        cpu.r1 = dst;
        cpu.r2 = (uint32_t)(3u | (UINT32_C(1) << 24)); /* 3 unidades, fuente fija, 16 bits */
        bios_swi(&cpu, 0x0Bu);
        CHECK("CpuSet fill: halfword 0", mem_read16(dst + 0), 0xBEEFu);
        CHECK("CpuSet fill: halfword 1 (misma fuente)", mem_read16(dst + 2), 0xBEEFu);
        CHECK("CpuSet fill: halfword 2 (misma fuente)", mem_read16(dst + 4), 0xBEEFu);
    }

    /* --- CpuFastSet (0x0C): 32 bits, cantidad NO multiplo de 8 -- el
     * resto (los ultimos 3 words pedidos) NO se copia, documentado en
     * GBATEK (10 truncado a multiplo de 8 = 8). --- */
    {
        const uint32_t src = 0x02004000u, dst = 0x02005000u;
        for (uint32_t i = 0; i < 10; i++) {
            mem_write32(src + i * 4u, 0xA0000000u + i);
        }
        mem_write32(dst + 8u * 4u, 0xDEADBEEFu); /* word 8: NO se copia */
        mem_write32(dst + 9u * 4u, 0xDEADBEEFu); /* word 9: NO se copia */
        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.r0 = src;
        cpu.r1 = dst;
        cpu.r2 = 10u; /* pide 10, se trunca a 8 */
        bios_swi(&cpu, 0x0Cu);
        CHECK("CpuFastSet: word 0 copiado", mem_read32(dst + 0u * 4u), 0xA0000000u);
        CHECK("CpuFastSet: word 7 copiado", mem_read32(dst + 7u * 4u), 0xA0000007u);
        CHECK("CpuFastSet: word 8 NO copiado (10 trunca a multiplo de 8)",
              mem_read32(dst + 8u * 4u), 0xDEADBEEFu);
        CHECK("CpuFastSet: word 9 NO copiado", mem_read32(dst + 9u * 4u), 0xDEADBEEFu);
    }

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: bios_swi() implementa swi 0x06 (Div), swi 0x0B "
               "(CpuSet) y swi 0x0C (CpuFastSet) segun GBATEK, incluidos "
               "los casos borde reales (division por cero sin colgar, "
               "fuente fija, truncamiento a multiplo de 8)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
