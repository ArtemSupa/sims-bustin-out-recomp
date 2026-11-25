#ifndef RECOMP_CYCLE_HOOK_H
#define RECOMP_CYCLE_HOOK_H

#include <stdint.h>

#include "cpu.h"
#include "bus.h"

/* Reloj de CPU: ciclos acumulados por el codigo lifteado (ver
 * tools/lifter/codegen.py, estimate_cycles()). Nunca se resetea durante
 * una corrida -- a 16.78 MHz un uint64_t desborda recien en ~35.000
 * anios, asi que no hace falta.
 *
 * NO vive en CpuState a proposito (ver docs/DECISIONS.md 2026-10-21):
 *   - cpu.h documenta que sus campos calzan 1:1 con los registros
 *     reales de Ghidra (ARM:LE:32:v4t); `cycles` no es un registro ARM,
 *     seria el primer campo que rompe esa regla.
 *   - scheduler_presync_if_wait_primitive() y scheduler_tick() guardan
 *     y restauran TODO el CpuState para simular el banking automatico
 *     de una interrupcion asincrona real -- eso REVERTIRIA el reloj si
 *     viviera ahi, que es contabilidad de software y debe seguir
 *     avanzando porque el tiempo si paso de verdad. Como global
 *     separado, el problema no existe: ningun save/restore lo toca. */
extern uint64_t g_cpu_cycles;

/* Hook opcional, liviano (sin depender de scheduler.c/ppu.c/timer.c/
 * irq.c), que el codigo generado llama en CADA branch_target de CADA
 * funcion lifteada (ver tools/lifter/codegen.py) -- por eso es inline y
 * se expone el puntero directo, a diferencia de dispatch_hook.c (que
 * se llama con mucha menos frecuencia, solo en saltos/llamadas
 * indirectas). Por defecto NULL = no hace nada: mismo criterio que
 * dispatch_set_presync_hook/bios_set_vblank_wait_hook -- los ~120
 * tests de funcion individual (que linkean tests/runtime/
 * mem_test_double.c, sin los subsistemas pesados) no registran nada y
 * mantienen su comportamiento EXACTO de antes de este archivo existir.
 * Solo test_boot.c lo registra, apuntando a scheduler_tick(). */
typedef void (*CycleTickHook)(CpuState *cpu);
extern CycleTickHook g_cycle_tick_hook;

/* Aviso de pila fuera de rango.
 *
 * Por que existe (ver docs/DECISIONS.md 2026-11-25): el bug del menu
 * principal congelado resulto ser un `sp` que se iba arriba del tope de
 * IWRAM (0x03008000). Como el hardware real ESPEJA IWRAM cada 32 KB
 * (GBATEK) y nuestro bus hace lo mismo con un modulo, los `pop`
 * siguientes leyeron del PRINCIPIO de IWRAM -- donde vive el codigo
 * copiado del driver de audio -- y devolvieron instrucciones como si
 * fueran datos (`r6 = 0xe3811902`, el primer word de FUN_03000024).
 *
 * El espejado es correcto y no hay que "arreglarlo". Lo que faltaba era
 * DARSE CUENTA: encontrar esto costo tres rondas de investigacion
 * (watchpoints, backtraces, una hipotesis falsa y un sospechoso
 * descartado) que este aviso habria resuelto en segundos senalando el
 * frame exacto del cruce.
 *
 * Es solo un aviso por stderr, una sola vez, nunca aborta: un `sp` raro
 * no es necesariamente fatal y no queremos romper un test por esto.
 * Cuesta una comparacion por instruccion (el truco del unsigned deja
 * una sola), despreciable al lado de lo que ya hace cycle_tick(). */
#define STACK_SANE_LO UINT32_C(0x03000000)
#define STACK_SANE_HI UINT32_C(0x03008000) /* tope real de IWRAM, exclusivo */

void cycle_report_bad_stack(uint32_t sp);

