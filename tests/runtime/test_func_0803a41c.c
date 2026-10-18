/* Test funcional de generated/func_0803a41c.c: una de las dos
 * dependencias de `FUN_0803d6c0` que habia quedado sin probar por
 * depender de un slot de stack (sp+4) que ese caller especifico no
 * inicializaba -- investigada aqui de forma AISLADA, con sus propios
 * registros de entrada controlados, sin pasar por ese caller ambiguo.
 *
 * **Hallazgo real:** recibe `r0` como un "indice de accion" de 1 a 13
 * (1-indexado). Incrementa SIEMPRE un contador de byte en `0x03007300`
 * y llena un struct LOCAL de 12 bytes en el stack (limpiado primero
 * con `FUN_08027a48(ptr,0,0xc)` -- mismo patron memset ya visto en
 * `FUN_0801adf8`), cuyo primer byte es el indice recibido:
 *   - Si `(indice-1)` cae en `[0,12]` (indice valido 1..13): calcula
 *     `tabla[indice-1]` (tabla real de 13 punteros a funcion en ROM,
 *     justo despues del propio literal pool en `0x803a454`) y hace
 *     TAIL-DISPATCH directo ahi via `dispatch_call` -- **nunca
 *     restaura `sp` ni hace pop de `r4`/`r5` antes de saltar**, a
 *     diferencia del camino normal. Esto implica que el handler
 *     despachado hereda el stack SIN limpiar, con acceso todavia
 *     valido a los argumentos originales `r1`/`r2` guardados en
 *     `[sp+0]`/`[sp+4]` -- una convencion de llamada compartida entre
 *     los 13 handlers de esta tabla, no investigada mas a fondo (se
 *     documenta el hallazgo, no se persigue ninguno de los 13
 *     handlers).
 *   - Si el indice es invalido (`0` o `>13`): entra a la rama de
 *     "fallback" -- relee el MISMO contador de `0x03007300` (ya
 *     incrementado) como segundo byte del struct local, llama a
 *     `FUN_08027ab4(0x030072f0, puntero_local, 0xc)` (patron memcpy,
 *     mismo visto en `FUN_08046eb0`) copiando el struct local a un
 *     buffer fijo, y hace `OR 0x40` sobre el MISMO flag compartido de
 *     `0x03004310` que ya aparece en `FUN_08027cac`/`FUN_0803d6c0` --
 *     un bit nuevo de ese campo, no confirmado antes. Esta rama SI
 *     restaura `sp`/`r4`/`r5` y retorna con un `return;` C directo --
 *     el heuristico de deteccion del idiom "pop {r4,r5,lr-restaurado}"
 *     SI lo reconocio correctamente aqui (a diferencia de lo que
 *     asumi al derivar el test la primera vez, ver mas abajo).
 *
 * Ningun dato se inventa: la tabla de 13 punteros y los 3 literales de
 * la rama de fallback se leyeron con Python directo de
 * `rom/baserom.gba`.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803a41c(CpuState *cpu);

extern int g_08027a48_call_count;
extern uint32_t g_08027a48_arg_r0;
extern uint32_t g_08027a48_arg_r1;
extern uint32_t g_08027a48_arg_r2;

extern int g_08027ab4_call_count;
extern uint32_t g_08027ab4_arg_r0;
extern uint32_t g_08027ab4_arg_r1;
extern uint32_t g_08027ab4_arg_r2;

extern uint32_t g_last_dispatch_target;
extern int g_dispatch_call_count;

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
    CpuState cpu;

    /* Caso 1: indice=2 (valido, 1..13) -> tail-dispatch a tabla[1],
     * valor REAL leido de la ROM (0x803a498). sp NO se restaura. */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08012341u; /* no deberia usarse en este camino */
    cpu.r0 = 2u;
    cpu.r1 = 0x1111u;
    cpu.r2 = 0x2222u;
    g_08027a48_call_count = 0;
    g_08027ab4_call_count = 0;
    g_dispatch_call_count = 0;
    mem_write8(0x03007300u, 5u);

    func_0803a41c(&cpu);

    CHECK("caso1: contador 0x03007300 incrementado", mem_read8(0x03007300u), 6u);
    CHECK("caso1: FUN_08027a48 (memset) llamado una vez", (uint32_t)g_08027a48_call_count, 1u);
    CHECK("caso1: memset arg r0 = puntero local (sp-24)", g_08027a48_arg_r0, 0x03007ee8u);
    CHECK("caso1: memset arg r1 = 0", g_08027a48_arg_r1, 0u);
    CHECK("caso1: memset arg r2 = 0xc", g_08027a48_arg_r2, 0x0cu);
    CHECK("caso1: struct local[0] = indice recibido", mem_read8(0x03007ee8u), 2u);
    CHECK("caso1: dispatch_call llamado una vez (tail-dispatch a la tabla)",
          (uint32_t)g_dispatch_call_count, 1u);
    CHECK("caso1: destino = tabla[indice-1] real de la ROM (0x803a498)",
          g_last_dispatch_target, 0x0803a498u);
    CHECK("caso1: FUN_08027ab4 (memcpy) NO llamado en el camino valido",
          (uint32_t)g_08027ab4_call_count, 0u);
    CHECK("caso1: sp NO se restaura (tail-dispatch sin limpiar stack)",
          cpu.sp, 0x03007ee0u);

    /* Caso 2: indice=0 (invalido) -> rama de fallback: memcpy al
     * buffer fijo 0x030072f0, OR 0x40 sobre el flag compartido
     * 0x03004310, sp SI se restaura, y retorna via otro dispatch_call
     * genuino al lr original. */
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    cpu.lr = 0x08012341u;
    cpu.r0 = 0u;
    g_08027a48_call_count = 0;
    g_08027ab4_call_count = 0;
    g_dispatch_call_count = 0;
    mem_write8(0x03007300u, 5u);
    mem_write32(0x03004310u, 0x80u);

    func_0803a41c(&cpu);

    CHECK("caso2: contador 0x03007300 incrementado (misma logica, siempre corre)",
          mem_read8(0x03007300u), 6u);
    CHECK("caso2: struct local[0] = indice recibido (0)", mem_read8(0x03007ee8u), 0u);
    CHECK("caso2: struct local[1] = contador YA incrementado (releido de 0x03007300)",
          mem_read8(0x03007ee9u), 6u);
    CHECK("caso2: FUN_08027ab4 (memcpy) llamado una vez", (uint32_t)g_08027ab4_call_count, 1u);
    CHECK("caso2: memcpy arg r0 = buffer fijo 0x030072f0", g_08027ab4_arg_r0, 0x030072f0u);
    CHECK("caso2: memcpy arg r1 = puntero del struct local", g_08027ab4_arg_r1, 0x03007ee8u);
    CHECK("caso2: memcpy arg r2 = 0xc", g_08027ab4_arg_r2, 0x0cu);
    CHECK("caso2: 0x03004310 |= 0x40 (bit nuevo de este flag compartido)",
          mem_read32(0x03004310u), 0xc0u);
    CHECK("caso2: dispatch_call NO se llama -- el pop{r4,r5,lr}+bx final SI se "
          "reconocio como el idiom de retorno (return; C directo, no un segundo "
          "salto indirecto como asumi al principio)",
          (uint32_t)g_dispatch_call_count, 0u);
    CHECK("caso2: sp SI se restaura en este camino", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_0803a41c despacha via tabla (indice valido) o hace fallback con memcpy+flag (indice invalido) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
