/* Test funcional de generated/func_08027a48.c: hasta ahora solo se
 * habia ASUMIDO que es un memset(dest,valor,cantidad) por el patron
 * de llamada en varios callers (`FUN_0801adf8`, `FUN_0803a41c`), sin
 * leer nunca su cuerpo real. Investigada aqui de punta a punta.
 *
 * **Hallazgo real: es un memset optimizado clasico (r0=dest,
 * r1=valor, r2=cantidad de bytes), 100% auto-contenido:**
 *   - Si `dest` NO esta alineado a 4 bytes: primero escribe byte a
 *     byte un "prefijo" de `min(4-(dest&3), cantidad)` bytes hasta
 *     alcanzar alineacion de 4 (o hasta agotar `cantidad`, si es
 *     chica, sin pasarse de alineacion).
 *   - Con el resto ya alineado: arma una palabra de 32 bits
 *     repitiendo el BYTE BAJO de `valor` en sus 4 bytes (solo importa
 *     el byte bajo, igual que el `memset` real de C), y escribe
 *     `resto/4` words completas de una.
 *   - Escribe los `resto%4` bytes finales uno por uno.
 *   - Devuelve `dest` original en `r0` (convencion real de `memset`).
 *
 * **Gotcha real encontrado escribiendo este test (bug de TEST, no de
 * codigo):** el truco de ARM para armar la palabra de relleno
 * (`r6<<8|r6`, despues `<<16|r1`) SOLO produce el byte repetido
 * correctamente si los bytes ALTOS de `valor` (r1) ya vienen en cero
 * (zero-extendido) -- no es un "memset" generico que ignora los bytes
 * altos como el de C. El primer intento de este test pasaba
 * `valor=0x1234AB` (basura en los bytes altos) y el resultado daba
 * `0xBFBFBFAB` en vez de `0xABABABAB`. Los DOS callers reales
 * conocidos (`FUN_0801adf8`, `FUN_0803a41c`) siempre pasan `r1=0`, asi
 * que esto nunca se manifiesta en la ROM real -- se corrigio el test
 * para pasar valores ya zero-extendidos (`0x000000AB`, etc.), no el
 * codigo generado (que es fiel al p-code real).
 *
 * Confirma la hipotesis usada (sin verificar) en varios tests
 * anteriores de esta sesion.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027a48(CpuState *cpu);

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

static void fill_sentinel(uint32_t addr, uint32_t n, uint8_t value) {
    uint32_t i;
    for (i = 0; i < n; i++) {
        mem_write8(addr + i, value);
    }
}

static int all_bytes_equal(uint32_t addr, uint32_t n, uint8_t value) {
    uint32_t i;
    for (i = 0; i < n; i++) {
        if (mem_read8(addr + i) != value) {
            return 0;
        }
    }
    return 1;
}

int main(void) {
    CpuState cpu;

    /* Caso 1: dest desalineado (termina en ...001, offset 1, le
     * faltan 3 bytes para alinear), cantidad=14 -> 3 de prefijo + 2
     * words completas (8 bytes) + 3 de cola = 14. Ejercita los TRES
     * tramos. Valor 0xAB zero-extendido (ver gotcha arriba: los bytes
     * altos de r1 TIENEN que venir en cero para que el truco de
     * broadcast funcione, igual que en los callers reales). */
    {
        const uint32_t dest = 0x03003001u;
        const uint32_t n = 14u;

        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        fill_sentinel(dest - 4u, n + 8u, 0xCCu);

        cpu.r0 = dest;
        cpu.r1 = 0x000000ABu;
        cpu.r2 = n;
        func_08027a48(&cpu);

        CHECK("caso1 (desalineado): los 14 bytes quedan en el byte bajo (0xAB)",
              all_bytes_equal(dest, n, 0xABu), 1u);
        CHECK("caso1: guarda ANTES del destino intacta", mem_read8(dest - 1u), 0xCCu);
        CHECK("caso1: guarda DESPUES del destino intacta", mem_read8(dest + n), 0xCCu);
        CHECK("caso1: r0 devuelve el dest original", cpu.r0, dest);
        CHECK("caso1: sp restaurado", cpu.sp, 0x03007f00u);
    }

    /* Caso 2: dest YA alineado a 4 -> saltea el prefijo por completo.
     * cantidad=10 -> 2 words (8 bytes) + 2 de cola. */
    {
        const uint32_t dest = 0x03003100u;
        const uint32_t n = 10u;

        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        fill_sentinel(dest - 4u, n + 8u, 0xDDu);

        cpu.r0 = dest;
        cpu.r1 = 0x7Fu;
        cpu.r2 = n;
        func_08027a48(&cpu);

        CHECK("caso2 (alineado): los 10 bytes quedan en 0x7F",
              all_bytes_equal(dest, n, 0x7Fu), 1u);
        CHECK("caso2: guarda ANTES del destino intacta", mem_read8(dest - 1u), 0xDDu);
        CHECK("caso2: guarda DESPUES del destino intacta", mem_read8(dest + n), 0xDDu);
        CHECK("caso2: sp restaurado", cpu.sp, 0x03007f00u);
    }

    /* Caso 3: dest desalineado por 1 (necesitaria 3 de prefijo), pero
     * cantidad=2 es MENOR que el prefijo necesario -> el prefijo se
     * acota a `cantidad`, nunca escribe words ni se pasa de 2 bytes. */
    {
        const uint32_t dest = 0x03003201u;
        const uint32_t n = 2u;

        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        fill_sentinel(dest - 4u, n + 8u, 0xEEu);

        cpu.r0 = dest;
        cpu.r1 = 0x55u;
        cpu.r2 = n;
        func_08027a48(&cpu);

        CHECK("caso3 (cantidad < prefijo necesario): escribe EXACTO 2 bytes",
              all_bytes_equal(dest, n, 0x55u), 1u);
        CHECK("caso3: no se paso de los 2 bytes pedidos", mem_read8(dest + n), 0xEEu);
        CHECK("caso3: sp restaurado", cpu.sp, 0x03007f00u);
    }

    if (g_failures == 0) {
        printf("OK: func_08027a48 es un memset real (prefijo de alineacion + words + cola) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
