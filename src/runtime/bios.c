/* HLE de las SWI de la BIOS del GBA (ver bios.h para el contexto
 * completo). `FindSwiCalls.java` (corregido para buscar tambien "svc",
 * el mnemonico que Ghidra usa para la MISMA instruccion en modo Thumb --
 * el primer intento solo buscaba "swi" y se perdio todas las de Thumb,
 * ver docs/DECISIONS.md 2026-10-19) encontro 11 sitios de llamada
 * reales en toda la ROM: 3x Div (0x06, dos en el mixer Sappy/M4A sin
 * liftear + una en un wrapper chico), CpuSet (0x0B), CpuFastSet (0x0C),
 * LZ77UnCompVram (0x12), ObjAffineSet (0x0F), RLUnCompVram (0x15) y
 * VBlankIntrWait (0x05) -- estos ultimos 5 en un cluster de wrappers
 * triviales ("svc N; bx lr") en 0x0804c8c0-0x0804c8f0.
 *
 * Implementadas: Div, CpuSet, CpuFastSet (deterministas, sin depender
 * de ningun loop de ejecucion), VBlankIntrWait (0x05, primera pieza de
 * la Fase 5 -- via un hook registrable, ver bios.h/scheduler.c, para no
 * forzar esa dependencia sobre los tests que no la necesitan), y
 * RLUnCompVram (0x15) y, agregadas al jugar de verdad con `sims_play`
 * sobre una partida GRABADA del usuario (ver docs/PROGRESS.md
 * 2026-12-07), LZ77UnCompWram (0x11) y RLUnCompWram (0x14) -- las dos
 * las llama la transición al salir de la pantalla de personalidad del
 * Sim. DEFERIDAS a proposito, documentadas en docs/DECISIONS.md:
 * Halt/Stop/IntrWait generico (0x02-0x04, sin ningun llamador real
 * confirmado en esta ROM, a diferencia de VBlankIntrWait),
 * ObjAffineSet (necesita la tabla de seno real de la BIOS, que no se
 * shippea), y LZ77UnCompVram (0x12, el mismo LZ77 que 0x11 pero
 * acumulando de a 16 bits; sin llamador confirmado todavia mas alla
 * del wrapper trivial -- cuando aparezca, es parametrizar
 * `swi_lz77_uncomp_wram()` igual que se hizo con RLUnComp).
 *
 * Numeros sin HLE: abortan con un mensaje claro en vez de seguir como
 * si nada (mismo criterio que dispatch_call() para direcciones no
 * resueltas -- CLAUDE.md principio 2, nunca adivinar).
 */
#include <stdio.h>
#include <stdlib.h>

#include "bios.h"
#include "bus.h"
#include "cycle_hook.h"

/* swi 0x06 (Div), GBATEK "Div": r0=dividendo, r1=divisor (ambos con
 * signo) -> r0=cociente (trunca hacia cero), r1=resto, r3=|cociente|.
 *
 * Quirk real documentado: si divisor==0, la BIOS real de hardware SE
 * CUELGA (bug conocido de la implementacion oficial de Nintendo). NO
 * se reproduce ese cuelgue aca -- ningun codigo lifteado hasta ahora
 * llama a esta SWI todavia (ver bios.h), asi que no hay ningun
 * comportamiento real que replicar con precision para ese caso; se
 * devuelve un resultado seguro y definido en vez de trabar el runtime.
 * Ver docs/DECISIONS.md (2026-10-19).
 */
static void swi_div(CpuState *cpu) {
    /* Costo real (ver docs/DECISIONS.md 2026-10-21 "modelar ciclos de
     * CPU", entrada de calibracion): la BIOS real implementa division
     * larga binaria sin signo, 1 bit de cociente por vuelta (hasta 32
     * vueltas para un dividendo de 32 bits) -- confirmado leyendo la
     * reimplementacion real de codigo abierto de la BIOS
     * (Cult-of-GBA/BIOS, bios_calls/math/division.s). Antes de esto,
     * esta SWI era gratis -- el mixer de audio real (FUN_03000c48) la
     * llama una vez por canal activo, hasta 32 veces por frame. ~150
     * ciclos es un promedio razonable (no el peor caso de 32 vueltas a
     * costo maximo), consistente con "aproximacion, no ciclo-exacto". */
    g_cpu_cycles += 150;
    int32_t number = (int32_t)cpu->r0;
    int32_t divisor = (int32_t)cpu->r1;
    if (divisor == 0) {
        cpu->r0 = 0;
        cpu->r1 = (uint32_t)number;
        cpu->r3 = 0;
        return;
    }
    int32_t quotient = number / divisor;
    int32_t remainder = number % divisor;
    cpu->r0 = (uint32_t)quotient;
    cpu->r1 = (uint32_t)remainder;
    cpu->r3 = (uint32_t)(quotient < 0 ? -quotient : quotient);
}

