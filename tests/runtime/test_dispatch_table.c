/* Test funcional de generated/dispatch_table.c (autogenerado por
 * tools/lifter/gen_dispatch_table.py, ver ese script y
 * src/runtime/dispatch.h) -- primer paso real hacia poder ejecutar
 * cualquier salto/llamada indirecta de las ~390 funciones lifteadas,
 * no solo las pocas registradas a mano en src/runtime/dispatch.c (que
 * sigue existiendo sin tocar, para los tests de funciones individuales
 * que no necesitan linkear las 390).
 *
 * A proposito NO llama dispatch_call() para las 390 (eso ejecutaria
 * funciones nunca antes invocadas con un CpuState/memoria arbitrarios,
 * sin ningun setup real -- varias asumen una pila o punteros validos y
 * podrian crashear de verdad; la correccion de CADA funcion individual
 * ya se verifica en su propio test de Fase 3, con el setup real que le
 * corresponde). En cambio, usa dispatch_is_registered() -- que solo
 * busca en la tabla, sin llamar nada -- para confirmar que TODAS las
 * direcciones de symbols/functions.csv quedaron registradas, leyendo
 * ese mismo CSV en tiempo de ejecucion (asi este test nunca se
 * desincroniza de la lista real).
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cpu.h"
#include "dispatch.h"

#ifndef SYMBOLS_CSV_PATH
#define SYMBOLS_CSV_PATH "symbols/functions.csv"
#endif

static int g_failures = 0;

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

int main(void) {
    FILE *f = fopen(SYMBOLS_CSV_PATH, "r");
    check_true("symbols/functions.csv se pudo abrir", f != NULL);
    if (!f) {
        return 1;
    }

    char line[256];
    /* Primera linea: encabezado ("address,mode,size_bytes,name"), se
     * descarta. */
    if (!fgets(line, sizeof(line), f)) {
        check_true("symbols/functions.csv no esta vacio", 0);
        fclose(f);
        return 1;
    }

    int total = 0;
    int missing = 0;
    int self_mod = 0;
    uint32_t first_missing = 0;
    while (fgets(line, sizeof(line), f)) {
        uint32_t addr;
        if (sscanf(line, "%x,", &addr) != 1) {
            continue;
        }
        total++;
        /* El invariante real no es "esta en la tabla" sino "esta cubierta":
         * o la tabla la despacha a su funcion C, o esta declarada como
         * automodificante y entonces corre INTERPRETADA a proposito (el
         * interprete lee cada instruccion de la memoria viva, que es la
         * unica forma de serle fiel a un codigo que se reescribe solo --
         * ver SELF_MODIFYING en tools/lifter/gen_dispatch_table.py).
         * Las dos cosas a la vez seria un error de generacion. */
        if (dispatch_is_self_modifying(addr)) {
            self_mod++;
            if (dispatch_is_registered(addr)) {
                printf("FAIL: una direccion esta en la tabla Y declarada "
                       "automodificante -- el generador se contradice");
                putchar(10);
                g_failures++;
            }
        } else if (!dispatch_is_registered(addr)) {
            if (missing == 0) {
                first_missing = addr;
            }
            missing++;
        }
    }
    fclose(f);

    check_true("symbols/functions.csv trae al menos una funcion", total > 0);
    if (missing > 0) {
        printf("FAIL: %d/%d direcciones de symbols/functions.csv NO estan "
               "registradas en generated/dispatch_table.c (la primera: "
               "0x%08X) -- correr tools/lifter/gen_dispatch_table.py de "
               "nuevo despues de liftear las que falten\n",
               missing, total, first_missing);
        g_failures++;
    }

    /* Sanity check puntual: un par de direcciones YA confirmadas en
     * Fase 3/4 (VCount real, el dispatcher maestro de IRQ) tienen que
     * estar, no solo "la cuenta da bien". */
    check_true("func_0801fa28 (VCount) registrada", dispatch_is_registered(0x0801fa28u));
    check_true("func_03001ba0 (_user_irq_handler) registrada", dispatch_is_registered(0x03001ba0u));
    check_true("direccion inventada NO registrada", !dispatch_is_registered(0xDEADBEEFu));
    check_true("direccion inventada NO declarada automodificante",
               !dispatch_is_self_modifying(0xDEADBEEFu));

    /* El handler del IRQ de Timer1 del motor de sonido SE REESCRIBE SOLO:
     * escribe un `bx lr` encima de 0x0300004c para desactivar su propia
     * cola de un solo uso, que es justo la que programa el periodo
     * definitivo del reloj de muestreo. Tiene que estar FUERA de la
     * tabla: si alguien lo vuelve a registrar, la funcion C congela una
     * de las dos versiones del codigo y esa cola se pierde -- medido, eso
     * hacia que la ultima parte de cada buffer de audio no se
     * reprodujera NUNCA, 15 veces por segundo (ver docs/DECISIONS.md
     * 2026-12-08). */
    check_true("el handler automodificante de audio corre interpretado, no por tabla",
               dispatch_is_self_modifying(0x03000004u) &&
               !dispatch_is_registered(0x03000004u));

    if (g_failures == 0) {
        printf("OK: generated/dispatch_table.c cubre las %d funciones reales "
               "de symbols/functions.csv (%d por tabla, %d interpretadas a "
               "proposito por codigo automodificante)\n",
               total, total - self_mod, self_mod);
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