static inline void cycle_check_stack(const CpuState *cpu) {
    /* Una sola comparacion: si sp < LO, la resta se va por abajo y el
     * unsigned la vuelve enorme, asi que el mismo test cubre los dos
     * extremos. */
    if ((cpu->sp - STACK_SANE_LO) >= (STACK_SANE_HI - STACK_SANE_LO)) {
        cycle_report_bad_stack(cpu->sp);
    }
}

static inline void cycle_tick(CpuState *cpu) {
    cycle_check_stack(cpu);
    if (g_cycle_tick_hook) {
        g_cycle_tick_hook(cpu);
    }
}

void cycle_set_tick_hook(CycleTickHook hook);

/* Sobrecargo REAL de wait-states de ROM en el fetch de instruccion,
 * dependiente del valor ACTUAL de WAITCNT (0x04000204, GBATEK "Gamepak
 * Memory Wait Control") -- reemplaza el costo fijo que se usaba antes
 * (ver docs/DECISIONS.md 2026-10-22, calibracion): WAITCNT arranca en
 * su default de reset (N=4,S=2 ciclos para el wait state 0, bits2-3=00)
 * hasta que el juego lo reconfigura (esta ROM lo hace como el PRIMER
 * acto real de `main()`, antes de eso TODO el crt0 + el inicio de
 * `main()` corren bajo el default lento) -- un costo fijo calibrado
 * para el valor YA reconfigurado sobreestimaba la velocidad real de
 * ese tramo inicial por un factor de ~2.36x (medido contra BizHawk
 * real, el punto exacto de la copia de `_user_irq_handler` a IWRAM).
 * Se asume siempre N-cycle (el caso mas lento real, GBATEK tabla
 * 0..3->4,3,2,8) en vez de distinguir N/S real -- distinguir
 * requeriria trackear si el acceso anterior fue a la direccion
 * inmediatamente contigua, que esta aproximacion deliberada no modela
 * (ver el criterio ya establecido: "pacing razonable, no cycle-exact").
 * `tools/lifter/codegen.py` emite una llamada a esto, en vez de un
 * literal fijo, SOLO para instrucciones que viven en ROM real
 * (0x08000000-0x09FFFFFF) -- nunca para codigo ya copiado a IWRAM. */
static inline uint32_t cycle_rom_wait_extra(void) {
    static const uint32_t N_CYCLE_TABLE[4] = {4u, 3u, 2u, 8u};
    uint16_t waitcnt = mem_read16(UINT32_C(0x04000204));
    uint32_t ws0_first = (uint32_t)((waitcnt >> 2) & 0x3u);
    return N_CYCLE_TABLE[ws0_first] - 1u; /* CYCLE_BASE ya cuenta el 1er ciclo */
}