/* swi 0x0B (CpuSet) / swi 0x0C (CpuFastSet), GBATEK "CpuSet/CpuFastSet":
 * r0=origen, r1=destino, r2=modo (bits0-20=cantidad de unidades,
 * bit24=origen fijo/"fill" en vez de copiar, bit26=32 bits en vez de
 * 16 -- CpuFastSet siempre usa 32 bits y exige que la cantidad sea
 * multiplo de 8; si no lo es, el resto NO se copia, documentado en
 * GBATEK).
 */
static void swi_cpuset_common(CpuState *cpu, int is_fast) {
    uint32_t src = cpu->r0;
    uint32_t dst = cpu->r1;
    uint32_t mode = cpu->r2;
    uint32_t count = mode & UINT32_C(0x1FFFFF); /* bits 0-20 */
    int fixed_source = (mode & (UINT32_C(1) << 24)) != 0;
    int word32 = is_fast ? 1 : ((mode & (UINT32_C(1) << 26)) != 0);
    uint32_t size = word32 ? 4u : 2u;

    if (is_fast) {
        count &= ~UINT32_C(7); /* CpuFastSet: multiplo de 8, el resto no se copia */
    }

    /* Costo real de la SWI (GBATEK "BIOS Memory and Struct Fields" /
     * "SWI CpuSet(Fast)"): CpuFastSet siempre mueve words de a 2 ciclos
     * c/u (acceso secuencial a 32 bits); CpuSet depende del tamaño real
     * de la transferencia (3 por word, 2 por halfword, acceso no
     * secuencial) -- ver docs/DECISIONS.md 2026-10-21, "modelar ciclos
     * de CPU". Sin esto, una pantalla de carga (tipicamente CpuFastSet
     * sobre buffers grandes) seria gratis, justo el caso que el modelo
     * de ciclos busca evitar. */
    /* Wait-state real de ROM si el ORIGEN cae en ROM (ver
     * src/runtime/cycle_hook.h, cycle_rom_wait_extra() -- docs/
     * DECISIONS.md 2026-10-22, calibracion): mismo criterio que
     * dma.c -- GBATEK no distingue el origen del acceso para efectos
     * de wait-states, y esta ROM dispara CpuSet reales ROM->IWRAM
     * durante la inicializacion (ver docs/HARDWARE.md, "FUN_08039e78"/
     * "FUN_08016a48"). fixed_source nunca aplica a ROM en esta ROM
     * (seria un "fill" constante, no una copia real), pero el chequeo
     * de rango es sobre `src` tal cual llega, antes de cualquier
     * avance del loop de abajo. */
    uint32_t rom_extra_per_unit =
        (src >= UINT32_C(0x08000000) && src < UINT32_C(0x0A000000)) ? cycle_rom_wait_extra() : 0u;
    g_cpu_cycles += (uint64_t)count * (uint64_t)((is_fast ? 2 : (word32 ? 4 : 3)) + rom_extra_per_unit);

    for (uint32_t i = 0; i < count; i++) {
        if (word32) {
            mem_write32(dst, mem_read32(src));
        } else {
            mem_write16(dst, mem_read16(src));
        }
        dst += size;
        if (!fixed_source) {
            src += size;
        }
    }
}

