/* Test funcional de generated/func_0801f168.c: la función de lectura
 * de pad (342 bytes), investigada a fondo esta sesión después de
 * quedar deferida. Cubre dos de sus tres caminos -- el "deshabilitado"
 * y el "simple" (sin link de GameCube) -- con test funcional real.
 *
 * **NO se cubre el camino "multi-pad"** (cuando el byte en
 * `*(0x030040E0+0x30)` es `>= 2`): carga 7 punteros y un loop
 * considerablemente más complejo, sin investigar todavía. Queda
 * documentado en `docs/HARDWARE.md` como pendiente explícito -- no se
 * fuerza un test de esa rama sin la misma verificación línea por línea
 * que el resto de esta sesión.
 *
 * Estructura confirmada de los dos caminos que SÍ se prueban:
 *
 *   1) Si `*(0x03004258)` (16 bits) es distinto de cero: solo llama a
 *      `FUN_0801f0e4` (sin investigar, se stubea) y retorna.
 *
 *   2) Si es cero, lee el byte en `*(0x030040E0+0x30)` = `*(0x03004110)`:
 *      - Si es `>= 2`: camino multi-pad (NO probado aquí).
 *      - Si es `<= 1` (se prueba con `0`): camino simple:
 *        a) `*(0x03004270) = *(0x03004220)` (guarda el "down" del
 *           frame anterior, slot A)
 *        b) `*(0x03004220) = REG_KEYINPUT ^ 0x3FF` (invierte
 *           activo-bajo a activo-alto -> "down" actual, slot A)
 *        c) `*(0x03004228) = down_actual & (down_actual ^ down_anterior_A)`
 *           ("recién presionado", relativo a A)
 *        d) `*(0x03004230) = down_anterior_A & (down_actual ^ down_anterior_A)`
 *           ("recién soltado", relativo a A)
 *        e) `*(0x03004248) = *(0x03004238)` (guarda el valor anterior
 *           del slot C, antes de actualizarlo)
 *        f) `*(0x03004238) = down_actual` (slot C se sincroniza con A)
 *        g) `*(0x03004250) = down_actual & (down_actual ^ down_anterior_C)`
 *           ("recién presionado", relativo a C -- independiente de A)
 *        h) `*(0x03004218) = down_anterior_C & (down_actual ^ down_anterior_C)`
 *           ("recién soltado", relativo a C)
 *        i) lee el byte en `*(0x030040E0+0x31)` = `*(0x03004111)` como
 *           índice (`0` o `1`) hacia `*(0x03004220 + índice*2)` --
 *           se prueba con índice `0`, que relee el `down_actual` recién
 *           escrito en el paso (b) -- y si el resultado enmascarado con
 *           `0x3FF` es distinto de cero, resetea un contador de
 *           inactividad en `*(0x03004240)` a `0`; si es cero (ningún
 *           botón), lo incrementa en 1.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f168(CpuState *cpu);
extern int g_func_0801f0e4_call_count;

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

static const uint32_t ADDR_DISABLED_FLAG = 0x03004258u;
static const uint32_t ADDR_MODE_BYTE = 0x03004110u;      /* *(0x030040E0+0x30) */
static const uint32_t ADDR_SLOT_BYTE = 0x03004111u;      /* *(0x030040E0+0x31) */
static const uint32_t ADDR_HIST_A = 0x03004270u;
static const uint32_t ADDR_SLOT_A = 0x03004220u;         /* "down" actual, slot A */
static const uint32_t ADDR_PRESSED_A = 0x03004228u;
static const uint32_t ADDR_RELEASED_A = 0x03004230u;
static const uint32_t ADDR_HIST_B = 0x03004248u;
static const uint32_t ADDR_SLOT_C = 0x03004238u;
static const uint32_t ADDR_PRESSED_C = 0x03004250u;
static const uint32_t ADDR_RELEASED_C = 0x03004218u;
static const uint32_t ADDR_IDLE_COUNTER = 0x03004240u;
static const uint32_t KEYINPUT = 0x04000130u;

static void setup_common(CpuState *cpu) {
    memset(cpu, 0, sizeof(*cpu));
    cpu->sp = 0x03007f00u;
    g_func_0801f0e4_call_count = 0;
    mem_write16(ADDR_DISABLED_FLAG, 0u); /* pad habilitado */
    mem_write8(ADDR_MODE_BYTE, 0u);      /* camino simple, no multi-pad */
    mem_write8(ADDR_SLOT_BYTE, 0u);      /* slot 0 para el contador de inactividad */
}

