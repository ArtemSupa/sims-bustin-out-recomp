/* Test funcional de generated/func_0800d4f0.c: la dependencia que
 * `FUN_0800d17c` dispara cuando termina un "tween" (bit 0x40 de
 * flags, ver docs/HARDWARE.md), hasta ahora solo stubeada.
 *
 * **Hallazgo real: NO es parte del mecanismo de tween. Es un
 * mecanismo DISTINTO de movimiento a velocidad constante por eje**,
 * sobre el MISMO array de 108 bytes/entrada en `0x03002EF8` (mismo
 * `r0=indice` que recibe `FUN_0800d17c`, offset `indice*0x6c`):
 *
 *   Para cada eje (X con los campos `+0x60/+0x64/+0x68`, Y con
 *   `+0x62/+0x66/+0x6a`, simetricos):
 *   - Si el campo de "velocidad" (`+0x64` para X, `+0x66` para Y,
 *     16 bits) es CERO: no hace nada en ese eje.
 *   - Si no: suma la velocidad al acumulador de fase (`+0x60`/
 *     `+0x62`, 16 bits, se guarda el resultado truncado a 16 bits de
 *     vuelta ahi -- un acumulador de punto fijo clasico), extrae el
 *     BYTE ALTO del resultado truncado (sin signo, 0-255) como la
 *     cantidad de "pasos enteros" a aplicar este frame, llama a
 *     `FUN_0802725c`/`FUN_08027218` (sin investigar, se asume que
 *     preservan `r0` -- el caller nunca vuelve a leer el delta de
 *     memoria despues de la llamada), multiplica ese delta por un
 *     coeficiente de direccion CON SIGNO (`+0x68`/`+0x6a`, 16 bits),
 *     y SUMA el resultado a la posicion del eje (`+0x1c` para X,
 *     `+0x20` para Y -- los MISMOS campos de posicion que ya usa el
 *     tween de `FUN_0800d17c`).
 *
 * Es decir: velocidad constante acumulada en punto fijo (permite
 * velocidades fraccionarias por frame, tipo "menos de 1 pixel por
 * frame" acumulando resto), con direccion/magnitud separada por eje
 * -- compatible con un movimiento circular/orbital o un "wobble" que
 * arranca cuando el tween termina.
 *
 * Direccion base del array (`0x03002EF8`) confirmada leyendo el
 * literal pool real con Python -- es la MISMA base ya usada por
 * `FUN_0800d17c`.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0800d4f0(CpuState *cpu);

extern int g_0802725c_call_count;
extern uint32_t g_0802725c_arg_r0;
extern int g_08027218_call_count;
extern uint32_t g_08027218_arg_r0;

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

#define ARRAY_BASE 0x03002EF8u
#define ENTRY_STRIDE 0x6Cu

static void reset_counters(void) {
    g_0802725c_call_count = 0;
    g_08027218_call_count = 0;
}

int main(void) {
    CpuState cpu;
    const uint32_t idx = 0u;
    const uint32_t entry = ARRAY_BASE + idx * ENTRY_STRIDE;

    /* Caso 1: ambas velocidades en 0 -> no hace nada en ningun eje,
     * ninguna dependencia llamada. */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    reset_counters();
    mem_write16(entry + 0x64u, 0u); /* vel X */
    mem_write16(entry + 0x66u, 0u); /* vel Y */
    mem_write16(entry + 0x60u, 0x1234u); /* fase X, no debe cambiar */
    mem_write16(entry + 0x62u, 0x5678u); /* fase Y, no debe cambiar */
    mem_write32(entry + 0x1cu, 1000u); /* posX */
    mem_write32(entry + 0x20u, 2000u); /* posY */
    cpu.r0 = idx;

    func_0800d4f0(&cpu);

    CHECK("caso1: ninguna dependencia llamada", (uint32_t)(g_0802725c_call_count + g_08027218_call_count), 0u);
    CHECK("caso1: fase X sin cambios", mem_read16(entry + 0x60u), 0x1234u);
    CHECK("caso1: fase Y sin cambios", mem_read16(entry + 0x62u), 0x5678u);
    CHECK("caso1: posX sin cambios", mem_read32(entry + 0x1cu), 1000u);
    CHECK("caso1: posY sin cambios", mem_read32(entry + 0x20u), 2000u);
    CHECK("caso1: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 2: solo X con velocidad -- fase 0x0300 + vel 0x0050 =
     * 0x0350, delta = byte alto = 3. dir X = 7 (positivo) ->
     * posX += 3*7 = 21. Y sigue en 0, no se toca. */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    reset_counters();
    mem_write16(entry + 0x64u, 0x0050u);
    mem_write16(entry + 0x60u, 0x0300u);
    mem_write16(entry + 0x68u, 7u);
    mem_write16(entry + 0x66u, 0u);
    mem_write32(entry + 0x1cu, 1000u);
    mem_write32(entry + 0x20u, 2000u);
    cpu.r0 = idx;

    func_0800d4f0(&cpu);

    CHECK("caso2: fase X = 0x0350 (0x0300+0x0050)", mem_read16(entry + 0x60u), 0x0350u);
    CHECK("caso2: FUN_0802725c llamado una vez con delta=3", (uint32_t)g_0802725c_call_count, 1u);
    CHECK("caso2: delta pasado = 3 (byte alto de 0x0350)", g_0802725c_arg_r0, 3u);
    CHECK("caso2: posX = 1000 + 3*7 = 1021", mem_read32(entry + 0x1cu), 1021u);
    CHECK("caso2: FUN_08027218 NO llamado (vel Y = 0)", (uint32_t)g_08027218_call_count, 0u);
    CHECK("caso2: posY sin cambios", mem_read32(entry + 0x20u), 2000u);
    CHECK("caso2: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 3: solo Y con velocidad, dir Y NEGATIVO (-5) -- confirma
     * que el multiplicador de direccion es con signo. fase 0x0200 +
     * vel 0x0180 = 0x0380, delta=3. posY += 3*(-5) = -15. */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    reset_counters();
    mem_write16(entry + 0x64u, 0u);
    mem_write16(entry + 0x66u, 0x0180u);
    mem_write16(entry + 0x62u, 0x0200u);
    mem_write16(entry + 0x6au, (uint16_t)(-5));
    mem_write32(entry + 0x1cu, 1000u);
    mem_write32(entry + 0x20u, 2000u);
    cpu.r0 = idx;

    func_0800d4f0(&cpu);

    CHECK("caso3: FUN_0802725c NO llamado (vel X = 0)", (uint32_t)g_0802725c_call_count, 0u);
    CHECK("caso3: fase Y = 0x0380", mem_read16(entry + 0x62u), 0x0380u);
    CHECK("caso3: FUN_08027218 llamado una vez con delta=3", (uint32_t)g_08027218_call_count, 1u);
    CHECK("caso3: delta pasado = 3", g_08027218_arg_r0, 3u);
    CHECK("caso3: posY = 2000 + 3*(-5) = 1985", mem_read32(entry + 0x20u), 1985u);
    CHECK("caso3: posX sin cambios", mem_read32(entry + 0x1cu), 1000u);
    CHECK("caso3: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 4: ambos ejes con velocidad en la MISMA llamada -- X y Y
     * son independientes entre si. Reusa los mismos numeros de los
     * casos 2 y 3. */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    reset_counters();
    mem_write16(entry + 0x64u, 0x0050u);
    mem_write16(entry + 0x60u, 0x0300u);
    mem_write16(entry + 0x68u, 7u);
    mem_write16(entry + 0x66u, 0x0180u);
    mem_write16(entry + 0x62u, 0x0200u);
    mem_write16(entry + 0x6au, (uint16_t)(-5));
    mem_write32(entry + 0x1cu, 1000u);
    mem_write32(entry + 0x20u, 2000u);
    cpu.r0 = idx;

    func_0800d4f0(&cpu);

    CHECK("caso4: FUN_0802725c llamado", (uint32_t)g_0802725c_call_count, 1u);
    CHECK("caso4: FUN_08027218 llamado", (uint32_t)g_08027218_call_count, 1u);
    CHECK("caso4: posX = 1021", mem_read32(entry + 0x1cu), 1021u);
    CHECK("caso4: posY = 1985", mem_read32(entry + 0x20u), 1985u);
    CHECK("caso4: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 5: la suma de fase X se DESBORDA mas alla de 16 bits
     * (0xFFF0 + 0x0120 = 0x10110) -- confirma que el truncamiento a
     * 16 bits antes de extraer el byte alto es correcto incluso con
     * el acarreo (delta esperado = byte alto de 0x0110 = 1, NO el
     * byte alto de la suma sin truncar). */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    reset_counters();
    mem_write16(entry + 0x64u, 0x0120u);
    mem_write16(entry + 0x60u, 0xFFF0u);
    mem_write16(entry + 0x68u, 1u);
    mem_write16(entry + 0x66u, 0u);
    mem_write32(entry + 0x1cu, 1000u);
    cpu.r0 = idx;

    func_0800d4f0(&cpu);

    CHECK("caso5: fase X truncada a 16 bits = 0x0110", mem_read16(entry + 0x60u), 0x0110u);
    CHECK("caso5: delta = 1 (byte alto de 0x0110, no de la suma sin truncar)",
          g_0802725c_arg_r0, 1u);
    CHECK("caso5: posX = 1000 + 1*1 = 1001", mem_read32(entry + 0x1cu), 1001u);
    CHECK("caso5: sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0800d4f0 implementa velocidad constante acumulada por eje (punto fijo) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
