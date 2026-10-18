/* Test funcional de generated/func_08025c0c.c: esta es `main` -- la
 * direccion real a la que salta FUN_080000ec al terminar el arranque (ver
 * test_func_080000ec.c). Hace tres cosas, en este orden:
 *
 *   1) Configura REG_WAITCNT (0x04000204): lee, aplica mascara 0xFFE3 y
 *      OR 0x4014 -- la configuracion clasica de wait-states + prefetch
 *      buffer del AGB SDK (3,1 ciclos en WS0 + prefetch habilitado).
 *   2) Llama a 29 funciones de inicializacion de subsistema, en un orden
 *      fijo -- la mayoria sin argumentos, pero tres reciben uno relevante
 *      en r0: FUN_0803e448(5), FUN_0803e460(1) (ambas escriben/activan
 *      flags via punteros fijos, ver docs/HARDWARE.md) y FUN_0801f8ec
 *      (0x0801f9e5 -- un puntero a funcion Thumb, probablemente registro
 *      de un callback/handler; NO se limpia el bit de Thumb aca porque es
 *      un dato que se pasa como argumento, no un destino de salto).
 *   3) Entra a un bucle infinito (el main loop real de GBA, nunca
 *      retorna) que usa un puntero en IWRAM fijo (0x03004280 -- a pocos
 *      bytes de la tabla de sub-handlers de IRQ en 0x03004290, ver
 *      docs/HARDWARE.md) hacia un struct de estado con un contador
 *      "target" (+0x1c) y "current" (+0x20): si la diferencia absoluta
 *      supera un tope leido de 0x0300430c (fijado a 2 en la
 *      inicializacion), llama a FUN_08027cac (probablemente una espera de
 *      VBlank) y actualiza current=target; siempre llama a FUN_0804c8ec
 *      una vez por vuelta.
 *
 * Como `main` jamas retorna, este test usa tests/runtime/
 * main_subsystem_stubs.c (dobles de las 29+2 funciones que `main` llama
 * DIRECTO, no via dispatch_call) con una salida de arnes de prueba via
 * setjmp/longjmp en el stub de FUN_0804c8ec, despues de un numero fijo de
 * vueltas -- ver el comentario en ese archivo. No se prueba el
 * comportamiento de ninguna de esas 31 funciones aca, solo la logica
 * PROPIA de `main` (orden de llamadas, lecturas/escrituras de literal
 * pool, aritmetica del bucle de catch-up).
 *
 * El escenario inicial (target=10, current=0, tope=2) fue elegido para
 * que el primer paso del bucle entre SIEMPRE por la rama de catch-up
 * (delta=10 > tope=2): esto hace que la secuencia de llamadas dentro del
 * bucle sea 100% determinista y se pueda verificar exacta (ver el detalle
 * paso a paso en docs/DECISIONS.md).
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <setjmp.h>

#include "cpu.h"
#include "bus.h"

extern void func_08025c0c(CpuState *cpu);

extern uint32_t g_main_call_history[];
extern int g_main_call_count;
extern uint32_t g_arg_0803e448;
extern uint32_t g_arg_0803e460;
extern uint32_t g_arg_0801f8ec;
extern int g_loop_0804c8ec_count;
extern int g_loop_08027cac_count;
extern int g_loop_escape_after;
extern jmp_buf g_loop_escape;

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

static const uint32_t EXPECTED_HISTORY[] = {
    /* Fase de inicializacion (29 llamadas, orden exacto del p-code) */
    0x080393d4u, 0x080350a4u, 0x0801f854u, 0x08027830u, 0x0801adf8u,
    0x08044fa0u, 0x08037c0cu, 0x08027d54u, 0x08047724u, 0x0800109cu,
    0x0800d564u, 0x080116b4u, 0x08016a48u, 0x0801bafcu, 0x0802ce7cu,
    0x08030338u, 0x08039184u, 0x08039e78u, 0x0802b11cu, 0x0803530cu,
    0x0801f304u, 0x080458b8u, 0x0800ad04u, 0x0803e448u, 0x0803e460u,
    0x08041244u, 0x0801f8a8u, 0x0801f8ecu, 0x08046eb0u,
    /* Bucle principal: pasada 1 (catch-up, delta=10 > tope=2),
     * pasada 2 (ya sin catch-up, delta=0), pasada 3 (corta por la salida
     * de arnes de prueba antes de poder re-evaluar) */
    0x08027cacu, 0x0804c8ecu,
    0x08027cacu, 0x0804c8ecu,
    0x0804c8ecu,
};
#define EXPECTED_HISTORY_COUNT (sizeof(EXPECTED_HISTORY) / sizeof(EXPECTED_HISTORY[0]))

