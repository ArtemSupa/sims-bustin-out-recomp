/* Dobles de prueba para las ~31 funciones que `main` (FUN_08025c0c) llama
 * DIRECTO (no via dispatch_call -- son CALL a direccion conocida, Ghidra
 * las resolvio todas de forma estatica). Permiten probar la logica PROPIA
 * de `main` (orden de inicializacion, los literal pools que lee/escribe,
 * el bucle principal) sin necesitar que los 31 subsistemas que llama ya
 * esten entendidos o probados -- eso queda para tareas futuras, una
 * funcion/subsistema por vez (CLAUDE.md principio 3).
 *
 * Cada stub solo registra que lo llamaron (orden + direccion) en
 * g_main_call_history. Los tres que reciben un argumento relevante en r0
 * (0803e448, 0803e460, 0801f8ec) tambien lo capturan.
 *
 * `main` nunca retorna (bucle infinito real, consistente con el hardware:
 * el loop de arranque de GBA jamas vuelve a la BIOS). Para poder probarlo
 * sin que el test se cuelgue, el stub de 0804c8ec (llamado una vez por
 * vuelta del bucle, sin condicion) hace un longjmp de vuelta al test
 * despues de `g_loop_escape_after` llamadas -- es una salida de arnes de
 * prueba, no una suposicion sobre el comportamiento real del hardware.
 *
 * Actualizacion Fase 4 (docs/DECISIONS.md 2026-10-19): FUN_0804c8ec es,
 * en hardware real, un wrapper de `svc 0x05` (BIOS VBlankIntrWait) --
 * el bucle principal de `main` espera al VBlank de verdad cada vuelta,
 * como cualquier juego de GBA real. Sigue stubeado a proposito (esta
 * SWI necesita el loop de ejecucion real de la Fase 5 para "esperar" de
 * verdad, no solo el motor de IRQ) -- no cambia nada de este archivo.
 */
#include <stdint.h>
#include <setjmp.h>

#include "cpu.h"

#define MAIN_CALL_HISTORY_MAX 48

uint32_t g_main_call_history[MAIN_CALL_HISTORY_MAX];
int g_main_call_count = 0;

uint32_t g_arg_0803e448 = 0;
uint32_t g_arg_0803e460 = 0;
uint32_t g_arg_0801f8ec = 0;

int g_loop_0804c8ec_count = 0;
int g_loop_08027cac_count = 0;
int g_loop_escape_after = 3;
jmp_buf g_loop_escape;

static void record_call(uint32_t id) {
    if (g_main_call_count < MAIN_CALL_HISTORY_MAX) {
        g_main_call_history[g_main_call_count] = id;
    }
    g_main_call_count++;
}

#define DEFINE_STUB(name, id)                       \
    void name(CpuState *cpu);                        \
    void name(CpuState *cpu) {                        \
        (void)cpu;                                     \
        record_call((id));                              \
    }

DEFINE_STUB(func_0800109c, 0x0800109cu)
DEFINE_STUB(func_0800ad04, 0x0800ad04u)
DEFINE_STUB(func_0800d564, 0x0800d564u)
DEFINE_STUB(func_080116b4, 0x080116b4u)
DEFINE_STUB(func_08016a48, 0x08016a48u)
DEFINE_STUB(func_0801adf8, 0x0801adf8u)
DEFINE_STUB(func_0801bafc, 0x0801bafcu)
DEFINE_STUB(func_0801f304, 0x0801f304u)
DEFINE_STUB(func_0801f854, 0x0801f854u)
DEFINE_STUB(func_0801f8a8, 0x0801f8a8u)
DEFINE_STUB(func_08027830, 0x08027830u)
DEFINE_STUB(func_08027d54, 0x08027d54u)
DEFINE_STUB(func_0802b11c, 0x0802b11cu)
DEFINE_STUB(func_0802ce7c, 0x0802ce7cu)
DEFINE_STUB(func_08030338, 0x08030338u)
DEFINE_STUB(func_080350a4, 0x080350a4u)
DEFINE_STUB(func_0803530c, 0x0803530cu)
DEFINE_STUB(func_08037c0c, 0x08037c0cu)
DEFINE_STUB(func_08039184, 0x08039184u)
DEFINE_STUB(func_080393d4, 0x080393d4u)
DEFINE_STUB(func_08039e78, 0x08039e78u)
DEFINE_STUB(func_08041244, 0x08041244u)
DEFINE_STUB(func_08044fa0, 0x08044fa0u)
DEFINE_STUB(func_080458b8, 0x080458b8u)
DEFINE_STUB(func_08046eb0, 0x08046eb0u)
DEFINE_STUB(func_08047724, 0x08047724u)

void func_0803e448(CpuState *cpu);
void func_0803e448(CpuState *cpu) {
    record_call(0x0803e448u);
    g_arg_0803e448 = cpu->r0;
}

void func_0803e460(CpuState *cpu);
void func_0803e460(CpuState *cpu) {
    record_call(0x0803e460u);
    g_arg_0803e460 = cpu->r0;
}

void func_0801f8ec(CpuState *cpu);
void func_0801f8ec(CpuState *cpu) {
    record_call(0x0801f8ecu);
    g_arg_0801f8ec = cpu->r0;
}

void func_08027cac(CpuState *cpu);
void func_08027cac(CpuState *cpu) {
    (void)cpu;
    record_call(0x08027cacu);
    g_loop_08027cac_count++;
}

void func_0804c8ec(CpuState *cpu);
void func_0804c8ec(CpuState *cpu) {
    (void)cpu;
    record_call(0x0804c8ecu);
    g_loop_0804c8ec_count++;
    if (g_loop_0804c8ec_count >= g_loop_escape_after) {
        longjmp(g_loop_escape, 1);
    }
}
