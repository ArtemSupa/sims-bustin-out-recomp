/* Test funcional de generated/func_0801155c.c (208 bytes, ~940 lineas
 * generadas) -- resuelto 100% EMPIRICAMENTE con un arnes C descartable
 * instrumentado con printf temporales (nunca commiteado, igual que el
 * metodo ya usado en FUN_08027cac/FUN_0800d17c), porque el trazado a
 * mano de los pares de shift <<16/>>N llevo a un error real de lectura
 * (ver FUN_080272ec, confirmada aparte) antes de llegar aqui.
 *
 * **Hallazgo real: construye una tabla de 32 bytes de "aceleracion"
 * (ease-in/ease-out) en dos tramos lineales, sobre `ARRAY_A+8`
 * (`0x03001930` bytes), mas actualiza `ARRAY_A[0]` (halfword en
 * `0x030018e0`) con el valor "objetivo" con clamp:**
 *
 *   S = (int16_t)param; si S > 512, se clampea a 512 (SOLO clampea
 *       overflow positivo, nunca negativo).
 *   mult = S * 15            (FUN_080272d0 real, Q8: S*0xf00/256,
 *                              exacto porque 0xf00=15*256)
 *   D = 7936 - mult           (7936 = 0xf8<<5, constante fija)
 *   paso1 = FUN_080272ec(mult, D)   (division real confirmada, trunca
 *                                    hacia cero: mult*256/D)
 *   limite1 = ceil(D/256)
 *   tabla[i] = floor(i*paso1/256)  para i en [0, limite1-1]
 *   SI limite1 <= 31 (caso normal):
 *     paso2 = FUN_080272ec(D, mult)
 *     tabla[i] = floor((mult + (i-limite1)*paso2)/256) para i en [limite1,31]
 *   SI limite1 > 31 (solo con `param` muy negativo): el segundo tramo
 *     se SALTEA, pero el primer tramo YA escribio `limite1` bytes --
 *     **escribe mas alla de los 32 bytes de la tabla, un overflow
 *     real del hardware original, reproducido fielmente (no se
 *     "corrige": CLAUDE.md principio 2).**
 *   Si `S == ARRAY_A[0]` de entrada: no hace NADA (ni siquiera toca
 *   la tabla), se salta toda la funcion.
 *   `ARRAY_A[0]` final = S (el valor con clamp, sin redondeo).
 *
 * Division por cero real y segura: si `S==0`, `mult=0` y
 * `FUN_080272ec(D,0)` termina llamando a `FUN_0804cdc0` (el no-op
 * "divisor 0 -> retorna 0" ya confirmado) -- probado tambien.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801155c(CpuState *cpu);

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

static const uint32_t ARRAY_A = 0x030018e0u;
static const uint32_t TABLE_BASE = 0x030018e8u; /* ARRAY_A + 8 */

/* Mismo truncamiento hacia cero que FUN_080272ec real (confirmada
 * aparte): (a*256)/b via division entera de C. Replica tambien la
 * seguridad real contra division por cero (FUN_0804cdc0 confirmada:
 * si el divisor es 0, retorna 0 en vez de crashear). */
static int32_t q8_div(int32_t a, int32_t b) {
    if (b == 0) return 0;
    return (int32_t)(((int64_t)a * 256) / b);
}

/* El valor de cada entrada de la tabla NO usa division truncada hacia
 * cero -- el pcode real hace un shift aritmetico de 8 bits (floor
 * hacia -infinito), confirmado empiricamente: para r5 negativo el
 * resultado real difiere del de una division truncada ("/256" de C
 * da -0->0 para -136, pero el shift aritmetico da floor(-136/256)=
 * -1). Replicado aqui con `>>8` sobre int32_t (igual que el propio
 * codigo generado, que usa el mismo patron `((int32_t)x)>>N` en todo
 * el proyecto). */
static int32_t asr8(int32_t v) {
    return v >> 8;
}

/* Calcula la tabla esperada siguiendo el modelo derivado
 * empiricamente. Devuelve cuantas entradas se escriben de verdad
 * (puede ser > 32 en el camino de overflow), o -1 si el camino real
 * es "skip total" (param == ARRAY_A[0] de entrada). */
