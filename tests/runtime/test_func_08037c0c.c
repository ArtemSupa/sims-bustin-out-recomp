/* Test funcional de generated/func_08037c0c.c: una de las 29 funciones
 * que llama `main` sin nombrar todavia, deferida originalmente por
 * tener 7 dependencias sin investigar + una rama condicional + un loop
 * -- retomada con stubs para las 6 nuevas (ver tests/runtime/
 * stub_func_08037c0c_deps.c; la 7ma, FUN_08044fc0, ya tenia un stub de
 * una sesion anterior, tests/runtime/stub_func_08044fc0.c).
 *
 * Estructura confirmada leyendo el p-code completo:
 *   1) llama a FUN_080278e4(r0=0x7F8 -- `0xFF<<3`) y guarda el retorno
 *      en `*(0x03005D90+0x10)` (0x03005D90 es la misma direccion
 *      "flags_struct" que ya aparecio en FUN_08027d54)
 *   2) llama a FUN_08037f94; el byte bajo de su retorno decide la rama:
 *      - si es DISTINTO de 0: salta directo al final (paso 4)
 *      - si es 0: hace el "trabajo pesado" (paso 3)
 *   3) (solo si el byte es 0) llama a FUN_08037f54, despues
 *      FUN_08037c74, y despues un loop de **4 vueltas** (mismo gotcha
 *      "LS" de ARM visto antes) llamando a FUN_0803801c con
 *      `(r0=contador, r1=5, r2=*(0x03005D90+0x10))` -- el contador
 *      arranca en 2 y SUMA 0xFF cada vuelta (secuencia 2, 257, 512,
 *      767; sin explicacion semantica todavia, se prueba tal cual)
 *   4) lee `*(0x03005D90+0xA)`, llama a FUN_08044fc0 con ese byte, y
 *      despues a FUN_08037b90
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "cpu.h"
#include "bus.h"

extern void func_08037c0c(CpuState *cpu);
extern uint32_t g_08037c0c_call_history[];
extern int g_08037c0c_call_count;
extern uint32_t g_080278e4_arg_r0;
extern uint32_t g_080278e4_return;
extern uint32_t g_08037f94_return;
extern uint32_t g_0803801c_arg_r0_history[];
extern uint32_t g_0803801c_arg_r1_history[];
extern uint32_t g_0803801c_arg_r2_history[];
extern int g_0803801c_call_count;
extern int g_func_08044fc0_call_count;
extern uint32_t g_func_08044fc0_arg_r0;

static int g_failures = 0;
static const uint32_t flags_struct = 0x03005d90u;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        uint32_t a_ = (uint32_t)(actual);                                    \
        uint32_t e_ = (uint32_t)(expected);                                  \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=0x%08X, esperado=0x%08X)\n", desc, a_, e_); \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void setup(CpuState *cpu) {
    memset(cpu, 0, sizeof(*cpu));
    cpu->sp = 0x03007f00u;
    g_08037c0c_call_count = 0;
    g_0803801c_call_count = 0;
    g_func_08044fc0_call_count = 0;
    g_func_08044fc0_arg_r0 = 0xFFFFFFFFu;
    g_080278e4_arg_r0 = 0;
    g_080278e4_return = 0x5A5A5A5Au;
    mem_write8(flags_struct + 0xau, 0x42u);
}

int main(void) {
    CpuState cpu;

    /* Caso 1: FUN_08037f94 devuelve byte!=0 -> rama "skip" */
    setup(&cpu);
    g_08037f94_return = 0x00000001u;
    func_08037c0c(&cpu);

    CHECK("caso skip: FUN_080278e4 recibe 0x7F8", g_080278e4_arg_r0, 0x7f8u);
    CHECK("caso skip: retorno guardado en flags_struct+0x10", mem_read32(flags_struct + 0x10u), 0x5a5a5a5au);
    CHECK("caso skip: NO llama a FUN_0803801c (0 vueltas)", (uint32_t)g_0803801c_call_count, 0u);
    CHECK("caso skip: llama a FUN_08044fc0 con el byte de flags_struct+0xA (0x42)",
          g_func_08044fc0_arg_r0, 0x42u);
    /* FUN_08044fc0 se registra con un contador APARTE (stub reusado de
     * una sesion anterior, tests/runtime/stub_func_08044fc0.c) -- no
     * entra en g_08037c0c_call_history. */
    CHECK("caso skip: cantidad total en el historial (3: 080278e4,08037f94,08037b90)",
          (uint32_t)g_08037c0c_call_count, 3u);
    CHECK("caso skip: ultima llamada FUN_08037b90",
          g_08037c0c_call_history[g_08037c0c_call_count - 1], 0x08037b90u);
    CHECK("caso skip: sp restaurado", cpu.sp, 0x03007f00u);

    /* Caso 2: FUN_08037f94 devuelve byte==0 -> rama "trabajo pesado" */
    setup(&cpu);
    g_08037f94_return = 0x00000000u;
    func_08037c0c(&cpu);

    CHECK("caso trabajo: FUN_0803801c llamado 4 veces (no 3, mismo gotcha LS de ARM)",
          (uint32_t)g_0803801c_call_count, 4u);
    CHECK("vuelta 1: r0=2", g_0803801c_arg_r0_history[0], 2u);
    CHECK("vuelta 2: r0=2+0xFF=257", g_0803801c_arg_r0_history[1], 257u);
    CHECK("vuelta 3: r0=257+0xFF=512", g_0803801c_arg_r0_history[2], 512u);
    CHECK("vuelta 4: r0=512+0xFF=767", g_0803801c_arg_r0_history[3], 767u);
    for (int i = 0; i < 4; i++) {
        CHECK("r1=5 en cada vuelta", g_0803801c_arg_r1_history[i], 5u);
        CHECK("r2=el retorno de FUN_080278e4 (sin cambios) en cada vuelta",
              g_0803801c_arg_r2_history[i], 0x5a5a5a5au);
    }
    CHECK("caso trabajo: FUN_08044fc0 recibe 0x42", g_func_08044fc0_arg_r0, 0x42u);
    CHECK("caso trabajo: cantidad total en el historial (3 fijas + FUN_08037f54 + FUN_08037c74 + 4 del loop)",
          (uint32_t)g_08037c0c_call_count, 9u);
    CHECK("caso trabajo: sp restaurado", cpu.sp, 0x03007f00u);

    if (g_failures == 0) {
        printf("OK: func_08037c0c toma ambas ramas y ejecuta el loop igual que el pcode original\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
