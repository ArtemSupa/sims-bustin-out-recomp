/* Doble de prueba de dispatch_call() que REGISTRA los destinos en vez de
 * llamarlos o abortar -- para tests que quieren verificar "intento saltar
 * a la direccion correcta" sin necesitar que esa direccion ya este
 * lifteada (util para arranque/boot, donde el destino puede no tener
 * limites de funcion propios todavia).
 *
 * Guarda hasta DISPATCH_HISTORY_MAX llamadas (no solo la ultima), porque
 * una sola funcion lifteada puede terminar disparando mas de un salto
 * indirecto si encadena con otra funcion que tambien lo hace (ej. el
 * arranque de la ROM: func_080000ec llama a "main" via dispatch_call, y
 * si ese destino no hace nada real -- como en un test -- la ejecucion
 * sigue y func_080000c0 dispara OTRO dispatch_call al volver a saltar a
 * 0x080000ec).
 */
#include "dispatch.h"

#define DISPATCH_HISTORY_MAX 8

uint32_t g_last_dispatch_target = 0;
int g_dispatch_call_count = 0;
uint32_t g_dispatch_history[DISPATCH_HISTORY_MAX];

void dispatch_call_mode(CpuState *cpu, uint32_t target, int thumb) {
    (void)cpu;
    (void)thumb;
    /* Se registra la direccion ENMASCARADA (sin el bit de modo): lo que
     * estos tests verifican es "intento saltar a la direccion correcta", y
     * desde que existe dispatch_call_mode() el modo viaja aparte. */
    target &= ~UINT32_C(1);
    g_last_dispatch_target = target;
    if (g_dispatch_call_count < DISPATCH_HISTORY_MAX) {
        g_dispatch_history[g_dispatch_call_count] = target;
    }
    g_dispatch_call_count++;
}

void dispatch_call(CpuState *cpu, uint32_t target) {
    dispatch_call_mode(cpu, target, -1);
}

int dispatch_is_registered(uint32_t addr) {
    (void)addr;
    return 0;
}