/* INTENTO REVERTIDO 2026-10-30 (distinguir N/S real en el FETCH,
 * ver abajo la nota de por que): un microbenchmark de un loop SOLO-
 * ESCRITURA (`FUN_08027a48`, el memset real del asignador de
 * memoria -- `stmia r0!,{r1}` repetido, SIN ningun LDM leyendo de
 * ROM) confirmo que real=14 ciclos/iteracion, y que agregar S para
 * las 4 instrucciones secuenciales del loop (todas menos la cabeza,
 * destino real de un salto) da 15 -- a 1 ciclo del real. PERO
 * aplicar el MISMO mecanismo al loop ya verificado de crt0
 * (`FUN_08000288`, que SI lee de ROM via LDM en cada vuelta) lo
 * rompio: de 30/35 exacto (con el fetch SIEMPRE en N, sin
 * distincion) a 22/29 -- una regresion clara. La diferencia real
 * (confirmada, no adivinada, por el patron ya documentado en
 * `docs/experiments/ns_s_cycle_model_2026-10-24.diff` y en
 * `gbarecomp`: "fetch de instruccion y acceso a dato COMPARTEN el
 * mismo rastreador de secuencialidad, porque comparten el mismo bus
 * fisico de GamePak") es que el LDM de crt0 lee de una direccion de
 * ROM lejana (el puntero `.data`, no cerca del codigo), rompiendo la
 * secuencialidad de LA FETCH SIGUIENTE tambien -- mecanismo que
 * intente modelar a mano tres veces esta sesion, con tres resultados
 * DISTINTOS y ninguno exacto. Mismo patron que ya causo DOS reversos
 * anteriores de este mismo modelo (2026-10-24, 2026-10-29): la
 * interaccion real entre fetch y acceso a datos es mas sutil que lo
 * que un modelo simple puede capturar de forma confiable a mano.
 *
 * SEGUNDO INTENTO, TAMBIEN REVERTIDO (2026-10-30, mismo dia): en vez
 * de gatear por "hay un LDM en el loop", se lo gateo por el bit REAL
 * de WAITCNT (bit14, GamePak Prefetch Buffer) -- hipotesis: con el
 * buffer deshabilitado (crt0, antes de que main() reconfigure
 * WAITCNT) el descuento S nunca se activa, preservando 30/35 exacto;
 * con el buffer habilitado (memset, despues de la reconfiguracion) el
 * descuento se activa para fetches address-secuenciales, dando 14
 * exacto. Los DOS microbenchmarks aislados pasaron exacto -- la
 * primera vez en 5 intentos (3 esta sesion, 2 en sesiones anteriores)
 * que el modelo N/S no necesito revertirse en el microbenchmark. PERO
 * la bateria completa contra `a_at_60.csv` (checkpoints reales ya
 * conocidos por BizHawk, ver docs/PROGRESS.md "tramo-oscillation") lo
 * reventó: entre `08037c0c` (savescan) y `08027d54` (~18 frames mas
 * tarde en el modelo, 26 en el real -- 8 frames de diferencia, ~2.08
 * millones de ciclos de descuento de mas sobre un tramo de ~5M). La
 * razon real: con el prefetch ON (como esta ROM lo deja desde el
 * primer acto de main()), CASI TODAS las instrucciones Thumb en
 * codigo lineal son address-secuenciales entre si -- el descuento de
 * 2 ciclos/instruccion se aplica casi universalmente, no solo en
 * loops cortos aislados. El GamePak real no sostiene ese descuento
 * indefinidamente: el buffer de prefetch tiene profundidad finita y
 * la CPU lo alcanza/vacia en codigo mas largo que los ~5 instrucciones
 * de los dos microbenchmarks usados para validar -- exactamente el
 * problema que gbarecomp modela con un stall de buffer completo
 * (`rwt_prefetch_stall`, puerto de `GBAMemoryStall` de mGBA), no con
 * un gate binario simple. CONCLUSION: un gate binario "secuencial +
 * prefetch-on => siempre S" generaliza mal, aun pasando los dos
 * microbenchmarks que lo originaron -- cualquier intento futuro de
 * modelar N/S real en el fetch necesita simular la PROFUNDIDAD del
 * buffer (cuantas instrucciones puede adelantar antes de que la CPU
 * lo vacie), no solo si el bit esta prendido. Revertido A PROPOSITO
 * por TERCERA vez -- las dos ganancias solidas de esta sesion (el fix
 * de `cycle_rom_wait_raw()` arriba, y el fix de doble cobro en
 * `dma.c`) quedan, verificadas cada una por separado contra la
 * bateria completa, no solo contra microbenchmarks aislados; esta
 * pieza NO. Queda documentado aca en detalle para que una futura
 * sesion no reintente ninguna de las dos variantes ya probadas sin
 * ver este historial, y para que sepa que el proximo intento (si
 * vale la pena) necesita modelar profundidad de buffer, no un gate
 * binario. */

