#include "dma.h"
#include "bus.h"
#include "irq.h"
#include "save.h"
#include "audio.h"
#include "cycle_hook.h"

typedef struct {
    uint32_t sad, dad, cnt_l, cnt_h;
    uint32_t count_mask;  /* 14 bits para DMA0-2, 16 bits para DMA3 (GBATEK) */
    uint32_t max_count;   /* valor real cuando el campo de cantidad lee 0 */
    uint16_t irq_bit;
} DmaChannel;

static const DmaChannel CHANNELS[4] = {
    {REG_DMA0SAD, REG_DMA0DAD, REG_DMA0CNT_L, REG_DMA0CNT_H, 0x3FFFu, 0x4000u, IRQ_DMA0},
    {REG_DMA1SAD, REG_DMA1DAD, REG_DMA1CNT_L, REG_DMA1CNT_H, 0x3FFFu, 0x4000u, IRQ_DMA1},
    {REG_DMA2SAD, REG_DMA2DAD, REG_DMA2CNT_L, REG_DMA2CNT_H, 0x3FFFu, 0x4000u, IRQ_DMA2},
    {REG_DMA3SAD, REG_DMA3DAD, REG_DMA3CNT_L, REG_DMA3CNT_H, 0xFFFFu, 0x10000u, IRQ_DMA3},
};

/* Direccion de origen INTERNA del canal (GBATEK, "DMA Transfers": "The
 * internal source/destination registers are loaded when the DMA is
 * enabled"). El controlador real NO trabaja sobre el registro SAD: lo
 * COPIA a un registro interno al habilitarse el canal y a partir de ahi
 * avanza esa copia. El SAD en memoria no lo toca NUNCA, asi que el valor
 * que escribio el juego sigue intacto para el siguiente encendido.
 *
 * Esto importa de verdad en el streaming de audio. El motor de sonido
 * apaga y vuelve a encender DMA1/DMA2 en cada VBlank justamente para que
 * el origen vuelva al principio de su buffer de mezcla: ese es el unico
 * mecanismo que tiene para "rebobinar". Si en vez de una copia interna se
 * escribe la direccion avanzada DE VUELTA en SAD (como se hacia antes),
 * el valor del juego se pierde y el origen sigue trepando para siempre
 * por la EWRAM, leyendo lo que haya despues del buffer -- medido
 * 2026-12-08: el origen del canal B llego a 0x02000e30 cuando su buffer
 * empieza en 0x02000450, y lo que sonaba era basura con 94% de silencio.
 *
 * `latched` arranca en 0 y se pone en 1 en el flanco 0->1 del bit de
 * enable; al escribir el enable en 0 vuelve a 0, para que el proximo
 * encendido relea SAD. */
static uint32_t g_dma_internal_src[4];
static int g_dma_src_latched[4];

static void latch_src_on_enable(int i, uint16_t cnt_h) {
    if (!(cnt_h & DMA_CNTH_ENABLE)) {
        g_dma_src_latched[i] = 0;
        return;
    }
    if (!g_dma_src_latched[i]) {
        g_dma_src_latched[i] = 1;
        g_dma_internal_src[i] = mem_read32(CHANNELS[i].sad);
    }
}