int main(void) {
    CpuState cpu;

    /* Caso 1: pad deshabilitado -- solo llama a FUN_0801f0e4 */
    setup_common(&cpu);
    mem_write16(ADDR_DISABLED_FLAG, 1u);
    func_0801f168(&cpu);
    CHECK("deshabilitado: llama a FUN_0801f0e4 una vez", (uint32_t)g_func_0801f0e4_call_count, 1u);
    CHECK("deshabilitado: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 2: camino simple, boton A presionado -> resetea el contador de inactividad */
    setup_common(&cpu);
    mem_write16(KEYINPUT, 0x3feu);          /* boton A (bit0) presionado, activo-bajo */
    mem_write16(ADDR_SLOT_A, 0x000u);       /* nada estaba presionado el frame anterior (slot A) */
    mem_write16(ADDR_SLOT_C, 0x002u);       /* boton B estaba presionado segun el historial del slot C */
    mem_write16(ADDR_IDLE_COUNTER, 999u);   /* valor previo, debe quedar en 0 */
    func_0801f168(&cpu);

    CHECK("caso 2: historial A guarda el down anterior (0)", mem_read16(ADDR_HIST_A), 0x000u);
    CHECK("caso 2: slot A = down actual (boton A, bit0)", mem_read16(ADDR_SLOT_A), 0x001u);
    CHECK("caso 2: pressed_A = boton A recien presionado", mem_read16(ADDR_PRESSED_A), 0x001u);
    CHECK("caso 2: released_A = nada soltado", mem_read16(ADDR_RELEASED_A), 0x000u);
    CHECK("caso 2: historial B guarda el down anterior de C (boton B)", mem_read16(ADDR_HIST_B), 0x002u);
    CHECK("caso 2: slot C se sincroniza con el down actual", mem_read16(ADDR_SLOT_C), 0x001u);
    CHECK("caso 2: pressed_C = boton A recien presionado (relativo a C)", mem_read16(ADDR_PRESSED_C), 0x001u);
    CHECK("caso 2: released_C = boton B soltado (relativo a C)", mem_read16(ADDR_RELEASED_C), 0x002u);
    CHECK("caso 2: contador de inactividad resetea a 0 (hay boton presionado)",
          mem_read16(ADDR_IDLE_COUNTER), 0u);
    CHECK("caso 2: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 3: camino simple, sin botones -> incrementa el contador de inactividad */
    setup_common(&cpu);
    mem_write16(KEYINPUT, 0x3ffu);          /* nada presionado (activo-bajo, todo en 1) */
    mem_write16(ADDR_SLOT_A, 0x001u);       /* boton A estaba presionado el frame anterior */
    mem_write16(ADDR_SLOT_C, 0x004u);       /* boton C (bit2) estaba presionado segun el slot C */
    mem_write16(ADDR_IDLE_COUNTER, 41u);
    func_0801f168(&cpu);

    CHECK("caso 3: historial A guarda el down anterior (boton A)", mem_read16(ADDR_HIST_A), 0x001u);
    CHECK("caso 3: slot A = down actual (0, nada presionado)", mem_read16(ADDR_SLOT_A), 0x000u);
    CHECK("caso 3: pressed_A = 0 (nada nuevo)", mem_read16(ADDR_PRESSED_A), 0x000u);
    CHECK("caso 3: released_A = boton A soltado", mem_read16(ADDR_RELEASED_A), 0x001u);
    CHECK("caso 3: historial B guarda el down anterior de C (boton C)", mem_read16(ADDR_HIST_B), 0x004u);
    CHECK("caso 3: slot C se sincroniza con el down actual (0)", mem_read16(ADDR_SLOT_C), 0x000u);
    CHECK("caso 3: pressed_C = 0", mem_read16(ADDR_PRESSED_C), 0x000u);
    CHECK("caso 3: released_C = boton C soltado (relativo a C)", mem_read16(ADDR_RELEASED_C), 0x004u);
    CHECK("caso 3: contador de inactividad incrementa (41 -> 42, sin botones)",
          mem_read16(ADDR_IDLE_COUNTER), 42u);
    CHECK("caso 3: sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0801f168 (lectura de pad) procesa los caminos deshabilitado y simple igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