int main(void) {
    static CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));

    g_main_call_count = 0;
    g_arg_0803e448 = 0;
    g_arg_0803e460 = 0;
    g_arg_0801f8ec = 0;
    g_loop_0804c8ec_count = 0;
    g_loop_08027cac_count = 0;
    g_loop_escape_after = 3;

    const uint32_t struct_addr = 0x03005000u;
    const uint32_t state_ptr_slot = 0x03004280u; /* ver docs/HARDWARE.md */
    const uint32_t waitcnt_addr = 0x04000204u;

    mem_write32(state_ptr_slot, struct_addr);
    mem_write32(struct_addr + 0x1cu, 10u); /* target */
    mem_write32(struct_addr + 0x20u, 0u);  /* current */
    mem_write16(waitcnt_addr, 0x8306u); /* valor inicial arbitrario */

    cpu.sp = 0x03007f00u;

    if (setjmp(g_loop_escape) == 0) {
        func_08025c0c(&cpu);
        printf("FAIL: func_08025c0c retorno (no deberia pasar nunca)\n");
        g_failures++;
    }

    CHECK("WAITCNT final = (inicial & 0xFFE3) | 0x4014",
          mem_read16(waitcnt_addr), (0x8306u & 0xFFE3u) | 0x4014u);
    CHECK("0x03004310 = 0 (flag de modo, visto en el literal pool)",
          mem_read32(0x03004310u), 0u);
    CHECK("0x0300430c = 2 (tope de catch-up del bucle principal)",
          mem_read32(0x0300430cu), 2u);
    CHECK("FUN_0803e448 recibe 5", g_arg_0803e448, 5u);
    CHECK("FUN_0803e460 recibe 1", g_arg_0803e460, 1u);
    CHECK("FUN_0801f8ec recibe 0x0801F9E5 (puntero a callback, bit Thumb sin limpiar -- es dato, no destino de salto)",
          g_arg_0801f8ec, 0x0801f9e5u);

    CHECK("cantidad total de llamadas (29 de init + 5 del bucle)",
          (uint32_t)g_main_call_count, EXPECTED_HISTORY_COUNT);
    if ((uint32_t)g_main_call_count == EXPECTED_HISTORY_COUNT) {
        for (uint32_t i = 0; i < EXPECTED_HISTORY_COUNT; i++) {
            if (g_main_call_history[i] != EXPECTED_HISTORY[i]) {
                printf("FAIL: orden de llamada #%u (obtenido=0x%08X, esperado=0x%08X)\n",
                       i, g_main_call_history[i], EXPECTED_HISTORY[i]);
                g_failures++;
            }
        }
    }

    CHECK("FUN_08027cac llamado 2 veces (catch-up + re-chequeo)",
          (uint32_t)g_loop_08027cac_count, 2u);
    CHECK("FUN_0804c8ec llamado 3 veces (== salida de arnes de prueba)",
          (uint32_t)g_loop_0804c8ec_count, 3u);
    CHECK("current (struct+0x20) quedo igualado a target (10) tras el catch-up",
          mem_read32(struct_addr + 0x20u), 10u);

    if (g_failures == 0) {
        printf("OK: func_08025c0c (main) inicializa y entra al bucle principal igual que el hardware real\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
