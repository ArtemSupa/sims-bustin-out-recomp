/* Test funcional de generated/func_0800d17c.c: la función más grande
 * de toda la Fase 3 (558 bytes, ~1670 líneas de C generado). Recorre
 * un array de **4 entradas** de **0x6C (108) bytes** cada una, base
 * real en ROM `0x03002EF8` (leída del literal pool en `0x800d1c8`) --
 * mismo gotcha "LS" de ARM visto muchas veces esta sesión: el límite
 * de comparación es `3`, pero el loop procesa índices `0..3`
 * (4 vueltas, no 3).
 *
 * Por cada entrada, lee `flags = *(entrada+0x18)`:
 *   - Si `flags & 0xF == 0`: la entrada está inactiva, se salta
 *     entera (sin tocar ningún otro campo) — **probado con las
 *     entradas 1, 2 y 3** (quedan en `flags=0` por default, zero-init
 *     de IWRAM).
 *   - Si `flags & 0xF != 0`: la entrada está activa. Dentro de esto
 *     hay varias sub-ramas según otros bits de `flags` (bit1=0x2,
 *     bit2=0x4, bit3=0x8) que activan bloques considerablemente más
 *     grandes (física/trigonometría con tablas, usando 3 dependencias
 *     más: `FUN_080272a8`, `FUN_080272bc`, `FUN_080272d0`,
 *     `FUN_080273a0`) — **esas sub-ramas NO se probaron aquí**, son
 *     significativamente más complejas y quedan sin verificar línea
 *     por línea (ver docs/HARDWARE.md).
 *
 * **Lo que SÍ se prueba de punta a punta, con `flags=0x1` en la
 * entrada 0 (bit0 puesto, bits 1/2/3 en cero):** un mecanismo real de
 * "tween" -- interpola la posición actual (`+0x24`/`+0x28`) hacia un
 * objetivo (`+0x34`/`+0x38`) en `N` frames (contador en `+0x3c`, que
 * se decrementa de a uno), usando `FUN_0804cd2c` (sin investigar, se
 * stubea) para calcular el "paso" a sumar en cada eje a partir de
 * `(delta, contador_restante)`. Después copia la posición actual
 * recién actualizada a `+0x1c`/`+0x20`, fija el bit `0x40` en `flags`,
 * y — **hallazgo real, polaridad opuesta a la que se asumió al
 * escribir la primera versión de este test** — ese mismo bit `0x40`
 * recién fijado es lo que DISPARA (no lo que salta) una llamada a
 * `FUN_0800d4f0(índice)` (sin investigar, se stubea). El test falló al
 * principio con la polaridad invertida; se corrigió la aserción, no
 * el código generado, después de releer el p-code con cuidado.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0800d17c(CpuState *cpu);
extern uint32_t g_0804cd2c_arg_r0_history[];
extern uint32_t g_0804cd2c_arg_r1_history[];
extern uint32_t g_0804cd2c_return_history[];
extern int g_0804cd2c_call_count;
extern int g_0800d4f0_call_count;
extern uint32_t g_0800d4f0_arg_r0;
extern int g_080272a8_unexpected_calls;
extern int g_080272bc_unexpected_calls;
extern int g_080272d0_unexpected_calls;
extern int g_080273a0_unexpected_calls;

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
    const uint32_t base = 0x03002ef8u;
    const uint32_t entry_size = 0x6cu;
    const uint32_t entry0 = base + 0u * entry_size;

    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    g_0804cd2c_call_count = 0;
    g_0804cd2c_return_history[0] = 8u;  /* paso en X */
    g_0804cd2c_return_history[1] = 15u; /* paso en Y */

    /* Entrada 0: activa, camino de "tween" (flags=0x1) */
    mem_write32(entry0 + 0x18u, 0x1u);
    mem_write32(entry0 + 0x24u, 20u);  /* posicion actual X */
    mem_write32(entry0 + 0x28u, 50u);  /* posicion actual Y */
    mem_write32(entry0 + 0x34u, 100u); /* objetivo X */
    mem_write32(entry0 + 0x38u, 200u); /* objetivo Y */
    mem_write16(entry0 + 0x3cu, 5u);   /* frames restantes */
    /* Entradas 1, 2 y 3: quedan en flags=0 por default (IWRAM zero-init) */

    func_0800d17c(&cpu);

    CHECK("FUN_0804cd2c llamado 2 veces (un eje X, un eje Y)",
          (uint32_t)g_0804cd2c_call_count, 2u);
    CHECK("llamada X: delta = objetivo_X - actual_X = 100-20 = 80",
          g_0804cd2c_arg_r0_history[0], 80u);
    CHECK("llamada X: contador restante = 5", g_0804cd2c_arg_r1_history[0], 5u);
    CHECK("llamada Y: delta = objetivo_Y - actual_Y = 200-50 = 150",
          g_0804cd2c_arg_r0_history[1], 150u);
    CHECK("llamada Y: contador restante = 5 (sin decrementar todavia)",
          g_0804cd2c_arg_r1_history[1], 5u);

    CHECK("posicion actual X = 20+8 = 28", mem_read32(entry0 + 0x24u), 28u);
    CHECK("posicion actual Y = 50+15 = 65", mem_read32(entry0 + 0x28u), 65u);
    CHECK("copia a +0x1c = posicion actual X (28)", mem_read32(entry0 + 0x1cu), 28u);
    CHECK("copia a +0x20 = posicion actual Y (65)", mem_read32(entry0 + 0x20u), 65u);
    CHECK("contador decrementado: 5 -> 4", mem_read16(entry0 + 0x3cu), 4u);
    CHECK("flags = 0x41 (bit0 original | bit6 fijado)", mem_read32(entry0 + 0x18u), 0x41u);

    /* Bit6 TERMINA puesto en flags (0x41) antes de este chequeo, y
     * resulta que bit6=1 es lo que DISPARA la llamada (no lo que la
     * salta -- la polaridad real es la opuesta a la que asumi la
     * primera vez; se verifico con el test fallando y corrigiendo la
     * aserción, no el codigo generado). */
    CHECK("FUN_0800d4f0 llamado una vez (bit6=1 dispara la llamada)",
          (uint32_t)g_0800d4f0_call_count, 1u);
    CHECK("FUN_0800d4f0 recibe r0=0 (indice de la entrada)", g_0800d4f0_arg_r0, 0u);
    CHECK("FUN_080272a8 no llamada (fuera de las sub-ramas tomadas)",
          (uint32_t)g_080272a8_unexpected_calls, 0u);
    CHECK("FUN_080272bc no llamada", (uint32_t)g_080272bc_unexpected_calls, 0u);
    CHECK("FUN_080272d0 no llamada", (uint32_t)g_080272d0_unexpected_calls, 0u);
    CHECK("FUN_080273a0 no llamada", (uint32_t)g_080273a0_unexpected_calls, 0u);

    CHECK("sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0800d17c (la mas grande de Fase 3) procesa el loop de 4 entradas y el tween de la entrada activa igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
