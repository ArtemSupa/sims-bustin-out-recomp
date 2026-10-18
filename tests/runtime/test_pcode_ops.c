/* Tests unitarios para los helpers de src/runtime/pcode_ops.h. Son la
 * base del calculo de flags de todo el codigo que genera el lifter, asi
 * que se prueban con casos borde conocidos antes de confiar en ninguna
 * funcion lifteada real.
 */
#include "pcode_ops.h"

#include <stdio.h>
#include <stdlib.h>

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        int a_ = (int)(actual);                                              \
        int e_ = (int)(expected);                                            \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=%d, esperado=%d)\n", desc, a_, e_);    \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

int main(void) {
    /* pcode_carry32: acarreo sin signo de a+b */
    CHECK("carry32(0,0)", pcode_carry32(0, 0), 0);
    CHECK("carry32(1,1)", pcode_carry32(1, 1), 0);
    CHECK("carry32(0xFFFFFFFF,0)", pcode_carry32(0xFFFFFFFFu, 0), 0);
    CHECK("carry32(0xFFFFFFFF,1)", pcode_carry32(0xFFFFFFFFu, 1), 1);
    CHECK("carry32(0xFFFFFFFF,0xFFFFFFFF)", pcode_carry32(0xFFFFFFFFu, 0xFFFFFFFFu), 1);
    CHECK("carry32(0x80000000,0x80000000)", pcode_carry32(0x80000000u, 0x80000000u), 1);

    /* pcode_scarry32: overflow con signo de a+b */
    CHECK("scarry32(1,1)", pcode_scarry32(1, 1), 0);
    CHECK("scarry32(0x7FFFFFFF,1)", pcode_scarry32(0x7FFFFFFF, 1), 1);
    CHECK("scarry32(0x7FFFFFFF,0x7FFFFFFF)", pcode_scarry32(0x7FFFFFFF, 0x7FFFFFFF), 1);
    CHECK("scarry32(-1,1)", pcode_scarry32(-1, 1), 0);
    CHECK("scarry32(INT_MIN,INT_MIN)", pcode_scarry32((int32_t)0x80000000, (int32_t)0x80000000), 1);
    CHECK("scarry32(-1,-1)", pcode_scarry32(-1, -1), 0);

    /* pcode_sborrow32: overflow con signo de a-b */
    CHECK("sborrow32(5,3)", pcode_sborrow32(5, 3), 0);
    CHECK("sborrow32(INT_MIN,1)", pcode_sborrow32((int32_t)0x80000000, 1), 1);
    CHECK("sborrow32(INT_MAX,-1)", pcode_sborrow32(0x7FFFFFFF, -1), 1);
    CHECK("sborrow32(0,0)", pcode_sborrow32(0, 0), 0);
    CHECK("sborrow32(-1,-1)", pcode_sborrow32(-1, -1), 0);
    CHECK("sborrow32(INT_MIN,INT_MIN)", pcode_sborrow32((int32_t)0x80000000, (int32_t)0x80000000), 0);

    if (g_failures == 0) {
        printf("OK: todos los tests de pcode_ops pasaron\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
