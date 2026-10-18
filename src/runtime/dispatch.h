#ifndef RECOMP_DISPATCH_H
#define RECOMP_DISPATCH_H

#include <stdint.h>

#include "cpu.h"

/* Dispatcher para saltos/llamadas indirectas (bx a un registro, mov pc,
 * tablas de punteros a funcion) cuyo destino no se puede resolver en
 * tiempo de generacion de codigo. Busca `target` en la tabla de funciones
 * lifteadas conocidas y la llama; si no esta, registra la direccion (para
 * agregarla despues a symbols/) y cae a un interprete de respaldo.
 *
 * Implementacion pendiente (crece junto con el lifter, Fase 3/4 -- ver
 * CLAUDE.md: "Si la direccion no esta en la tabla, se registra en un log
 * y se cae a un interprete de respaldo").
 */
void dispatch_call(CpuState *cpu, uint32_t target);

#endif /* RECOMP_DISPATCH_H */