/* Valor CRUDO de la tabla de WAITCNT (sin el "-1" de arriba) -- GBATEK es
 * explicito en que "4,3,2,8" SON los wait-states extra, y "el tiempo de
 * acceso real es 1 ciclo MAS esa cantidad de wait-states" (verificado
 * con WebFetch 2026-10-30, no adivinado: "the listed values... represent
 * ADDITIONAL wait-states, not total cycles"). `cycle_rom_wait_extra()`
 * de arriba resta 1 asumiendo que CYCLE_BASE ya cuenta ese primer ciclo
 * -- correcto para el FETCH de la instruccion (verificado empiricamente,
 * ver docs/DECISIONS.md 2026-10-30: microbenchmark real contra BizHawk
 * del loop `func_08000288`, el costo de fetch con la resta YA calza
 * exacto). Pero `cycle_mem_access_extra()` (abajo) necesita el valor
 * CRUDO para su propia formula de acceso a DATOS -- reusar
 * `cycle_rom_wait_extra()` ahi (restando 1 una SEGUNDA vez, sin
 * necesidad) fue el bug real encontrado con el mismo microbenchmark:
 * subestimaba el acceso de 32 bits a datos en ROM por exactamente 2
 * ciclos (confirmado: `ldmia r1!,{r0}` real cuesta 30/35 ciclos por
 * vuelta -- destino IWRAM/EWRAM -- contra 28/33 que daba el modelo
 * viejo; con este fix da 30/35 exacto). */
static inline uint32_t cycle_rom_wait_raw(void) {
    static const uint32_t N_CYCLE_TABLE[4] = {4u, 3u, 2u, 8u};
    uint16_t waitcnt = mem_read16(UINT32_C(0x04000204));
    uint32_t ws0_first = (uint32_t)((waitcnt >> 2) & 0x3u);
    return N_CYCLE_TABLE[ws0_first];
}

/* Sobrecargo REAL de wait-states por el DATO accedido (LOAD/STORE de una
 * instruccion lifteada), no por donde vive la instruccion misma (eso ya
 * lo cubre cycle_rom_wait_extra() arriba). Investigacion de la
 * divergencia de EWRAM del frame 1 (ver docs/DECISIONS.md 2026-10-22,
 * "EWRAM frame 1"): un primer intento cobro este costo DENTRO de
 * mem_read8/16/32 y mem_write8/16/32 (bus.c) y resulto arquitectonicamente roto --
 * esas funciones genericas las usa tambien el compositor de PPU
 * (hardware paralelo que nunca deberia costar ciclos de CPU) y las
 * herramientas de diagnostico (dump_region() de test_boot.c, que
 * alteraba el propio estado que queria observar), y ADEMAS dma.c ya
 * tiene su PROPIO modelo de costo ya calibrado (generic_cost, GBATEK
 * "DMA Transfers") que se sumaria por separado al mismo mem_read32/
 * mem_write32 que usa para copiar bytes -- doble cobro. La solucion real
 * (esta funcion) es la MISMA que ya se uso para cycle_rom_wait_extra():
 * que el COSTO LO ATRIBUYA QUIEN LLAMA, no la funcion generica del bus.
 * `tools/lifter/codegen.py` emite una llamada a esto SOLO junto a cada
 * LOAD/STORE real de una instruccion lifteada (nunca desde dma.c, nunca
 * desde el compositor, nunca desde diagnostico) -- exactamente el mismo
 * patron que ya evito el doble cobro real encontrado en dma.c (ver el
 * comentario de `charge_cpu_cycles` en run_transfer()).
 *
 * GBATEK "CPU Memory Access Cycles": EWRAM (Work RAM de 256 KB) tiene
 * bus externo de 16 bits con 2 wait-states FIJOS de fabrica -- a
 * diferencia de ROM, NO es configurable via WAITCNT -- entonces no hace
 * falta leer ningun registro: 3 ciclos reales para 8/16 bits, 6 para
 * 32 bits. El modelo ya asume 1 ciclo "gratis" (CYCLE_LOAD_FIRST/
 * CYCLE_STORE_EACH en codegen.py, calibrados para el caso IWRAM/interno)
 * por cada acceso, asi que el extra real es 3-1=2 (8/16 bit) o 6-1=5
 * (32 bit). Otras regiones (VRAM/paleta/IO/OAM) tambien tienen wait-
 * states reales segun GBATEK, pero NINGUNA se midio todavia como causa
 * de una divergencia real contra la traza golden -- agregar numeros sin
 * medir violaria el principio de este proyecto de no adivinar sin
 * verificar, asi que quedan en 0 (deferido, documentado en
 * docs/DECISIONS.md) hasta que una divergencia real los justifique.
 *
 * ROM como ORIGEN/DESTINO de un LOAD/STORE (no de un fetch de
 * instruccion -- eso ya lo cubre cycle_rom_wait_extra() arriba): GBATEK
 * no distingue "acceso a dato" de "acceso a instruccion" para efectos de
 * wait-states, los dos pagan la MISMA tabla de WAITCNT. Hallazgo real
 * (ver docs/DECISIONS.md 2026-10-23, re-medicion de la brecha de
 * calibracion de ciclos): el crt0 copia .data real de ROM a IWRAM/EWRAM
 * con un loop de software (LDR de ROM + STR al destino, func_08000288),
 * no con DMA -- cada LDR desde ROM no pagaba NINGUN wait-state extra
 * (esta funcion solo conocia EWRAM), subestimando miles de accesos
 * reales en el arranque. Acceso de 32 bits a ROM (bus real de 16 bits)
 * cuesta DOS accesos secuenciales de 16 bits -- se aproxima como
 * `2*N+1` (mismo criterio ya usado para EWRAM: no vale la pena
 * distinguir N real vs S real por separado, ver comentario de arriba),
 * reusando el mismo wait-state de WAITCNT que ya lee
 * cycle_rom_wait_extra(). */
