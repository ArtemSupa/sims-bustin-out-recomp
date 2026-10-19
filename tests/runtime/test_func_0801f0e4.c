/* Test funcional de generated/func_0801f0e4.c: la unica dependencia
 * del camino "deshabilitado" de `FUN_0801f168` (lectura de pad), hasta
 * ahora solo stubeada sin investigar su cuerpo.
 *
 * **Hallazgo real: no recibe NINGUN argumento (100% auto-contenida,
 * sin llamadas) y limpia (escribe 0) 8 buffers DISTINTOS de 4 words
 * de 16 bits cada uno (8 bytes), todos en direcciones fijas dentro
 * del MISMO bloque de IWRAM que ya usa `FUN_0801f168` para el pad:**
 *
 *   `0x03004218`, `0x03004220` (= slot "A" de historial, ya
 *   confirmado en `FUN_0801f168`), `0x03004228`, `0x03004230`,
 *   `0x03004238` (= slot "C" de historial, idem), `0x03004248`,
 *   `0x03004250`, `0x03004270`.
 *
 * Los primeros 5 (`0x218`..`0x238`) y los 2 del medio (`0x248`,
 * `0x250`) quedan espalda con espalda (sin hueco, cada uno a +8 del
 * anterior); hay un hueco real de 8 bytes entre `0x238` y `0x248`, y
 * otro de 24 bytes entre `0x250` y `0x270` -- probablemente otros
 * campos del bloque de estado del pad, sin investigar.
 *
 * Las 8 direcciones son EXACTAMENTE las que `FUN_0801f168` (camino
 * "simple", ya confirmado en `docs/HARDWARE.md`) lee/escribe cada
 * frame: down-actual y pressed/released de los slots A y C, mas el
 * down-anterior de A. Esta funcion las resetea TODAS a la vez cuando
 * el pad esta deshabilitado -- confirma que son el mismo bloque de
 * estado, no una coincidencia de direcciones. **Detalle sin explicar
 * todavia:** `FUN_0801f168` escribe solo 1 word (2 bytes) por campo
 * cada frame, pero esta funcion limpia 4 words (8 bytes) por campo --
 * o cada campo es en realidad un array de 4 entradas (uso no
 * confirmado por `FUN_0801f168`), o se limpia memoria de mas por
 * seguridad/alineacion. Documentado, no investigado mas a fondo.
 *
 * **Gotcha real de TEST (no de codigo), MISMO error ya documentado
 * varias veces en esta sesion ("LS" de ARM / limite inclusivo):** el
 * primer intento asumio 3 words por buffer (el limite literal del
 * loop es `3`), pero la condicion de corte es "menor-o-igual", asi
 * que en realidad corre con indices `0,1,2,3` -- CUATRO words, no
 * tres. El primer test (con guardas a +-2 de cada buffer) fallaba
 * porque, al estar la mayoria de los buffers espalda con espalda, la
 * "guarda" de uno coincidia con el PRIMER word real del siguiente --
 * no era un error, el siguiente buffer tambien se limpia de verdad.
 * Se reescribio con una estrategia mas robusta: rellenar TODO el
 * rango que cubre los 8 buffers + los 2 huecos reales con un
 * centinela, y verificar que SOLO las 32 words de los 8 buffers
 * queden en 0, con los huecos intactos.
 *
 * Ningun dato inventado: las 8 direcciones se leyeron con Python
 * directo de `rom/baserom.gba` (literal pool de la funcion real).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f0e4(CpuState *cpu);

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

static const uint32_t k_buffers[8] = {
    0x03004218u, 0x03004220u, 0x03004228u, 0x03004230u,
    0x03004238u, 0x03004248u, 0x03004250u, 0x03004270u
};

static int is_in_a_buffer(uint32_t addr) {
    int i;
    for (i = 0; i < 8; i++) {
        if (addr >= k_buffers[i] && addr < k_buffers[i] + 8u) {
            return 1;
        }
    }
    return 0;
}

int main(void) {
    CpuState cpu;
    uint32_t addr;

    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;

    /* Rango que cubre los 8 buffers y los 2 huecos reales entre
     * ellos, relleno entero con un centinela distinto de cero. */
    for (addr = 0x03004210u; addr < 0x03004280u; addr += 2u) {
        mem_write16(addr, 0x9999u);
    }

    func_0801f0e4(&cpu);

    for (addr = 0x03004210u; addr < 0x03004280u; addr += 2u) {
        char desc[64];
        uint16_t expected = is_in_a_buffer(addr) ? 0x0000u : 0x9999u;
        snprintf(desc, sizeof(desc), "0x%08X %s", addr,
                 is_in_a_buffer(addr) ? "(dentro de un buffer, debe ser 0)"
                                      : "(hueco entre buffers, debe quedar intacto)");
        CHECK(desc, mem_read16(addr), expected);
    }
    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0801f0e4 limpia los 8 buffers de historial de pad (4 words cada uno) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
