/* irq_service(): separado de irq.c a propósito (ver el comentario de
 * cabecera de irq.c) porque es la única pieza del controlador de IRQ que
 * depende de una función lifteada de generated/ (_user_irq_handler, no
 * se commitea). Cualquier ejecutable que la linkee necesita además
 * generated/func_03001ba0.c + su cadena de dispatch real.
 */
#include "irq.h"

extern void func_03001ba0(CpuState *cpu); /* _user_irq_handler, ya lifteada y probada */

void irq_service(CpuState *cpu) {
    if (irq_pending()) {
        func_03001ba0(cpu);
    }
}