/* swi 0x14 (RLUnCompWram) y swi 0x15 (RLUnCompVram), GBATEK: r0=puntero
 * a un header de 32 bits seguido de los datos comprimidos, r1=destino.
 * Header: bits4-7=tipo (3=run-length, no se valida: ningun llamador
 * real de esta ROM usa otro), bits8-31=tamaño real (bytes) de los
 * datos YA descomprimidos.
 *
 * Formato real (cada bloque empieza con un byte de "flag"):
 *   bit7=0 (sin comprimir): bits0-6+1 bytes siguientes, copiados tal
 *     cual.
 *   bit7=1 (comprimido): bits0-6+3 repeticiones de UN solo byte
 *     siguiente.
 *
 * Las dos variantes comparten el decodificador entero y se diferencian
 * SOLO en como escriben, que es la diferencia real del hardware:
 *   - "Vram" (0x15) solo puede escribir en unidades de 16 bits (GBATEK:
 *     VRAM no soporta escritura fiable de un solo byte), asi que la BIOS
 *     real acumula 2 bytes de salida y recien ahi hace un mem_write16.
 *   - "Wram" (0x14) escribe byte por byte, sin acumular.
 *
 * Llamadores reales confirmados, los dos encontrados jugando de verdad
 * (ningun numero se implementa "por las dudas", ver la cabecera de este
 * archivo): 0x15 en la transicion tras confirmar el idioma en el menu
 * (docs/DECISIONS.md 2026-11-23), y 0x14 al salir de la pantalla de
 * personalidad del Sim, con una partida grabada del usuario
 * (docs/PROGRESS.md 2026-12-07). */
static void swi_rluncomp_common(CpuState *cpu, int to_vram) {
    uint32_t src = cpu->r0;
    uint32_t dst = cpu->r1;
    uint32_t header = mem_read32(src);
    uint32_t size = header >> 8; /* tamaño real descomprimido, en bytes */
    src += 4;

    uint16_t pending_halfword = 0;
    int has_pending_byte = 0;
    uint32_t written = 0;

    while (written < size) {
        uint8_t flag = mem_read8(src++);
        int compressed = (flag & 0x80u) != 0;
        uint32_t run_len = compressed ? ((flag & 0x7Fu) + 3u) : ((flag & 0x7Fu) + 1u);
        uint8_t literal_byte = compressed ? mem_read8(src++) : 0;

        for (uint32_t i = 0; i < run_len && written < size; i++) {
            uint8_t out_byte = compressed ? literal_byte : mem_read8(src++);
            if (!to_vram) {
                /* Variante Wram (swi 0x14): el destino acepta escritura
                 * de un solo byte, asi que no hace falta acumular. */
                mem_write8(dst++, out_byte);
                written++;
                continue;
            }
            if (!has_pending_byte) {
                pending_halfword = out_byte;
                has_pending_byte = 1;
            } else {
                pending_halfword = (uint16_t)(pending_halfword | ((uint16_t)out_byte << 8));
                mem_write16(dst, pending_halfword);
                dst += 2;
                has_pending_byte = 0;
                pending_halfword = 0;
            }
            written++;
        }
    }
    if (to_vram && has_pending_byte) {
        /* Tamaño impar: la mitad alta queda en 0 -- no hay ningún dato
         * real que debiera ir ahí (ver GBATEK, no documenta este caso
         * con precisión; es el comportamiento razonable, no una
         * suposición arriesgada: nunca se "inventa" un byte leyendo
         * más allá del stream real). */
        mem_write16(dst, pending_halfword);
    }
}

/* swi 0x11 (LZ77UnCompWram), GBATEK "LZ77UnCompReadNormalWrite8bit":
 * r0 = puntero a un header de 32 bits seguido de los datos comprimidos,
 * r1 = destino. Header: bits4-7 = tipo (1 = LZ77), bits8-31 = tamaño
 * real de los datos YA descomprimidos, en bytes.
 *
 * Formato real: un byte de FLAGS seguido de 8 bloques; cada bit del
 * byte de flags describe un bloque, del bit 7 al bit 0 (MSB primero).
 *   bit = 0 -> bloque literal: 1 byte, copiado tal cual.
 *   bit = 1 -> bloque comprimido: 2 bytes que codifican una
 *              retro-referencia:
 *                byte0 = (largo - 3) << 4 | disp_alto
 *                byte1 = disp_bajo
 *                disp  = (disp_alto << 8) | disp_bajo
 *                largo = (byte0 >> 4) + 3
 *              y se copian `largo` bytes desde `destino - disp - 1`.
 *
 * El copiado de la retro-referencia es byte POR byte, leyendo del
 * destino a medida que se escribe: no es un detalle de implementacion
 * sino parte del formato -- cuando `disp + 1 < largo` la referencia se
 * SOLAPA consigo misma, y asi es como LZ77 expresa una repeticion (por
 * ejemplo disp=0 repite el ultimo byte `largo` veces). Copiarlo con un
 * memcpy de una sola pasada daria datos distintos.
 *
 * La variante "Wram" (esta) escribe de a un byte. La variante "Vram"
 * (swi 0x12) tiene que acumular de a 16 bits porque VRAM no soporta
 * escritura fiable de un solo byte -- sigue sin llamador real conocido
 * en esta ROM, asi que no se implementa, mismo criterio que el resto de
 * este archivo.
 *
 * Primer llamador real confirmado: la transicion al salir de la
 * pantalla de personalidad del Sim, encontrada con una partida grabada
 * del usuario (ver docs/PROGRESS.md 2026-12-07). */
