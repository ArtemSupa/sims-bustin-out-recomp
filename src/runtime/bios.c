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
 * RLUnCompVram (0x15, agregada al jugar de verdad con `sims_play` --
 * la transición tras confirmar el idioma en el menú la llama de
 * verdad, ver `swi_rluncomp_vram()` mas abajo). DEFERIDAS a proposito,
 * documentadas en docs/DECISIONS.md: Halt/Stop/IntrWait generico
 * (0x02-0x04, sin ningun llamador real confirmado en esta ROM, a
 * diferencia de VBlankIntrWait), ObjAffineSet (necesita la tabla de
 * seno real de la BIOS, que no se shippea), LZ77UnCompVram (mismo
 * algoritmo de descompresion que RLUnCompVram pero LZ77, sin ningun
 * llamador confirmado todavia mas alla del wrapper trivial).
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

/* swi 0x15 (RLUnCompVram), GBATEK "RLUnCompVram": r0=puntero a un
 * header de 32 bits seguido de los datos comprimidos, r1=destino.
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
 * La variante "Vram" (a diferencia de "Wram", swi 0x14, sin llamador
 * real todavia y por eso sin HLE) solo puede escribir en unidades de
 * 16 bits (GBATEK: VRAM no soporta escritura de un solo byte de forma
 * fiable) -- la BIOS real acumula 2 bytes de salida y recien ahi hace
 * un mem_write16 real. Primer llamador real confirmado en esta ROM:
 * la transición tras confirmar el idioma en el menú (ver
 * docs/DECISIONS.md), motivo por el que se implementa recién ahora
 * (antes sin llamador real, ver comentario de cabecera de este
 * archivo). */
static void swi_rluncomp_vram(CpuState *cpu) {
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
    if (has_pending_byte) {
        /* Tamaño impar: la mitad alta queda en 0 -- no hay ningún dato
         * real que debiera ir ahí (ver GBATEK, no documenta este caso
         * con precisión; es el comportamiento razonable, no una
         * suposición arriesgada: nunca se "inventa" un byte leyendo
         * más allá del stream real). */
        mem_write16(dst, pending_halfword);
    }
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
        case 0x15:
            swi_rluncomp_vram(cpu);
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
