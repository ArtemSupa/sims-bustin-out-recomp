/* Test funcional de generated/func_0801f854.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia. **Hallazgo real muy
 * importante** (sin dependencias, 100% auto-contenida, solo
 * escrituras de memoria): esta es la funcion que responde DOS
 * preguntas pendientes desde Fase 1/3 (ver docs/HARDWARE.md):
 *
 *   1) `*(0x03004280) = 0x030042D0` -- instala el puntero de estado
 *      global que usan `main`, `FUN_08027cac` y los handlers de IRQ.
 *   2) Dispara una transferencia DMA3 real: `DMA3SAD=0x08000160`
 *      (la direccion del vector de interrupcion instalado en el
 *      arranque, ver test_func_080000c0.c), `DMA3DAD=0x03001BA0`
 *      (`_user_irq_handler`), `DMA3CNT=0x84000080` (128 words = 512
 *      bytes, modo 32-bit, enable) -- **este es el mecanismo real que
 *      copia el manejador maestro de IRQ a IWRAM**, un rango que la
 *      copia grande de `FUN_080000ec` (5552 bytes, hasta 0x030015B0)
 *      NO cubre (`0x03001BA0` cae despues de ese rango).
 *   3) `*(0x03007FFC) = 0x03001BA0` -- RE-instala el vector de
 *      interrupcion para que apunte directo al handler YA copiado a
 *      IWRAM (antes apuntaba al trampolin temporal de ROM
 *      `0x08000160` instalado en el arranque).
 *   4) Otra transferencia DMA3: `DMA3SAD=0x08053558`,
 *      `DMA3DAD=0x03004290` (la tabla de 13 sub-handlers de IRQ),
 *      `DMA3CNT=0x8400000D` (13 words = 52 bytes = exactamente el
 *      tamaño de la tabla de 13 slots) -- **este es el mecanismo real
 *      que puebla la tabla de sub-handlers de IRQ**, el otro pendiente
 *      histórico de Fase 1/3.
 *
 * No se simula el EFECTO de las transferencias DMA (eso es Fase 4,
 * runtime real) -- solo se verifica que los registros de DMA3 reciben
 * los valores reales y correctos, igual que main()/REG_WAITCNT antes.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0801f854(CpuState *cpu);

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
    memset(&cpu, 0, sizeof(cpu));
    cpu.lr = 0x08010000u;

    func_0801f854(&cpu);

    CHECK("instala el puntero de estado global: 0x03004280 = 0x030042D0",
          mem_read32(0x03004280u), 0x030042d0u);

    CHECK("re-instala el vector de IRQ: 0x03007FFC = 0x03001BA0 (ya en IWRAM)",
          mem_read32(0x03007ffcu), 0x03001ba0u);

    /* Los registros de DMA3 (0x040000D4/D8/DC) se escriben DOS veces en
     * esta funcion -- la primera vez con los parametros de la copia de
     * _user_irq_handler (SAD=0x08000160, DAD=0x03001BA0, CNT=0x84000080),
     * la segunda con los de la tabla de sub-handlers (ver el comentario
     * de arriba). Como ambas escrituras van a la MISMA direccion, solo
     * el segundo set queda observable al final -- se verifico el
     * primero por separado leyendo el .c generado linea por linea
     * (no hay forma de verificarlo en runtime sin instrumentar, porque
     * esta funcion no tiene ninguna llamada ni rama donde "pausar"). */
    CHECK("DMA3SAD final = 0x08053558 (fuente de la tabla de sub-handlers)",
          mem_read32(0x040000d4u), 0x08053558u);
    CHECK("DMA3DAD final = 0x03004290 (tabla de 13 sub-handlers de IRQ)",
          mem_read32(0x040000d8u), 0x03004290u);
    CHECK("DMA3CNT final = 0x8400000D (13 words/52 bytes, 32-bit, enable)",
          mem_read32(0x040000dcu), 0x8400000du);

    if (g_failures == 0) {
        printf("OK: func_0801f854 instala el puntero de estado global y dispara las dos transferencias DMA3 reales\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