static void swi_lz77_uncomp_common(CpuState *cpu, int to_vram) {
    uint32_t src = cpu->r0;
    uint32_t dst = cpu->r1;      /* proxima posicion LOGICA de salida */
    uint32_t header = mem_read32(src);
    uint32_t size = header >> 8; /* tamaño real descomprimido, en bytes */
    src += 4;

    /* Variante Vram: la salida se acumula de a 2 bytes. `pending_addr`
     * es la direccion del byte bajo que todavia no se escribio. */
    uint32_t pending_addr = 0;
    uint8_t  pending_byte = 0;
    int      has_pending = 0;

    /* La retro-referencia lee del DESTINO, y puede apuntar a un byte que
     * en la variante Vram todavia esta en el acumulador sin volcar (el
     * caso disp=0 es exactamente "repetir el byte anterior"). Leerlo de
     * memoria daria un valor viejo, asi que hay que devolver el
     * pendiente. */
    #define LZ77_READ_BACK(addr)         ((to_vram && has_pending && (addr) == pending_addr)             ? pending_byte : mem_read8(addr))

    uint32_t written = 0;
    while (written < size) {
        uint8_t flags = mem_read8(src++);
        for (int bit = 7; bit >= 0 && written < size; bit--) {
            uint32_t len;
            uint32_t disp = 0;
            int compressed = (flags & (1u << bit)) != 0;
            if (compressed) {
                uint8_t b0 = mem_read8(src++);
                uint8_t b1 = mem_read8(src++);
                disp = (uint32_t)((b0 & 0x0Fu) << 8) | b1;
                len  = (uint32_t)(b0 >> 4) + 3u;
            } else {
                len = 1u;
            }
            for (uint32_t i = 0; i < len && written < size; i++) {
                uint8_t out_byte = compressed ? LZ77_READ_BACK(dst - disp - 1u)
                                              : mem_read8(src++);
                if (!to_vram) {
                    mem_write8(dst, out_byte);
                } else if (!has_pending) {
                    pending_addr = dst;
                    pending_byte = out_byte;
                    has_pending = 1;
                } else {
                    mem_write16(pending_addr,
                                (uint16_t)(pending_byte | ((uint16_t)out_byte << 8)));
                    has_pending = 0;
                }
                dst++;
                written++;
            }
        }
    }
    if (to_vram && has_pending) {
        /* Tamaño impar: la mitad alta queda en 0 -- mismo criterio que
         * RLUnCompVram, nunca se inventa un byte leyendo mas alla del
         * stream real. */
        mem_write16(pending_addr, pending_byte);
    }
    #undef LZ77_READ_BACK
}

/* swi 0x09 (ArcTan) y swi 0x0A (ArcTan2), GBATEK "ArcTan"/"ArcTan2".
 *
 * ArcTan2: r0 = X (16 bits con signo), r1 = Y (16 bits con signo) ->
 * r0 = angulo en 0x0000..0xFFFF para 0 <= theta < 2*PI (o sea 0x4000 =
 * 90 grados, 0x8000 = 180, 0xC000 = 270).
 *
 * El polinomio de abajo NO es una aproximacion inventada: es el
 * algoritmo REAL de la BIOS de Nintendo, publicado en GBATEK y
 * reproducido igual en las reimplementaciones abiertas (Cult-of-GBA/
 * BIOS, la misma fuente que ya se uso para el costo de `Div`). Importa
 * que sea el mismo y no "uno bueno": el juego usa el resultado para
 * posicionar cosas en pantalla, asi que un angulo distinto por un LSB
 * se ve como un pixel corrido respecto del hardware real.
 *
 * `x` entra en punto fijo 1.14. */
