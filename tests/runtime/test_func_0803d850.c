/* Test funcional de generated/func_0803d850.c: la dependencia de
 * FUN_0803d6c0 que hasta ahora solo se stubeaba (328 bytes, era la
 * ultima funcion grande pendiente de Fase 3).
 *
 * **Hallazgo real: es el manejador del protocolo JOYBUS** (el link
 * cable GBA<->GameCube), confirmado por las direcciones reales de
 * `REG_JOYCNT` (0x400010E), `REG_SIOCNT` (0x4000128), `REG_SIODATA8`
 * (0x400012A) y los numeros magicos de handshake `0xC0DE`/`0xBEEF`
 * (valores LITERALES en el pool, no inventados -- se leyeron con
 * Python de `rom/baserom.gba`). No recibe argumentos.
 *
 * Opera sobre un flag compartido de 32 bits en `0x03007334` (el MISMO
 * "addrB" ya confirmado en `FUN_0803d6c0`) con bits
 * `0x8`/`0x10`/`0x20`/`0x40`/`0x200`/`0x8000`, una posicion de
 * referencia en `0x03002188` ("ultima posicion sincronizada"), la
 * posicion actual en `*(*(0x03004280))+0x1c` (el mismo campo de
 * posicion X usado en `FUN_0800d17c`/`FUN_0800d4f0`), el struct
 * `addrC` en `0x03002CB0` (ya conocido de `FUN_0803d6c0`), y un
 * contador de ciclos de handshake en `0x03007354`.
 *
 * **Estructura (maquina de estados con loops de espera activa por
 * IRQ -- ver abajo por que no se prueban esos loops):**
 *   1. Si bit `0x40` esta LIMPIO: calcula `delta = posicion_actual -
 *      0x03002188`. Si `delta > 300` (lejos): pone bit `0x8000` y
 *      retorna `1` DE INMEDIATO. Si `delta <= 300` (cerca): entra a
 *      un loop esperando que bit `0x40` se ponga (vía IRQ del link,
 *      fuera de este codigo) -- **NO se prueba, colgaria un test
 *      aislado** (ver nota de polaridad abajo).
 *   2. Con bit `0x40` puesto: si bit `0x10` tambien esta puesto,
 *      salta directo al paso 4. Si no: entra a un loop esperando
 *      bit `0x20` (idem, espera de IRQ, NO se prueba si arranca
 *      limpio). Con bit `0x20` puesto: si `addrC.word0 == -1`, pone
 *      bits `0x8` y `0x20`; si ademas `addrC.byte5 == 0`, manda
 *      `0xC0DE` por `SIODATA8` + arranca la transferencia
 *      (`SIOCNT|=0x80`, `JOYCNT=0xC0`). Despues recalcula `delta`
 *      otra vez con la MISMA logica del paso 1.
 *   3. Con bit `0x10` puesto: limpia bits `0x10` Y `0x20`. Si bit
 *      `0x200` esta limpio, REINICIA toda la funcion desde el paso 1
 *      (NO se prueba, depende de IRQ). Si esta puesto, sigue al
 *      paso 4.
 *   4. Llama a `FUN_0803a1a4` (sin investigar, se stubea). Limpia
 *      bits `0x40` y `0x200`. Incrementa el contador de ciclos. Si
 *      `addrC.byte5 == 0`: manda `0xBEEF` por `SIODATA8` + arranca
 *      otra transferencia. Guarda la posicion actual en
 *      `0x03002188` (nuevo checkpoint). Retorna `0`.
 *
 * **Gotchas reales de TEST (no de codigo) encontrados y corregidos,
 * los tres por la MISMA causa -- asumi la polaridad de un chequeo
 * ZR sin verificar el sentido exacto del salto:**
 *   1. El chequeo de `delta` tiene la polaridad invertida de lo que
 *      parece natural: `delta<=300` (cerca) es el que ENTRA al loop
 *      de espera, `delta>300` (lejos) es el que retorna de inmediato
 *      con bit `0x8000`. El primer intento de probar esto con
 *      `delta=0` colgó el test (loop infinito real, sin arreglar el
 *      codigo -- se identificó con un harness con `timeout` antes de
 *      asumir que era un bug de verdad).
 *   2. El chequeo de `addrC.byte5` para disparar el envio de
 *      `0xC0DE`/`0xBEEF` tambien esta invertido: `byte5==0` es el
 *      que SI manda el handshake, no `byte5!=0`.
 *   3. El chequeo de bit `0x20` para entrar al bloque de envio de
 *      `0xC0DE` tambien esta invertido: bit `0x20` PUESTO es el que
 *      SALTEA el bloque (ya se mando, no reenviar), bit `0x20`
 *      LIMPIO es el que entra.
 *   Los tres se encontraron ejecutando el codigo real con un arnes
 *   descartable (con `timeout` para detectar cuelgues sin
 *   bloquear la sesion) ANTES de escribir las aserciones reales --
 *   nunca se "arreglo" el codigo generado, siempre se corrigió la
 *   hipotesis repitiendo la prueba con la polaridad correcta.
 *
 * **NO se investigan en este test** (dependen de una IRQ externa
 * para completar, no se puede simular sin inventar comportamiento):
 * los 3 loops de espera activa (paso 1 con `delta<=300`, paso 2 con
 * bit `0x20` limpio y sin `addrC.word0==-1`, paso 3 con bit `0x200`
 * limpio) y el cuerpo real de `FUN_0803a1a4`.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_0803d850(CpuState *cpu);
extern int g_0803a1a4_call_count;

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

static void reset_hw_regs(void) {
    mem_write16(0x0400012Au, 0u);
    mem_write16(0x04000128u, 0u);
    mem_write16(0x0400010Eu, 0u);
}

static int32_t call_it(void) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0x03007f00u;
    func_0803d850(&cpu);
    if (cpu.sp != 0x03007f00u) {
        printf("FAIL: sp no restaurado\n");
        g_failures++;
    }
    return (int32_t)cpu.r0;
}

int main(void) {
    int32_t r;

    mem_write32(0x03004280u, 0x030042D0u); /* puntero al bloque de estado real */

    /* Caso 1: bit0x40 limpio, posicion LEJOS (delta>300) de la
     * ultima sincronizada -> retorno inmediato con bit0x8000. */
    mem_write32(0x03007334u, 0u);
    mem_write32(0x030042D0u + 0x1Cu, 5000u);
    mem_write32(0x03002188u, 0u); /* delta = 5000 > 300 */
    r = call_it();
    CHECK("caso1: retorna 1 (lejos, sin handshake)", r, 1u);
    CHECK("caso1: bit0x8000 puesto", mem_read32(0x03007334u), 0x8000u);

    /* Caso 2: handshake completo -- bit0x40/0x10/0x200 ya puestos,
     * addrC.byte5==0 -> dispara el envio de 0xBEEF. */
    mem_write32(0x03007334u, 0x40u | 0x10u | 0x200u);
    mem_write32(0x030042D0u + 0x1Cu, 5000u);
    mem_write32(0x03002188u, 100u);
    mem_write32(0x03007354u, 10u);
    mem_write8(0x03002CB5u, 0u);
    reset_hw_regs();
    g_0803a1a4_call_count = 0;
    r = call_it();
    CHECK("caso2: retorna 0 (handshake recien completado)", r, 0u);
    CHECK("caso2: FLAGS_B queda en 0 (0x10/0x20/0x40/0x200 limpios)",
          mem_read32(0x03007334u), 0u);
    CHECK("caso2: contador de ciclos += 1", mem_read32(0x03007354u), 11u);
    CHECK("caso2: checkpoint de posicion actualizado", mem_read32(0x03002188u), 5000u);
    CHECK("caso2: FUN_0803a1a4 llamada una vez", (uint32_t)g_0803a1a4_call_count, 1u);
    CHECK("caso2: SIODATA8 = 0xBEEF (byte5==0 dispara el envio)",
          mem_read16(0x0400012Au), 0xBEEFu);
    CHECK("caso2: SIOCNT |= 0x80 (arranca la transferencia)", mem_read16(0x04000128u), 0x80u);
    CHECK("caso2: JOYCNT = 0xC0", mem_read16(0x0400010Eu), 0xC0u);

    /* Caso 2b: igual pero addrC.byte5 != 0 -> NO manda 0xBEEF. */
    mem_write32(0x03007334u, 0x40u | 0x10u | 0x200u);
    mem_write32(0x030042D0u + 0x1Cu, 5000u);
    mem_write32(0x03002188u, 100u);
    mem_write8(0x03002CB5u, 1u);
    reset_hw_regs();
    g_0803a1a4_call_count = 0;
    r = call_it();
    CHECK("caso2b: retorna 0", r, 0u);
    CHECK("caso2b: SIODATA8 NO cambia (byte5!=0, no dispara envio)",
          mem_read16(0x0400012Au), 0u);
    CHECK("caso2b: FUN_0803a1a4 igual se llama", (uint32_t)g_0803a1a4_call_count, 1u);

    /* Caso 3: bit0x40 puesto, bit0x10 Y bit0x20 limpios, posicion
     * LEJOS (evita el loop de espera de bit0x10 despues), addrC
     * word0==-1 y byte5==0 -> dispara el envio de 0xC0DE. */
    mem_write32(0x03007334u, 0x40u);
    mem_write32(0x030042D0u + 0x1Cu, 5000u);
    mem_write32(0x03002188u, 0u);
    mem_write32(0x03002CB0u, 0xFFFFFFFFu);
    mem_write8(0x03002CB5u, 0u);
    reset_hw_regs();
    r = call_it();
    CHECK("caso3: retorna 1 (lejos, tras el envio de C0DE)", r, 1u);
    CHECK("caso3: SIODATA8 = 0xC0DE", mem_read16(0x0400012Au), 0xC0DEu);
    CHECK("caso3: SIOCNT |= 0x80", mem_read16(0x04000128u), 0x80u);
    CHECK("caso3: JOYCNT = 0xC0", mem_read16(0x0400010Eu), 0xC0u);
    CHECK("caso3: FLAGS_B queda con bit0x8/0x20/0x8000 puestos (0x40 sigue puesto)",
          mem_read32(0x03007334u), 0x40u | 0x20u | 0x8u | 0x8000u);

    /* Caso 3b: igual pero addrC.word0 != -1 -> saltea TODO el bloque
     * de C0DE (ni bit0x8 ni 0x20 se ponen, nada se manda). */
    mem_write32(0x03007334u, 0x40u);
    mem_write32(0x030042D0u + 0x1Cu, 5000u);
    mem_write32(0x03002188u, 0u);
    mem_write32(0x03002CB0u, 0x1234u);
    reset_hw_regs();
    r = call_it();
    CHECK("caso3b: retorna 1", r, 1u);
    CHECK("caso3b: SIODATA8 sin cambios (bloque entero salteado)", mem_read16(0x0400012Au), 0u);
    CHECK("caso3b: FLAGS_B solo con 0x40/0x8000 (sin 0x8 ni 0x20)",
          mem_read32(0x03007334u), 0x40u | 0x8000u);

    if (g_failures == 0) {
        printf("OK: func_0803d850 implementa el handshake Joybus (GBA<->GameCube) igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