static int compute_expected(int32_t param, int16_t arrayA0_before, int16_t *S_out, int32_t table_out[], int max_entries) {
    if ((int16_t)param == arrayA0_before) {
        return -1;
    }
    int32_t S = param;
    if (S > 512) S = 512;
    *S_out = (int16_t)S;
    int32_t mult = S * 15;
    int32_t D = 7936 - mult;
    int32_t step1 = q8_div(mult, D);
    int32_t bound1 = (D + 255) / 256; /* ceil(D/256), D siempre > 0 aqui */
    int n = bound1 > max_entries ? max_entries : bound1;
    for (int i = 0; i < n; i++) {
        table_out[i] = asr8((int32_t)((int64_t)i * step1));
    }
    if (bound1 <= 31) {
        int32_t step2 = q8_div(D, mult);
        for (int i = bound1; i <= 31; i++) {
            table_out[i] = asr8((int32_t)(mult + (int64_t)(i - bound1) * step2));
        }
        return 32;
    }
    return bound1; /* overflow: se escribieron bound1 (>31) bytes */
}

/* Tope de entradas que puede tener la tabla esperada.
 *
 * Tiene que ser >= el `cap` mas grande que use cualquier caso (32 mas el
 * margen de overflow). Con 64 a secas el caso de param=-600 (cap=72)
 * escribia 67 entradas en un arreglo de 64 y pisaba la pila del test: en
 * Debug caia en relleno y pasaba de casualidad, con -O2 el proceso se
 * moria. El chequeo de abajo lo convierte en un fallo visible en vez de
 * en corrupcion silenciosa. */
#define EXPECT_TABLE_MAX 128

static void run_case(const char *label, int32_t param, int16_t arrayA0_before, int overflow_margin) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08011700u | 1u;

    const int cap = 32 + overflow_margin;
    if (cap > EXPECT_TABLE_MAX) {
        printf("FAIL: %s: cap=%d no entra en EXPECT_TABLE_MAX=%d\n",
               label, cap, EXPECT_TABLE_MAX);
        g_failures++;
        return;
    }
    for (int i = 0; i < cap; i++) {
        mem_write8(TABLE_BASE + (uint32_t)i, 0xCCu);
    }
    mem_write16(ARRAY_A, (uint16_t)arrayA0_before);

    int16_t expect_S = arrayA0_before;
    int32_t expect_table[EXPECT_TABLE_MAX];
    int n = compute_expected(param, arrayA0_before, &expect_S, expect_table, cap);
    if (n < 0) n = 0; /* skip total: la tabla entera queda intacta */

    cpu.r0 = (uint32_t)param;
    func_0801155c(&cpu);

    char desc[64];
    for (int i = 0; i < n; i++) {
        snprintf(desc, sizeof(desc), "%s: tabla[%d]", label, i);
        CHECK(desc, mem_read8(TABLE_BASE + (uint32_t)i), (uint8_t)expect_table[i]);
    }
    for (int i = n; i < cap; i++) {
        snprintf(desc, sizeof(desc), "%s: tabla[%d] intacta (sentinela)", label, i);
        CHECK(desc, mem_read8(TABLE_BASE + (uint32_t)i), 0xCCu);
    }
    snprintf(desc, sizeof(desc), "%s: ARRAY_A[0] = S (con clamp)", label);
    CHECK(desc, (uint16_t)mem_read16(ARRAY_A), (uint16_t)expect_S);
    snprintf(desc, sizeof(desc), "%s: pc = lr sin bit de Thumb", label);
    CHECK(desc, cpu.pc, 0x08011700u);
    snprintf(desc, sizeof(desc), "%s: sp restaurado", label);
    CHECK(desc, cpu.sp, 0x03007f00u);
}

int main(void) {
    run_case("skip (param==ARRAY_A[0])", 100, 100, 0);
    run_case("normal sin clamp (bound1=14)", 300, 0, 0);
    run_case("clamp a 512 (bound1=1)", 600, 0, 0);
    run_case("clamp a 512, param aun mas grande", 2000, 0, 0);
    run_case("cero (division por cero segura via FUN_0804cdc0)", 0, 5, 0);

    /* Camino de overflow real: param muy negativo, bound1 > 31.
     * param=-600 da bound1=67 -- escribe bien mas alla de las 32
     * entradas nominales de la tabla (reproducido fiel, no corregido). */
    run_case("overflow real: param muy negativo (bound1=67)", -600, 0, 40);

    if (g_failures == 0) {
        printf("OK: func_0801155c construye la tabla de aceleracion de 2 tramos (incluido el overflow real con param muy negativo) y actualiza ARRAY_A[0] con clamp, igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