static int32_t bios_arctan(int32_t x) {
    int32_t a = -((x * x) >> 14);
    int32_t b = ((0x00A9 * a) >> 14) + 0x0390;
    b = ((b * a) >> 14) + 0x091C;
    b = ((b * a) >> 14) + 0x0FB6;
    b = ((b * a) >> 14) + 0x16AA;
    b = ((b * a) >> 14) + 0x2081;
    b = ((b * a) >> 14) + 0x3651;
    b = ((b * a) >> 14) + 0xA2F9;
    return (x * b) >> 16;
}

/* Los cuatro cuadrantes, tal cual los resuelve la BIOS real: elige
 * dividir por el eje mas grande para que el argumento de ArcTan quede
 * siempre en [-1,1], y despues corrige el cuadrante con un offset. */
static void swi_arctan2(CpuState *cpu) {
    int32_t x = (int32_t)(int16_t)(uint16_t)cpu->r0;
    int32_t y = (int32_t)(int16_t)(uint16_t)cpu->r1;
    uint32_t result;

    if (y == 0) {
        result = (x < 0) ? 0x8000u : 0x0000u;
    } else if (x == 0) {
        result = (y < 0) ? 0xC000u : 0x4000u;
    } else if (y >= 0) {
        if (x >= 0) {
            result = (x >= y) ? (uint32_t)bios_arctan((y << 14) / x)
                              : (uint32_t)(0x4000 - bios_arctan((x << 14) / y));
        } else {
            result = (-x >= y) ? (uint32_t)(bios_arctan((y << 14) / x) + 0x8000)
                               : (uint32_t)(0x4000 - bios_arctan((x << 14) / y));
        }
    } else {
        if (x <= 0) {
            result = (-x > -y) ? (uint32_t)(bios_arctan((y << 14) / x) + 0x8000)
                               : (uint32_t)(0xC000 - bios_arctan((x << 14) / y));
        } else {
            result = (x >= -y) ? (uint32_t)(bios_arctan((y << 14) / x) + 0x10000)
                               : (uint32_t)(0xC000 - bios_arctan((x << 14) / y));
        }
    }
    cpu->r0 = result & 0xFFFFu;
}

static BiosVBlankWaitHook g_vblank_wait_hook = NULL;

void bios_set_vblank_wait_hook(BiosVBlankWaitHook hook) {
    g_vblank_wait_hook = hook;
}

void bios_swi(CpuState *cpu, uint32_t number) {
    switch (number) {
        case 0x06:
            swi_div(cpu);
            return;
        case 0x0B:
            swi_cpuset_common(cpu, 0);
            return;
        case 0x0C:
            swi_cpuset_common(cpu, 1);
            return;
        case 0x0A:
            swi_arctan2(cpu);
            return;
        case 0x11:
            swi_lz77_uncomp_common(cpu, 0);
            return;
        case 0x12:
            swi_lz77_uncomp_common(cpu, 1);
            return;
        case 0x14:
            swi_rluncomp_common(cpu, 0);
            return;
        case 0x15:
            swi_rluncomp_common(cpu, 1);
            return;
        case 0x05:
            /* VBlankIntrWait: unico llamador real confirmado de toda la
             * familia Halt/Stop/IntrWait en esta ROM (FUN_0804c8ec, ver
             * docs/HARDWARE.md) -- Halt (0x02)/Stop (0x03)/IntrWait
             * generico (0x04) siguen sin HLE, caen al default de abajo,
             * consistente con "no implementar sin llamador real". */
            if (!g_vblank_wait_hook) {
                fprintf(stderr,
                    "bios_swi: VBlankIntrWait (0x05) llamada de verdad "
                    "pero nadie registro bios_set_vblank_wait_hook() "
                    "todavia -- hace falta linkear src/runtime/scheduler.c "
                    "y registrarlo antes de ejecutar codigo lifteado real "
                    "(ver docs/DECISIONS.md)\n");
                abort();
            }
            g_vblank_wait_hook(cpu);
            return;
        default:
            fprintf(stderr,
                "bios_swi: numero de SWI sin HLE implementado todavia: 0x%02X "
                "(agregar el caso en src/runtime/bios.c cuando aparezca un "
                "llamador real -- ver docs/DECISIONS.md)\n",
                number);
            abort();
    }
}