/* Finalizacion DIFERIDA de una transferencia disparada por CPU
 * (`charge_cpu_cycles`=1 en run_transfer() -- timing inmediato, via
 * dma_notify_cnt_write()). Hallazgo real 2026-10-24 (ver
 * docs/DECISIONS.md): el modelo viejo completaba la transferencia
 * SINCRONICAMENTE dentro de la misma llamada que la dispara --
 * limpiaba el bit de enable de CNT_H de inmediato, antes de que el
 * juego tuviera chance de ejecutar una sola instruccion mas. Un
 * busy-wait real del juego sobre ese bit (confirmado en
 * FUN_0804c93c, el protocolo de EEPROM: lee CNT_H, prueba el bit,
 * repite mientras siga en 1) por lo tanto SIEMPRE salia en la primera
 * vuelta en nuestro modelo -- en hardware real, el DMA es asincrono:
 * el bit sigue en 1 por el tiempo REAL que tarda la transferencia
 * (ya calculado como `generic_cost`/`fifo_special_cost` mas abajo,
 * GBATEK "DMA Transfers"), y el busy-wait real itera varias veces,
 * cada vuelta pagando el costo normal de SUS PROPIAS instrucciones.
 * Confirmado contra hardware real (BizHawk, costo medido en
 * FUN_0804c9bc, el escaneo de EEPROM): nuestro modelo costaba la
 * MITAD de lo real por iteracion -- coincide exactamente con "el
 * busy-wait sale de inmediato en vez de esperar de verdad".
 *
 * En vez de agregar un numero inventado, se difiere la CARGA del
 * costo (ya calculado con GBATEK) y el auto-clear/IRQ hasta que una
 * LECTURA real del registro ocurra con `g_cpu_cycles` ya mas alla del
 * objetivo -- el propio busy-wait del juego, con su costo normal de
 * instruccion (ya modelado por estimate_cycles()/cycle_rom_bus_extra
 * en cada vuelta), es quien "paga" naturalmente la espera, exactamente
 * como en hardware real. 0 = no hay transferencia pendiente en ese
 * canal. */
static uint64_t g_dma_busy_until[4] = {0, 0, 0, 0};
static uint16_t g_dma_pending_cnt_h[4] = {0, 0, 0, 0};

static void settle_channel(int i) {
    if (g_dma_busy_until[i] == 0) {
        return;
    }
    if (g_cpu_cycles < g_dma_busy_until[i]) {
        return;
    }
    g_dma_busy_until[i] = 0;
    const DmaChannel *ch = &CHANNELS[i];
    uint16_t cnt_h = g_dma_pending_cnt_h[i];
    if (!(cnt_h & DMA_CNTH_REPEAT)) {
        /* Mismo mecanismo ya documentado en run_transfer(): mem_write8
         * (no 16/32) para no volver a disparar dma_notify_cnt_write(). */
        uint8_t hi = (uint8_t)(cnt_h >> 8);
        hi &= (uint8_t)~0x80u;
        mem_write8(ch->cnt_h + 1, hi);
    }
    if (cnt_h & DMA_CNTH_IRQ_ENABLE) {
        irq_raise(ch->irq_bit);
    }
}

/* Llamada por el bus (src/runtime/bus.c) antes de devolver el valor de
 * CUALQUIER lectura real -- chequeo barato (un rango + a lo sumo 4
 * comparaciones) para el camino comun (nada pendiente, o la direccion
 * ni siquiera es un CNT_H de DMA). Si hay una transferencia diferida
 * en el canal correspondiente Y ya paso suficiente `g_cpu_cycles`
 * real, la asienta recien ahi (lazy) -- el valor que esta lectura
 * especifica devuelve YA refleja el bit limpio si corresponde, sin
 * necesitar una segunda lectura. */
void dma_settle_pending_reads(uint32_t addr) {
    if (addr < REG_DMA0CNT_H || addr > REG_DMA3CNT_H + 1u) {
        return;
    }
    for (int i = 0; i < 4; i++) {
        if (g_dma_busy_until[i] == 0) {
            continue;
        }
        const DmaChannel *ch = &CHANNELS[i];
        if (addr == ch->cnt_h || addr == ch->cnt_h + 1u) {
            settle_channel(i);
        }
    }
}

/* Llamada por `advance_one_line()` (src/runtime/scheduler.c) en CADA
 * linea real de PPU -- asienta CUALQUIER transferencia diferida que ya
 * cumplio su objetivo de `g_cpu_cycles`, SIN depender de que el juego
 * vuelva a leer el registro. Hallazgo real 2026-10-24 (segunda ronda,
 * misma sesion que introdujo el diferido): una transferencia grande
 * (ej. `FUN_080350b4`, limpieza de VRAM por DMA) que el juego dispara
 * y NUNCA vuelve a sondear (no hace busy-wait sobre ella) dejaba el
 * costo diferido COLGADO para siempre -- nunca se cobraba, o se
 * cobraba de golpe muchisimo despues si algo tocaba ese registro por
 * casualidad, rompiendo el timing en vez de arreglarlo. El
 * mecanismo de LECTURA (`dma_settle_pending_reads()` arriba) sigue
 * siendo necesario para el caso REAL de busy-wait (donde el valor que
 * esa lectura puntual devuelve tiene que reflejar el bit ya limpio
 * sin esperar a la proxima linea) -- este chequeo periodico es la
 * red de seguridad para el caso SIN busy-wait, mismo criterio que ya
 * usa `scheduler_tick()` para `g_cpu_cycles`/`g_hw_cycles`. */
