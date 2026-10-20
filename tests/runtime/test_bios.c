/* Test funcional del HLE de BIOS real (src/runtime/bios.c, quinto
 * subsistema de la Fase 4). Cubre las 4 SWI con HLE implementado hasta
 * ahora (ver docs/HARDWARE.md y docs/DECISIONS.md — de las 11 llamadas
 * reales encontradas en toda la ROM):
 *   - swi 0x06 (Div): positivo/positivo, negativo/positivo, división
 *     exacta, divisor mayor que el dividendo, y división por cero
 *     (donde la BIOS real se CUELGA -- acá se devuelve un resultado
 *     seguro en vez de reproducir el cuelgue, ver bios.c).
 *   - swi 0x0B (CpuSet): copia de 16 y 32 bits, y modo "fuente fija"
 *     (fill, mismo truco que el motor de DMA).
 *   - swi 0x0C (CpuFastSet): copia de 32 bits, y el truncamiento real a
 *     múltiplo de 8 (el resto NO se copia, documentado en GBATEK).
 *   - swi 0x05 (VBlankIntrWait, 2026-10-20, primera pieza de la Fase 5):
 *     via `scheduler_wait_vblank()` (src/runtime/scheduler.c) — avanza
 *     hardware real (PPU/timers) hasta el próximo VBlank real, sirve
 *     cualquier IRQ real pendiente en el camino por la cadena completa
 *     (`irq_service()` → `_user_irq_handler` real → sub-handler real),
 *     y es repetible llamada tras llamada. Usa el mismo truco de
 *     sustituto ya establecido en test_irq.c (slot de VBlank apuntando
 *     a FUN_0801fa28, no al handler real de VBlank que sigue deferido
 *     por ser lógica de juego sin investigar).
 *
 * CpuSet/CpuFastSet/VBlankIntrWait tocan memoria y hardware real --
 * necesitan el bus real (bus_init()) y, para VBlankIntrWait, la cadena
 * real de dispatch (generated/func_03001ba0.c + func_0801fa28.c +
 * func_0804ccf0.c + dispatch.c real) — por eso este target solo se
 * construye si esos 3 .c generados existen (ver CMakeLists.txt, mismo
 * patrón que test_irq).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"
#include "bios.h"
#include "irq.h"
#include "ppu.h"
#include "scheduler.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

#define EWRAM_BASE 0x02000000u

/* Mismas direcciones reales que tests/runtime/test_irq.c (ver ese
 * archivo para el detalle de la evidencia). */
