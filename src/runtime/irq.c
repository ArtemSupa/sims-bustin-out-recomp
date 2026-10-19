/* irq_raise()/irq_pending(): logica pura de registros, sin dependencia
 * de ninguna funcion lifteada de generated/ -- por eso viven en un
 * archivo separado de irq_service() (ver irq_service.c). src/runtime/
 * dma.c (y cualquier otro periferico futuro) llama a irq_raise(), asi
 * que cualquier ejecutable que linkee el bus real (bus.c -> dma.c)
 * necesita este archivo -- pero NO necesita func_03001ba0 (una funcion
 * de generated/, que no se commitea) solo por eso. Separarlo evita que
 * un test que solo quiere probar el bus (ej. test_bus) tenga que
 * arrastrar la cadena de dispatch real.
 */
#include "irq.h"
#include "bus.h"

void irq_raise(uint16_t mask) {
    bus_raise_if(mask);
}

int irq_pending(void) {
    uint16_t ime = mem_read16(REG_IME);
    uint16_t ie = mem_read16(REG_IE);
    uint16_t if_ = mem_read16(REG_IF);
    return (ime & 1) && (ie & if_);
}