void dma_settle_all_pending(void) {
    for (int i = 0; i < 4; i++) {
        if (g_dma_busy_until[i] != 0) {
            settle_channel(i);
        }
    }
}

/* Direccion de control (campo de 2 bits de CNT_H): 0/3=incrementar
 * (3="incrementar y recargar" solo tiene sentido en modo repeat, que
 * todavia no se dispara de verdad -- se trata igual que incrementar,
 * ver docs/DECISIONS.md), 1=decrementar, 2=fijo. */
static int32_t addr_step(uint32_t ctrl2bit, int32_t size) {
    switch (ctrl2bit) {
        case 1: return -size;
        case 2: return 0;
        default: return size; /* 0 y 3 */
    }
}

static void run_transfer(const DmaChannel *ch, uint16_t cnt_h, int charge_cpu_cycles) {
    uint32_t src = mem_read32(ch->sad);
    uint32_t dst = mem_read32(ch->dad);

    uint32_t count = mem_read16(ch->cnt_l) & ch->count_mask;
    if (count == 0) {
        count = ch->max_count;
    }

    /* Costo real de la transferencia (GBATEK "DMA Transfers": 2 ciclos
     * de arranque + 2 por unidad) -- SOLO cuando `charge_cpu_cycles` es
     * verdadero (ver docs/DECISIONS.md 2026-10-21, "modelar ciclos de
     * CPU", entrada de correccion). Bug real encontrado y corregido esta
     * sesion: cobrar esto SIEMPRE, sin importar quien dispare la
     * transferencia, rompe el modelo cuando el disparador es HARDWARE
     * (timer/VBlank/HBlank, via dma_trigger_timing()/
     * dma_trigger_channel_if_matching(), llamadas desde DENTRO de
     * advance_one_line() -- ver scheduler.c) en vez del propio codigo
     * lifteado escribiendo DMAxCNT_H (timing inmediato, via
     * dma_notify_cnt_write()): el avance de hardware YA es el reloj real
     * (g_hw_cycles avanza PPU_CYCLES_PER_LINE fijo por linea,
     * independiente de que DMA dispare adentro) -- sumarle ADEMAS un
     * costo a g_cpu_cycles desde ESE mismo camino crea una
     * retroalimentacion que nunca converge: cada avance de hardware
     * agrega MAS deuda de la que el propio avance pago, y la recarga del
     * FIFO de audio (timing "Especial") se dispara hasta 1232 veces por
     * linea de PPU (ver timer.c tick_once) -- en minutos reales de
     * wall-clock, esto hizo explotar g_cpu_cycles a miles de millones.
     * Solo el disparo INMEDIATO (una escritura real de CPU a CNT_H) es
     * trabajo nuevo que el modelo de ciclos no conocia todavia. */
    /* Wait-state real del DESTINO Y DEL ORIGEN -- mismo GBATEK "CPU
     * Memory Access Cycles" ya usado para LOAD/STORE lifteados (ver
     * cycle_mem_access_extra(), cycle_hook.h): el DMA es hardware real
     * accediendo a memoria real, paga los mismos wait-states que
     * pagaria la CPU por el mismo acceso -- GBATEK "DMA Transfers" no
     * exceptua al controlador de DMA de esto, y esto incluye ROM como
     * origen (cycle_mem_access_extra ya tiene su propio rango para
     * 0x08000000-0x0A000000, agregado 2026-10-23). Hallazgo real (ver
     * docs/DECISIONS.md 2026-10-22): el fill-DMA que limpia EWRAM
     * completo al arranque (origen IWRAM fijo, destino EWRAM, ~63000
     * unidades de 32 bits) es, por si solo, la mayor parte del total
     * de ciclos acumulados hasta la primera divergencia real de frame
     * 1 -- cobrar solo el "2 ciclos por unidad" generico (sin el
     * wait-state real de EWRAM en el destino) lo subestimaba por un
     * factor de ~3x en esa unica transferencia.
     *
     * CORREGIDO 2026-10-30: esta funcion tenia ademas un
     * `rom_extra_per_unit` propio (agregado 2026-10-22, vía
     * `cycle_rom_wait_extra()`), sumado APARTE de
     * `cycle_mem_access_extra(src, ...)` cuando `src` era ROM --
     * DOBLE COBRO desde que esta ultima aprendio a cubrir ROM por si
     * misma (2026-10-23) sin que nadie sacara el termino viejo que ya
     * quedaba redundante. Confirmado con la bateria de 15 checkpoints
     * (`to_main_menu.csv`): entre `08027d54` y `0800d564` (el tramo
     * real del escaneo de EEPROM, con DMAs reales desde ROM) la
     * brecha contra hardware real saltaba de -45854 a +81927 ciclos
     * -- un salto de ~127781 ciclos en un solo tramo, mucho mas grande
     * que el ~0.13% ya cerrado en `cycle_hook.h` esta misma sesion.
     * Quitado el termino viejo: `cycle_mem_access_extra(src, ...)` ya
     * cubre ROM, EWRAM y el resto por si sola, sin ayuda. */
    uint32_t unit_size = (cnt_h & DMA_CNTH_32BIT) ? 4u : 2u;
    uint32_t dst_extra_per_unit = cycle_mem_access_extra(dst, unit_size);
    uint32_t src_extra_per_unit = cycle_mem_access_extra(src, unit_size);
    uint64_t fifo_special_cost = 2 + (uint64_t)AUDIO_FIFO_REFILL_WORDS * (2u + src_extra_per_unit + dst_extra_per_unit);
    uint64_t generic_cost = 2 + (uint64_t)count * (2u + src_extra_per_unit + dst_extra_per_unit);

    /* El protocolo real de EEPROM (ver docs/DECISIONS.md 2026-10-19)
     * transmite 1 bit por cada unidad de 16 bits transferida, siempre
     * hacia/desde el puerto fijo -- es una transferencia REAL de DMA,
     * pero su semántica (armar un pedido completo, o servir una
     * respuesta completa) solo tiene sentido a nivel de "toda la
     * transferencia de una", no byte a byte -- de ahí que se maneje
     * aparte del bucle genérico de abajo. */
    int chan_index = (int)(ch - CHANNELS);
    /* SOLO el puerto de EEPROM usa finalizacion diferida (ver comentario
     * grande arriba de g_dma_busy_until[]) -- es la UNICA transferencia
     * de este motor que de verdad corre en paralelo con la CPU en
     * hardware real: el chip de EEPROM esta en el propio bus del
     * cartucho, clockeado en serie bit a bit a SU PROPIO ritmo, y el
     * controlador de DMA interno del GBA no bloquea la CPU esperandolo
     * (de ahi que el juego necesite un busy-wait real sobre el bit de
     * enable, ver FUN_0804c93c). Toda otra transferencia (VRAM, FIFO,
     * EWRAM/IWRAM genericas) usa el bus INTERNO compartido -- en
     * hardware real eso SI detiene la CPU de forma sincronica mientras
     * dura (GBATEK: "the CPU is paused during DMA"), asi que su costo y
     * su auto-clear/IRQ deben verse de inmediato, como antes del
     * 2026-10-24. Confirmado como causa real de una regresion nueva esa
     * misma noche: diferir TAMBIEN la limpieza de VRAM de
     * FUN_080350b4 (que el juego dispara y nunca vuelve a sondear) dejo
     * su costo sin cobrar hasta mucho despues, abriendo una brecha de
     * ~562000 ciclos que no existia antes del fix original. */
    int deferred = 0;

    if (save_is_eeprom_port(dst)) {
        if (charge_cpu_cycles) { g_dma_busy_until[chan_index] = g_cpu_cycles + generic_cost; deferred = 1; }
        save_eeprom_dma_write(src, count);
        goto after_transfer;
    }
    if (save_is_eeprom_port(src)) {
        if (charge_cpu_cycles) { g_dma_busy_until[chan_index] = g_cpu_cycles + generic_cost; deferred = 1; }
        save_eeprom_dma_read(dst, count);
        goto after_transfer;
    }

    /* FIFO_A/FIFO_B (DMA Sound, ver audio.c): el puerto es un registro
     * FIJO de 4 bytes que se va "agregando" al FIFO circular real, no
     * sobreescribiendo -- el bucle genérico de abajo (que siempre
     * escribe al MISMO destino fijo, pisando en vez de encolar) daría
     * mal este caso, igual que pasaba con el puerto de EEPROM. */
    if (dst == REG_FIFO_A || dst == REG_FIFO_B) {
        int channel = (dst == REG_FIFO_A) ? 0 : 1;
        uint32_t timing = (cnt_h >> DMA_CNTH_TIMING_SHIFT) & 0x3u;
        if (timing == 3u) {
            /* Recarga real disparada por "FIFO medio vacio" (timing
             * "Especial", ver dma_trigger_channel_if_matching() en
             * audio.c): GBATEK dice que esta SIEMPRE mueve exactamente
             * AUDIO_FIFO_REFILL_WORDS (4) words, pase lo que pase en
             * CNT_L -- y la fuente SI tiene que persistir de un pedido
             * al siguiente (si no, nunca se terminaria de reproducir un
             * buffer de sonido mas largo que 16 bytes): por eso se
             * escribe de vuelta en SAD aca mismo en vez de dejar que la
             * proxima llamada relea el mismo valor viejo del registro.
             * Este camino SIEMPRE es disparo de hardware (timer
             * overflow), nunca CPU directo -- charge_cpu_cycles sera
             * falso en la practica, pero se deja el chequeo por si
             * algun dia algo real lo dispara distinto. */
            if (charge_cpu_cycles) { g_cpu_cycles += fifo_special_cost; }
            uint32_t fifo_src = g_dma_src_latched[chan_index] ? g_dma_internal_src[chan_index] : src;
            audio_fifo_dma_append(channel, fifo_src, AUDIO_FIFO_REFILL_WORDS);
            int32_t src_ctrl2bit = (int32_t)((cnt_h >> DMA_CNTH_SRC_CTRL_SHIFT) & 0x3u);
            int32_t src_step = addr_step(src_ctrl2bit, 4);
            g_dma_internal_src[chan_index] =
                (uint32_t)((int64_t)fifo_src + (int64_t)src_step * (int64_t)AUDIO_FIFO_REFILL_WORDS);
            g_dma_src_latched[chan_index] = 1;
        } else {
            /* Fuera del modo "Especial" (ej. un llenado inicial completo
             * por DMA inmediata antes de arrancar el streaming real): se
             * comporta como una transferencia comun hacia el FIFO, de a
             * `count` words reales -- la persistencia de SAD de arriba
             * no aplica (es un pedido de una sola vez, no streaming). */
            if (charge_cpu_cycles) { g_cpu_cycles += generic_cost; }
            audio_fifo_dma_append(channel, src, count);
        }
        goto after_transfer;
    }

    if (charge_cpu_cycles) { g_cpu_cycles += generic_cost; }

    int32_t size = (cnt_h & DMA_CNTH_32BIT) ? 4 : 2;
    int32_t src_step = addr_step((cnt_h >> DMA_CNTH_SRC_CTRL_SHIFT) & 0x3u, size);
    int32_t dst_step = addr_step((cnt_h >> DMA_CNTH_DST_CTRL_SHIFT) & 0x3u, size);

    for (uint32_t i = 0; i < count; i++) {
        if (size == 4) {
            mem_write32(dst, mem_read32(src));
        } else {
            mem_write16(dst, mem_read16(src));
        }
        src = (uint32_t)((int64_t)src + src_step);
        dst = (uint32_t)((int64_t)dst + dst_step);
    }

after_transfer:
    if (deferred) {
        /* Disparo inmediato de CPU sobre el puerto de EEPROM: el
         * auto-clear del bit de enable y el IRQ (si corresponde) quedan
         * DIFERIDOS hasta que una lectura real del registro ocurra con
         * suficiente `g_cpu_cycles` ya transcurrido (ver
         * settle_channel() / dma_settle_pending_reads() arriba) -- el
         * bit se deja TAL CUAL esta en memoria (todavia en 1) a
         * proposito. Cualquier otro canal (VRAM/FIFO/generico) ya cobro
         * su costo y limpio su bit de forma sincronica arriba. */
        g_dma_pending_cnt_h[chan_index] = cnt_h;
        return;
    }

    if (!(cnt_h & DMA_CNTH_REPEAT)) {
        /* Auto-clear real del bit de enable al terminar una transferencia
         * sin repeat (GBATEK). Se escribe directo el byte alto de CNT_H
         * con mem_write8 (NO mem_write16/32) a propósito: esas dos SÍ
         * disparan dma_notify_cnt_write() de nuevo (ver bus.c) -- usar la
         * misma via hubiera re-entrado a run_transfer() en bucle si el
         * canal tuviera, ademas, modo inmediato configurado. */
        uint8_t hi = (uint8_t)(cnt_h >> 8);
        hi &= (uint8_t)~0x80u; /* bit15 de CNT_H = bit7 del byte alto */
        mem_write8(ch->cnt_h + 1, hi);
    }

    if (cnt_h & DMA_CNTH_IRQ_ENABLE) {
        irq_raise(ch->irq_bit);
    }
}