static inline uint32_t cycle_mem_access_extra(uint32_t addr, uint32_t size_bytes) {
    if (addr >= UINT32_C(0x02000000) && addr < UINT32_C(0x03000000)) {
        return (size_bytes == 4u) ? 5u : 2u;
    }
    if (addr >= UINT32_C(0x08000000) && addr < UINT32_C(0x0A000000)) {
        uint32_t n = cycle_rom_wait_raw();
        return (size_bytes == 4u) ? (2u * n + 1u) : n;
    }
    return 0u;
}

/* SEXTO intento de modelar N/S real en el fetch de ROM (2026-10-30,
 * continuacion directa del QUINTO, revertido mas arriba en el
 * historial de git) -- este SI cerro, verificado contra las funciones
 * REALES y COMPILADAS de `gbarecomp` (no contra una re-derivacion a
 * mano) antes de tocar este archivo. Ver docs/DECISIONS.md 2026-10-30
 * "sexto intento" para el procedimiento completo.
 *
 * Se escribio un driver standalone (g++, fuera de este repo) que
 * enlaza directo `src/gba/gba_waitstates.cpp` de gbarecomp (su
 * implementacion REAL de `GBAMemoryStall`, cross-validada 495/495
 * contra mGBA) y se le alimentaron los MISMOS valores que este
 * proyecto ya usa, simulando los dos microbenchmarks de referencia
 * instruccion por instruccion. Primer resultado (reusando las
 * funciones de fetch -1'd de este proyecto, QUINTO intento): crt0
 * exacto, memset en 8 -- mismo resultado que ya se habia visto a
 * mano. Encontrado el bug real: el microbenchmark de credito
 * (`cycle_rom_prefetch_credit`) SI calzaba exacto contra la funcion
 * real de gbarecomp (-3 en ambos) -- el problema NO era el credito,
 * era la convencion del FETCH mismo.
 *
 * HALLAZGO REAL (confirmado con las funciones compiladas, probando
 * las dos convenciones posibles sobre los dos microbenchmarks a la
 * vez): el valor crudo de la tabla de WAITCNT (GBATEK "4,3,2,8" /
 * "2,1") es la EXTRA correcta tal cual, SIN restar 1, pero SOLO
 * cuando el buffer de prefetch esta HABILITADO (bit14). Cuando esta
 * DESHABILITADO (como en todo `crt0`, antes de que `main()`
 * reconfigure WAITCNT), hace falta restar 1 (la convencion que este
 * proyecto ya usaba desde antes). Es decir:
 *
 *     extra = prefetch_on ? tabla_cruda : (tabla_cruda - 1)
 *
 * Verificado que ESTA UNICA regla (gateada por el mismo bit real de
 * WAITCNT que ya se usa para el credito) da EXACTO simultaneamente en
 * los TRES casos conocidos: crt0 destino IWRAM (30), crt0 destino
 * EWRAM (35, prefetch OFF en ambos), y memset (14, prefetch ON) --
 * sin casos especiales, sin heuristicas de direccion. La diferencia
 * respecto al QUINTO intento (que tambien fallaba con un "-1
 * siempre"): aqui la resta de 1 aplica SOLO en la rama "prefetch
 * apagado", no incondicionalmente.
 *
 * No hay una explicacion fisica 100% confirmada de POR QUE el prefetch
 * agrega +1 al costo de un acceso no-secuencial (podria ser el
 * overhead real del circuito de prefetch intentando adelantarse
 * incluso en un fallo, o una particularidad de como GBATEK define la
 * tabla) -- se documenta como hallazgo EMPIRICO, verificado contra
 * tres mediciones reales independientes (BizHawk x2 + funciones
 * compiladas de gbarecomp x1), no como explicacion fisica certificada.
 * Si una futura divergencia nueva aparece, revisar esta asuncion
 * primero.
 *
 * `g_rom_next_fetch_is_n`: flag dinamico (true si la instruccion
 * ANTERIOR, en el flujo real de ejecucion, hizo un LOAD/STORE real) --
 * decide si ESTA instruccion cobra N o S. Reseteado naturalmente a 0
 * por cada fetch que lo consume (no necesita reset explicito en
 * branch_targets: el flag ya esta en 0 cuando se llega por una rama,
 * porque la rama misma no marca nada).
 *
 * `g_rom_prefetch_last_pc`: posicion real del buffer de prefetch
 * (puerto literal de `last_prefetched_pc` de gbarecomp/mGBA) -- evita
 * re-acreditar halfwords ya acreditados por un acceso cercano
 * anterior. */