#define TABLE_PTR_SLOT   0x03001ce4u
#define REAL_TABLE_BASE  0x03004290u
#define VBLANK_SLOT_OFF  0x04u /* ver docs/HARDWARE.md, tabla de 13 slots */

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

    /* --- swi 0x05 (VBlankIntrWait): primera pieza de la Fase 5. Usa el
     * mismo truco ya establecido en tests/runtime/test_irq.c (sustituir
     * el slot real -- aca VBlank, +0x04 -- por el handler de VCount ya
     * lifteado y probado, FUN_0801fa28, en vez del handler REAL de
     * VBlank, FUN_0801f680, que sigue deferido por ser logica de juego
     * de 342 bytes sin investigar, ver docs/HARDWARE.md). Prueba la
     * infraestructura real (el loop de espera, el IRQ real disparado
     * por ppu.c al cruzar a VBlank, el ack real de IF, el dispatch real
     * a traves de _user_irq_handler) -- NO pretende haber ejecutado la
     * logica real del juego para VBlank. */
    {
        bios_set_vblank_wait_hook(scheduler_wait_vblank);

        mem_write32(TABLE_PTR_SLOT, REAL_TABLE_BASE);
        mem_write32(REAL_TABLE_BASE + VBLANK_SLOT_OFF, 0x0801fa29u);
        const uint32_t struct_ptr_slot = 0x03004280u;
        const uint32_t ie_shadow_addr = 0x03001da0u;
        const uint32_t struct_addr = EWRAM_BASE + 0x200;
        mem_write32(struct_ptr_slot, struct_addr);
        mem_write32(struct_addr + 0x8, 0);
        mem_write32(struct_addr + 0x28, 100);
        mem_write16(ie_shadow_addr, 0x0002);

        mem_write16(REG_IME, 1u);
        mem_write16(REG_IE, IRQ_VBLANK);
        mem_write16(REG_IF, 0xFFFFu);
        mem_write16(REG_DISPSTAT, DISPSTAT_VBLANK_IRQ_EN);

        CpuState cpu;
        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = EWRAM_BASE + 0x3000;

        bios_swi(&cpu, 0x05u);

        CHECK("VBlankIntrWait: avanzo hardware real hasta la linea 160",
              ppu_current_line(), PPU_VISIBLE_LINES);
        CHECK("VBlankIntrWait: disparo+sirvio el IRQ real (sustituto corrio)",
              mem_read32(struct_addr + 0x28), 101u);
        CHECK("VBlankIntrWait: IF quedo ackeado de verdad", mem_read16(REG_IF), 0u);

        /* Repetible: una segunda llamada avanza un frame COMPLETO mas
         * (228 lineas), no se queda pegada en la misma linea.
         *
         * Hallazgo real (no un bug de este runtime -- confirmado leyendo
         * los bytes reales de la ROM, ver docs/HARDWARE.md): el literal
         * pool de _user_irq_handler en IWRAM 0x03001ce0 vale 0x20F4, una
         * mascara que el handler real usa para RE-ESCRIBIR IE despues de
         * CADA despacho como `mascara & (IE_original & ~bit_servido)` --
         * 0x20F4 no incluye VBlank/HBlank/Timer0/DMA0-3/Keypad, asi que
         * tras servir VBlank, IE real queda en 0 (no solo el bit de
         * VBlank). Un juego real vuelve a armar IE en algun punto de su
         * propio código entre un frame y el siguiente; acá se simula ese
         * re-armado explícito antes de la segunda llamada. */
        mem_write16(REG_IE, IRQ_VBLANK);
        bios_swi(&cpu, 0x05u);
        CHECK("VBlankIntrWait: segunda llamada vuelve a la linea 160",
              ppu_current_line(), PPU_VISIBLE_LINES);
        CHECK("VBlankIntrWait: el sustituto corrio de nuevo (contador en 102)",
              mem_read32(struct_addr + 0x28), 102u);

        /* Sin el IRQ de VBlank habilitado en DISPSTAT, ppu.c nunca
         * levanta IRQ_VBLANK -- la espera NO debe colgarse igual (ver
         * la nota en scheduler.c sobre por que no se reproduce el
         * cuelgue real de hardware para este caso): el cruce
         * ESTRUCTURAL a la linea 160 sigue ocurriendo, simplemente no
         * se sirve ningun IRQ en el camino. */
        mem_write16(REG_DISPSTAT, 0u);
        uint32_t counter_before = mem_read32(struct_addr + 0x28);
        bios_swi(&cpu, 0x05u);
        CHECK("VBlankIntrWait sin IRQ habilitado: igual llega a la linea 160",
              ppu_current_line(), PPU_VISIBLE_LINES);
        CHECK("VBlankIntrWait sin IRQ habilitado: el sustituto NO corrio esta vez",
              mem_read32(struct_addr + 0x28), counter_before);
    }

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: bios_swi() implementa swi 0x06 (Div), swi 0x0B "
               "(CpuSet), swi 0x0C (CpuFastSet) y swi 0x05 "
               "(VBlankIntrWait, via scheduler_wait_vblank) segun GBATEK, "
               "incluidos los casos borde reales (division por cero sin "
               "colgar, fuente fija, truncamiento a multiplo de 8, espera "
               "real de VBlank con IRQ real disparado+ackeado+repetible)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