void dma_notify_cnt_write(uint32_t written_addr) {
    for (int i = 0; i < 4; i++) {
        const DmaChannel *ch = &CHANNELS[i];
        if (written_addr != ch->cnt_h && written_addr != ch->cnt_l) {
            continue;
        }
        uint16_t cnt_h = mem_read16(ch->cnt_h);
        latch_src_on_enable(i, cnt_h);
        if (!(cnt_h & DMA_CNTH_ENABLE)) {
            return;
        }
        uint32_t timing = (cnt_h >> DMA_CNTH_TIMING_SHIFT) & 0x3u;
        if (timing != 0) {
            /* VBlank/HBlank/Especial: queda armado, el disparo real pasa
             * por dma_trigger_timing() (ver abajo), llamada por ppu.c en
             * cada entrada a VBlank/HBlank -- ya existe desde que se
             * implemento el timing real de la PPU. "Especial" (DMA1/2 =
             * FIFO de audio, DMA3 = video capture) sigue sin disparador,
             * ver docs/DECISIONS.md. */
            return;
        }
        run_transfer(ch, cnt_h, 1); /* timing inmediato: disparo REAL de CPU */
        return;
    }
}

void dma_trigger_timing(uint32_t timing) {
    for (int i = 0; i < 4; i++) {
        const DmaChannel *ch = &CHANNELS[i];
        uint16_t cnt_h = mem_read16(ch->cnt_h);
        if (!(cnt_h & DMA_CNTH_ENABLE)) {
            continue;
        }
        uint32_t ch_timing = (cnt_h >> DMA_CNTH_TIMING_SHIFT) & 0x3u;
        if (ch_timing != timing) {
            continue;
        }
        latch_src_on_enable(i, cnt_h); /* por si el enable se prendio por un camino que no notifica */
        /* Disparo de HARDWARE (VBlank/HBlank, llamado por ppu.c desde
         * adentro de advance_one_line()) -- no cobrar, ver comentario
         * en run_transfer(). */
        run_transfer(ch, cnt_h, 0);
    }
}

void dma_trigger_channel_if_matching(int channel_index, uint32_t timing) {
    const DmaChannel *ch = &CHANNELS[channel_index];
    uint16_t cnt_h = mem_read16(ch->cnt_h);
    if (!(cnt_h & DMA_CNTH_ENABLE)) {
        return;
    }
    uint32_t ch_timing = (cnt_h >> DMA_CNTH_TIMING_SHIFT) & 0x3u;
    if (ch_timing != timing) {
        return;
    }
    latch_src_on_enable(channel_index, cnt_h);
    /* Disparo de HARDWARE (timer overflow, llamado por audio.c desde
     * adentro de advance_one_line()) -- no cobrar, ver comentario en
     * run_transfer(). */
    run_transfer(ch, cnt_h, 0);
}
