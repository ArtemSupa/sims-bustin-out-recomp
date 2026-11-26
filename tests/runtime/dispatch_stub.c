/* Implementacion de prueba del dispatcher (src/runtime/dispatch.h), solo
 * para los tests unitarios. Las funciones lifteadas hasta ahora no hacen
 * saltos indirectos, asi que esto nunca deberia llamarse en los tests
 * actuales -- si se llama, es una señal de que falta cubrir ese caso.
 */
#include <stdio.h>
#include <stdlib.h>

#include "dispatch.h"

void dispatch_call_mode(CpuState *cpu, uint32_t target, int thumb) {
    (void)cpu;
    (void)thumb;
    fprintf(stderr, "dispatch_stub: salto indirecto no esperado en los tests, destino=0x%08X\n", target);
    abort();
}

void dispatch_call(CpuState *cpu, uint32_t target) {
    dispatch_call_mode(cpu, target, -1);
}

int dispatch_is_registered(uint32_t addr) {
    (void)addr;
    return 0;
}
