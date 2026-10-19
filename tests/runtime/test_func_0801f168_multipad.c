/* Test funcional de generated/func_0801f168.c: el camino "multi-pad"
 * (contador `>=2` en `*(0x03004110)`), hasta ahora sin probar --
 * documentado como pendiente en docs/HARDWARE.md desde la sesión
 * anterior. El camino "deshabilitado" y "simple" (`<=1`) ya están
 * confirmados en `test_func_0801f168.c`.
 *
 * **Hallazgo real: hay DOS arrays paralelos de 4 entradas (16 bits
 * cada una), no un solo valor como en el camino simple:**
 *
 *   - **Array A** (`actual=0x03004220`, `anterior=0x03004270`,
 *     `pressed=0x03004228`, `released=0x03004230`): un loop de
 *     **4 vueltas** (mismo gotcha "LS" de ARM ya visto varias veces
 *     esta sesión) procesa las 4 entradas SIEMPRE, sin importar el
 *     selector. El "down" de cada entrada viene de un array NUEVO,
 *     crudo, en `0x03004268` (sin XOR ni transformación — se asume
 *     ya activo-alto, poblado por algo todavía sin investigar,
 *     probablemente el receptor del link de GameCube). Fórmula
 *     clásica por entrada: `anterior[i] = actual[i]_VIEJO`;
 *     `actual[i] = D[i]`; `pressed[i] = D[i] & (D[i]^anterior[i])`;
 *     `released[i] = anterior[i] & (D[i]^anterior[i])`.
 *
 *   - **Array C** (`actual=0x03004238`, `anterior=0x03004248`,
 *     `pressed=0x03004250`, `released=0x03004218` — las MISMAS 4
 *     direcciones que el camino "simple" usa como valores únicos,
 *     resulta que son arrays de 4 en TODOS los caminos): el "down"
 *     viene de `REG_KEYINPUT ^ 0x3FF` (igual que el camino simple),
 *     pero **solo se actualiza la entrada en el índice que indica el
 *     byte selector** (`*(0x03004111)`, el MISMO byte que el camino
 *     simple usa para el chequeo de inactividad) — las otras 3
 *     entradas de C quedan INTACTAS ese frame.
 *
 *   - **Contador de inactividad** (`0x03004240`): depende
 *     EXCLUSIVAMENTE de `A[selector] & 0x3FF` — si es distinto de
 *     cero, resetea a `0`; si no, incrementa. NO depende de C ni del
 *     resto del array A — confirmado probando que mover el botón de
 *     `REG_KEYINPUT` (que solo afecta C) no cambia el contador.
 *
 * Todo esto se confirmó EJECUTANDO el código real con un arnés
 * descartable a lo largo de varios frames consecutivos (no hay
 * fórmula de referencia externa contra la cual verificar esta lógica
 * de combinación de fuentes de pad -- es puramente específica del
 * juego). La primera pasada del arnés reveló una contradicción
 * (asumí que el array C era un solo valor compartido, como en el
 * camino simple) que se resolvió leyendo de nuevo el p-code: C
 * TAMBIÉN es un array de 4, indexado por el selector.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f168(CpuState *cpu);

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        int32_t a_ = (int32_t)(actual);                                      \
        int32_t e_ = (int32_t)(expected);                                    \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=%d, esperado=%d)\n", desc, a_, e_);   \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void run_frame(void) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    func_0801f168(&cpu);
    if (cpu.sp != 0x03007f00u) {
        printf("FAIL: sp no restaurado\n");
        g_failures++;
    }
}

int main(void) {
    int i;

    mem_write16(0x03004258u, 0u); /* pad habilitado */
    mem_write16(0x03004110u, 2u); /* contador >=2 -> multi-pad */
    mem_write8(0x03004111u, 1u);  /* selector = slot 1 */

    /* Estado inicial: A en 0, D (fuente cruda) en 0, C con un patron
     * reconocible por slot para confirmar que solo el slot 1 se
     * toca. */
    for (i = 0; i < 4; i++) {
        mem_write16(0x03004220u + i * 2u, 0u);
        mem_write16(0x03004270u + i * 2u, 0u);
        mem_write16(0x03004268u + i * 2u, 0u);
        mem_write16(0x03004238u + i * 2u, (uint16_t)(0x9000u + i));
        mem_write16(0x03004248u + i * 2u, 0u);
    }
    mem_write16(0x04000130u, 0x3FFu); /* KEYINPUT: nada presionado */
    mem_write32(0x03004240u, 5u);     /* idle inicial */

    /* Frame 1: D[2]=0x30 (fuente 2 activa), KEYINPUT sin cambios. */
    mem_write16(0x03004268u + 2u * 2u, 0x30u);
    run_frame();

    CHECK("frame1: A actual[2] = D[2] = 0x30", mem_read16(0x03004220u + 2u * 2u), 0x30u);
    CHECK("frame1: A pressed[2] = 0x30 (nuevo, anterior era 0)", mem_read16(0x03004228u + 2u * 2u), 0x30u);
    CHECK("frame1: A released[2] = 0 (nada que soltar)", mem_read16(0x03004230u + 2u * 2u), 0u);
    CHECK("frame1: A actual[0] sigue en 0 (fuente sin actividad)", mem_read16(0x03004220u + 0u), 0u);
    CHECK("frame1: C actual[1] (selector) pasa a 0 (down=KEYINPUT^0x3FF=0)",
          mem_read16(0x03004238u + 1u * 2u), 0u);
    CHECK("frame1: C actual[0] queda INTACTO (0x9000, no es el selector)",
          mem_read16(0x03004238u + 0u), 0x9000u);
    CHECK("frame1: C actual[2] queda INTACTO (0x9002)", mem_read16(0x03004238u + 2u * 2u), 0x9002u);
    CHECK("frame1: C actual[3] queda INTACTO (0x9003)", mem_read16(0x03004238u + 3u * 2u), 0x9003u);
    CHECK("frame1: idle incrementa (A[selector=1] = 0, sin actividad)",
          mem_read32(0x03004240u), 6u);

    /* Frame 2: se suelta la fuente 2 (D[2]=0), y se presiona el boton
     * A de KEYINPUT (afecta solo C[selector=1]). */
    mem_write16(0x03004268u + 2u * 2u, 0u);
    mem_write16(0x04000130u, 0x3FEu); /* boton A activo (activo-bajo) */
    run_frame();

    CHECK("frame2: A actual[2] vuelve a 0", mem_read16(0x03004220u + 2u * 2u), 0u);
    CHECK("frame2: A released[2] = 0x30 (justo lo que se solto)",
          mem_read16(0x03004230u + 2u * 2u), 0x30u);
    CHECK("frame2: A pressed[2] = 0 (nada nuevo)", mem_read16(0x03004228u + 2u * 2u), 0u);
    CHECK("frame2: C actual[1] = 1 (boton A activo)", mem_read16(0x03004238u + 1u * 2u), 1u);
    CHECK("frame2: C pressed[1] = 1 (recien presionado)", mem_read16(0x03004250u + 1u * 2u), 1u);
    CHECK("frame2: idle sigue incrementando (A[selector=1] sigue en 0; "
          "el boton de KEYINPUT NO lo afecta, solo afecta C)",
          mem_read32(0x03004240u), 7u);

    /* Frame 3: se activa la fuente 1 (A[selector]), debe resetear el
     * contador de inactividad; se suelta el boton de KEYINPUT. */
    mem_write16(0x03004268u + 1u * 2u, 0x7u);
    mem_write16(0x04000130u, 0x3FFu);
    run_frame();

    CHECK("frame3: A actual[1] = 0x7", mem_read16(0x03004220u + 1u * 2u), 0x7u);
    CHECK("frame3: idle resetea a 0 (A[selector=1] ahora activo)", mem_read32(0x03004240u), 0u);
    CHECK("frame3: C actual[1] vuelve a 0", mem_read16(0x03004238u + 1u * 2u), 0u);
    CHECK("frame3: C released[1] = 1 (se solto el boton)", mem_read16(0x03004218u + 1u * 2u), 1u);

    if (g_failures == 0) {
        printf("OK: func_0801f168 camino multi-pad procesa el array A completo (4 fuentes) y el array C solo en el slot del selector, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
