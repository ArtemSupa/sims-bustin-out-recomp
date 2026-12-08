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
/* `thumb` es el MODO de `target`: 1 = Thumb, 0 = ARM, -1 = desconocido.
 * Hace falta explicito porque `target` viene ya enmascarado (sin el bit 0
 * que el hardware usa para elegir el modo en un `bx`), y adivinarlo
 * mirando los bytes del destino seria exactamente la clase de suposicion
 * que ya costo cuatro bugs en este proyecto (ver docs/PROGRESS.md,
 * "metadatos de funcion mal puestos"). Quien llama SI lo sabe: en un `bx`
 * es el bit 0 del registro destino, y en un `b`/`bl` directo es el modo
 * del llamador (ARMv4T no tiene `blx`, asi que una rama directa nunca
 * cambia de modo) -- tools/lifter/codegen.py lo emite por eso.
 *
 * Con -1 (modo desconocido) no se puede interpretar: se aborta con un
 * mensaje que lo dice, en vez de interpretar bytes ARM como Thumb. */
void dispatch_call_mode(CpuState *cpu, uint32_t target, int thumb);

/* Igual que dispatch_call_mode() con modo DESCONOCIDO. Sigue existiendo
 * para los pocos llamadores escritos a mano (src/runtime/irq_service.c y
 * los tests) que saltan a una direccion que ya esta en la tabla, donde el
 * modo nunca se usa. */
void dispatch_call(CpuState *cpu, uint32_t target);

/* True si `addr` esta en la tabla de esta implementacion particular de
 * dispatch_call() (sin llamar nada) -- usada por tests/runtime/
 * test_dispatch_table.c para verificar que generated/dispatch_table.c
 * (autogenerado, ver tools/lifter/gen_dispatch_table.py) registro TODAS
 * las funciones conocidas sin tener que ejecutarlas una por una. Las
 * otras 3 implementaciones de dispatch_call() (dispatch.c, chica y a
 * mano; dispatch_stub.c/dispatch_record_stub.c, de prueba) tambien la
 * implementan por consistencia de API, aunque nada mas las llame hoy.
 */
int dispatch_is_registered(uint32_t addr);

/* 1 si esa direccion se OMITE de la tabla a proposito porque el juego
 * reescribe sus propias instrucciones ahi, y por lo tanto corre
 * interpretada (ver SELF_MODIFYING en tools/lifter/gen_dispatch_table.py).
 * Solo la define la tabla COMPLETA generada; los tests de funcion
 * individual, que usan la tabla chica a mano, no la necesitan. */
int dispatch_is_self_modifying(uint32_t addr);

#endif /* RECOMP_DISPATCH_H */
