#include "irq.h"
#include "bus.h"

extern void func_03001ba0(CpuState *cpu); /* _user_irq_handler, ya lifteada y probada */

void irq_raise(uint16_t mask) {
    bus_raise_if(mask);
}

int irq_pending(void) {
    uint16_t ime = mem_read16(REG_IME);
    uint16_t ie = mem_read16(REG_IE);
    uint16_t if_ = mem_read16(REG_IF);
    return (ime & 1) && (ie & if_);
}

void irq_service(CpuState *cpu) {
    if (irq_pending()) {
        func_03001ba0(cpu);
    }
}