extern uint32_t g_rom_next_fetch_is_n;
extern uint32_t g_rom_prefetch_last_pc;

/* Extra real de UN fetch de instruccion ROM -- `want_n` decide si se
 * usa la tabla de N (primer/no-secuencial) o la de S (segundo/
 * secuencial); ver el hallazgo de arriba para el porque de la resta
 * condicional. */
static inline uint32_t cycle_rom_fetch_extra(uint32_t want_n) {
    static const uint32_t N_CYCLE_TABLE[4] = {4u, 3u, 2u, 8u};
    static const uint32_t S_CYCLE_TABLE[2] = {2u, 1u};
    uint16_t waitcnt = mem_read16(UINT32_C(0x04000204));
    uint32_t raw;
    if (want_n) {
        raw = N_CYCLE_TABLE[(waitcnt >> 2) & 0x3u];
    } else {
        raw = S_CYCLE_TABLE[(waitcnt >> 4) & 0x1u];
    }
    int prefetch_on = (waitcnt & UINT32_C(0x4000)) != 0;
    return prefetch_on ? raw : (raw - 1u);
}

/* Costo real del fetch de ESTA instruccion ROM -- consume (lee y
 * limpia) `g_rom_next_fetch_is_n`. `tools/lifter/codegen.py` emite UNA
 * sola llamada a esto por instruccion ROM, en el mismo lugar donde
 * antes llamaba a `cycle_rom_wait_extra()` sin condicion. */
