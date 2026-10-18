/* Doble de prueba de dispatch_call() que REGISTRA el destino en vez de
 * llamarlo o abortar -- para tests que quieren verificar "intento saltar
 * a la direccion correcta" sin necesitar que esa direccion ya este
 * lifteada (util para arranque/boot, donde el destino puede no tener
 * limites de funcion propios todavia).
 */
#include "dispatch.h"

uint32_t g_last_dispatch_target = 0;
int g_dispatch_call_count = 0;

void dispatch_call(CpuState *cpu, uint32_t target) {
    (void)cpu;
    g_last_dispatch_target = target;
    g_dispatch_call_count++;
}
