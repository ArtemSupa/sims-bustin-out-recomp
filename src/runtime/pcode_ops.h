#ifndef RECOMP_PCODE_OPS_H
#define RECOMP_PCODE_OPS_H

#include <stdint.h>

/* Helpers para las operaciones de p-code de Ghidra que no tienen un
 * operador de C directo (acarreo sin signo, overflow con signo de suma y
 * de resta). El resto de las operaciones de p-code que usa el lifter
 * (INT_ADD, INT_SUB, INT_AND, comparaciones, etc.) se traducen a
 * expresiones de C directas, sin necesitar un helper.
 *
 * Semantica exacta tomada de la documentacion de p-code de Ghidra:
 *   INT_CARRY:   1 si a+b desborda sin signo
 *   INT_SCARRY:  1 si a+b desborda con signo
 *   INT_SBORROW: 1 si a-b desborda con signo
 *
 * Se prueban con casos borde conocidos en tests/runtime/ -- son la base
 * de todo el calculo de flags que genera el lifter, asi que tienen que
 * estar bien antes de confiar en ninguna funcion lifteada.
 */

static inline uint8_t pcode_carry32(uint32_t a, uint32_t b) {
    return (uint32_t)(a + b) < a;
}

static inline uint8_t pcode_scarry32(int32_t a, int32_t b) {
    int32_t r = (int32_t)((uint32_t)a + (uint32_t)b);
    return (uint8_t)(((a < 0) == (b < 0)) && ((r < 0) != (a < 0)));
}

static inline uint8_t pcode_sborrow32(int32_t a, int32_t b) {
    int32_t r = (int32_t)((uint32_t)a - (uint32_t)b);
    return (uint8_t)(((a < 0) != (b < 0)) && ((r < 0) != (a < 0)));
}

#endif /* RECOMP_PCODE_OPS_H */
