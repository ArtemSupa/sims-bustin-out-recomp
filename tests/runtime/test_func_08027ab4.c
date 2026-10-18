/* Test funcional de generated/func_08027ab4.c: hasta ahora solo se
 * habia ASUMIDO que es un memcpy(dest,src,n) por el patron de
 * llamada en varios callers (`FUN_08046eb0`, `FUN_0803a41c`), sin
 * leer nunca su cuerpo real. Investigada aqui de punta a punta.
 *
 * **Hallazgo real: es un memcpy optimizado clasico (r0=dest, r1=src,
 * r2=cantidad de bytes), 100% auto-contenido (sin llamadas a otras
 * funciones):**
 *   - Si `dest` Y `src` estan AMBOS alineados a 4 bytes: copia
 *     `cantidad/4` words completas con `LDR`/`STR` de 32 bits, y
 *     despues copia el resto (`cantidad%4` bytes) uno por uno.
 *   - Si CUALQUIERA de los dos no esta alineado a 4: copia los
 *     `cantidad` bytes uno por uno, sin usar accesos de 32 bits en
 *     ningun momento (evita un acceso desalineado real de hardware).
 *   - `cantidad == 0`: no copia nada (el camino rapido saltea
 *     directo al tramo de bytes sueltos, que tambien queda vacio).
 *
 * Confirma la hipotesis de memcpy usada (sin verificar) en varios
 * tests anteriores de esta sesion.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08027ab4(CpuState *cpu);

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

static void fill_pattern(uint32_t addr, uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) {
        mem_write8(addr + i, (uint8_t)(0x10u + i));
    }
}

static void fill_sentinel(uint32_t addr, uint32_t n, uint8_t value) {
    uint32_t i;
    for (i = 0; i < n; i++) {
        mem_write8(addr + i, value);
    }
}

static int copy_matches(uint32_t dest, uint32_t src, uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) {
        if (mem_read8(dest + i) != mem_read8(src + i)) {
            return 0;
        }
    }
    return 1;
}

int main(void) {
    CpuState cpu;

    /* Caso 1: dest Y src alineados a 4, cantidad=11 (2 words + 3
     * bytes sueltos) -- ejercita el loop de words Y el de bytes de
     * cola. Guardas de 0xAA antes/despues para confirmar que copia
     * EXACTO 11 bytes, ni uno mas. */
    {
        const uint32_t src = 0x03003000u;
        const uint32_t dest = 0x03003100u;
        const uint32_t n = 11u;

        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        fill_sentinel(dest - 4u, n + 8u, 0xAAu);
        fill_pattern(src, n);

        cpu.r0 = dest;
        cpu.r1 = src;
        cpu.r2 = n;
        func_08027ab4(&cpu);

        CHECK("caso1 (alineado): contenido copiado byte a byte",
              copy_matches(dest, src, n), 1u);
        CHECK("caso1: guarda ANTES del destino intacta", mem_read8(dest - 1u), 0xAAu);
        CHECK("caso1: guarda DESPUES del destino intacta", mem_read8(dest + n), 0xAAu);
        CHECK("caso1: sp restaurado", cpu.sp, 0x03007f00u);
    }

    /* Caso 2: dest desalineado (termina en ...201, no multiplo de 4),
     * src SI alineado -- fuerza el camino byte-a-byte completo (no
     * alcanza con que uno de los dos este alineado). cantidad=5. */
    {
        const uint32_t src = 0x03003300u;
        const uint32_t dest = 0x03003401u;
        const uint32_t n = 5u;

        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        fill_sentinel(dest - 4u, n + 8u, 0xBBu);
        fill_pattern(src, n);

        cpu.r0 = dest;
        cpu.r1 = src;
        cpu.r2 = n;
        func_08027ab4(&cpu);

        CHECK("caso2 (dest desalineado): contenido copiado byte a byte",
              copy_matches(dest, src, n), 1u);
        CHECK("caso2: guarda ANTES del destino intacta", mem_read8(dest - 1u), 0xBBu);
        CHECK("caso2: guarda DESPUES del destino intacta", mem_read8(dest + n), 0xBBu);
        CHECK("caso2: sp restaurado", cpu.sp, 0x03007f00u);
    }

    /* Caso 3: cantidad=0 -- no copia nada, el destino queda intacto. */
    {
        const uint32_t src = 0x03003500u;
        const uint32_t dest = 0x03003600u;

        memset(&cpu, 0, sizeof(cpu));
        cpu.sp = 0x03007f00u;
        fill_sentinel(dest, 4u, 0xCCu);
        fill_pattern(src, 4u);

        cpu.r0 = dest;
        cpu.r1 = src;
        cpu.r2 = 0u;
        func_08027ab4(&cpu);

        CHECK("caso3 (cantidad=0): destino intacto", mem_read8(dest), 0xCCu);
        CHECK("caso3: sp restaurado", cpu.sp, 0x03007f00u);
    }

    if (g_failures == 0) {
        printf("OK: func_08027ab4 es un memcpy real (rapido por words si dest/src alineados a 4, byte a byte si no) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
