#include "input.h"
#include "bus.h"
#include "irq.h"

void input_set_keys(uint16_t pressed_mask) {
    uint16_t keyinput = (uint16_t)((~pressed_mask & KEY_ALL_MASK) | (uint16_t)~KEY_ALL_MASK);
    mem_write16(REG_KEYINPUT, keyinput);
}

void input_check_irq(void) {
    uint16_t keycnt = mem_read16(REG_KEYCNT);
    if (!(keycnt & KEYCNT_IRQ_ENABLE)) {
        return;
    }
    uint16_t selected = keycnt & KEY_ALL_MASK;
    uint16_t keyinput = mem_read16(REG_KEYINPUT);
    uint16_t pressed_now = (uint16_t)(~keyinput & KEY_ALL_MASK);

    int condition_met;
    if (keycnt & KEYCNT_IRQ_COND_AND) {
        /* AND: TODAS las teclas seleccionadas tienen que estar presionadas. */
        condition_met = ((pressed_now & selected) == selected) && (selected != 0u);
    } else {
        /* OR: alcanza con que CUALQUIERA de las seleccionadas lo esté. */
        condition_met = (pressed_now & selected) != 0u;
    }

    if (condition_met) {
        irq_raise(IRQ_KEYPAD);
    }
}