static inline uint32_t cycle_rom_fetch_cost(void) {
    uint32_t cost = cycle_rom_fetch_extra(g_rom_next_fetch_is_n);
    g_rom_next_fetch_is_n = 0u;
    return cost;
}

/* Marca que la PROXIMA instruccion ROM debe cobrar N -- llamado por
 * `tools/lifter/codegen.py` justo despues de cada LOAD/STORE real de
 * una instruccion que vive en ROM. INT_MULT queda deferido a proposito
 * (ninguno de los 2 microbenchmarks de referencia lo ejercita). */
static inline void cycle_rom_mark_next_fetch_n(void) {
    g_rom_next_fetch_is_n = 1u;
}

/* Puerto literal de `rwt_prefetch_stall` (gbarecomp
 * src/armv4t/runtime_wait_model.h), a su vez puerto de `GBAMemoryStall`
 * de mGBA (src/gba/memory.c, 1d201b22) -- verificado EXACTO (-3 para
 * el caso de referencia) contra la funcion real y compilada de
 * gbarecomp. `s`/`n` acá SIEMPRE son el valor CRUDO de la tabla (sin
 * la resta condicional de `cycle_rom_fetch_extra()`) porque esta
 * funcion solo corre cuando el prefetch YA esta confirmado encendido
 * (ver el chequeo de abajo) -- la resta de 1 nunca aplicaria aca.
 * `wait` es el costo YA cobrado de ESTE acceso a dato puntual (la
 * porcion generica de estimate_cycles() para este load/store +
 * cycle_mem_access_extra()); `addr` es la direccion del dato (si es
 * ROM/SRAM, >= 0x08000000, no hace nada -- ese acceso compite por el
 * bus del GamePak). Devuelve un DELTA (puede ser negativo) a sumar
 * directo a g_cpu_cycles. */
static inline int32_t cycle_rom_prefetch_credit(int32_t wait, uint32_t addr,
                                                uint32_t insn_pc, int thumb) {
    if (addr >= UINT32_C(0x08000000)) return 0;
    uint16_t waitcnt = mem_read16(UINT32_C(0x04000204));
    if (!(waitcnt & UINT32_C(0x4000))) return 0;

    static const uint32_t N_CYCLE_TABLE[4] = {4u, 3u, 2u, 8u};
    static const uint32_t S_CYCLE_TABLE[2] = {2u, 1u};
    int32_t n = (int32_t)N_CYCLE_TABLE[(waitcnt >> 2) & 0x3u];
    int32_t s = (int32_t)S_CYCLE_TABLE[(waitcnt >> 4) & 0x1u];

    uint32_t pc = insn_pc + (thumb ? 4u : 8u);

    int32_t previous_loads = 0;
    int32_t max_loads = 8;
    uint32_t dist = g_rom_prefetch_last_pc - pc;
    if (dist < 16u) {
        previous_loads = (int32_t)(dist >> 1);
        max_loads -= previous_loads;
    }

    int32_t stall = s + 1;
    int32_t loads = 1;
    while (stall < wait && loads < max_loads) {
        stall += s;
        ++loads;
    }
    g_rom_prefetch_last_pc = pc + 2u * (uint32_t)(loads + previous_loads - 1);

    int32_t adjusted = wait;
    if (stall > adjusted) adjusted = stall;
    adjusted -= (n - s);
    adjusted -= stall;

    return adjusted - wait;
}

/* Pone g_cpu_cycles en 0 -- solo para un test que corra mas de un
 * "boot" en el mismo proceso (hoy nadie lo necesita, cada test es su
 * propio proceso y los estaticos arrancan en 0 solos). Existe como UNA
 * funcion para que nunca se desincronice de scheduler_reset(), que
 * tiene que resetear el reloj de hardware (g_hw_cycles, src/runtime/
 * scheduler.c) junto con este en el mismo paso. */
void cycle_reset(void);

#endif /* RECOMP_CYCLE_HOOK_H */
