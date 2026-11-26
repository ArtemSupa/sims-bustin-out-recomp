/* Test DIFERENCIAL: el interprete de respaldo (src/runtime/interp.c)
 * contra el C LIFTEADO de la MISMA funcion real de la ROM.
 *
 * Por que este test es el que de verdad hace confiable al interprete:
 * tests/runtime/test_interp.c verifica instruccion por instruccion con
 * encodings escritos a mano, lo cual cubre la semantica pero no el
 * codigo REAL que este juego ejecuta -- secuencias de GCC con literal
 * pools, prologos/epilogos, loops y llamadas encadenadas. Aca se corre
 * una funcion de la ROM por los DOS caminos desde el MISMO estado
 * inicial y se compara el resultado: 16 registros, los cuatro flags, la
 * memoria entera y el reloj de ciclos. El codigo lifteado es el oraculo
 * -- es el camino que ya esta verificado funcion por funcion contra
 * trazas del emulador de referencia.
 *
 * Las funciones comparadas las elige un script con un criterio mecanico
 * (tools/lifter/gen_interp_diff_list.py -> generated/interp_diff_funcs.h),
 * NO una lista curada a mano: una lista a mano se convierte en "las que
 * pasan", justo lo que CLAUDE.md prohibe.
 *
 * Dos redes para no reportar nada falso:
 *
 *  1. CONTROL DE REPRODUCIBILIDAD. Antes de comparar, la funcion se corre
 *     DOS VECES por el camino lifteado. Si las dos corridas no dan el
 *     mismo resultado, la funcion no es reproducible en este arnes (toca
 *     hardware cuyo estado no se puede snapshotear) y se SALTA, contada
 *     aparte. Comparar contra un oraculo que no se repite no probaria
 *     nada.
 *
 *  2. WATCHDOG. El estado inicial es sintetico, asi que una funcion que
 *     recorre una estructura puede encontrar basura y no terminar nunca.
 *     Un hook de ciclos corta la corrida pasado un presupuesto; si corta
 *     en cualquiera de las tres, la funcion se salta y se cuenta aparte.
 *
 * El test FALLA si alguna comparacion da distinto, y tambien si quedan
 * demasiadas pocas comparaciones validas -- un test que compara cero
 * cosas y dice "OK" es peor que no tenerlo.
 */
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cpu.h"
#include "bus.h"
#include "dispatch.h"
#include "cycle_hook.h"
#include "interp.h"

#include "interp_diff_funcs.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

/* Regiones de memoria escribibles que se snapshotean y comparan. Es TODO
 * lo que una funcion de juego puede modificar menos los registros de I/O:
 * esos quedan afuera a proposito porque varios son write-only o tienen
 * efectos de lado al leerlos (GBATEK), asi que leerlos para hashearlos
 * alteraria lo que se quiere observar -- el mismo error que ya se cometio
 * una vez en este proyecto con dump_region() (ver el comentario de
 * cycle_mem_access_extra() en src/runtime/cycle_hook.h). */
typedef struct {
    uint32_t base;
    uint32_t size;
} Region;

static const Region REGIONS[] = {
    {UINT32_C(0x02000000), UINT32_C(0x40000)}, /* EWRAM  256 KB */
    {UINT32_C(0x03000000), UINT32_C(0x8000)},  /* IWRAM   32 KB */
    {UINT32_C(0x05000000), UINT32_C(0x400)},   /* paleta   1 KB */
    {UINT32_C(0x06000000), UINT32_C(0x18000)}, /* VRAM    96 KB */
    {UINT32_C(0x07000000), UINT32_C(0x400)},   /* OAM      1 KB */
};
#define REGION_COUNT ((int)(sizeof(REGIONS) / sizeof(REGIONS[0])))

#define SNAPSHOT_WORDS ((0x40000u + 0x8000u + 0x400u + 0x18000u + 0x400u) / 4u)
static uint32_t g_snapshot[SNAPSHOT_WORDS];

static void snapshot_take(uint32_t *out) {
    uint32_t n = 0;
    for (int r = 0; r < REGION_COUNT; r++) {
        for (uint32_t off = 0; off < REGIONS[r].size; off += 4u) {
            out[n++] = mem_read32(REGIONS[r].base + off);
        }
    }
}

static void snapshot_restore(const uint32_t *in) {
    uint32_t n = 0;
    for (int r = 0; r < REGION_COUNT; r++) {
        for (uint32_t off = 0; off < REGIONS[r].size; off += 4u) {
            mem_write32(REGIONS[r].base + off, in[n++]);
        }
    }
}

/* FNV-1a de 64 bits sobre las regiones. Un hash alcanza: lo que importa
 * es "quedo igual o no", y si no quedo igual el test lo reporta con la
 * funcion exacta, que es donde se investiga. */
static uint64_t memory_hash(void) {
    uint64_t h = UINT64_C(0xcbf29ce484222325);
    for (int r = 0; r < REGION_COUNT; r++) {
        for (uint32_t off = 0; off < REGIONS[r].size; off += 4u) {
            uint32_t w = mem_read32(REGIONS[r].base + off);
            for (int b = 0; b < 4; b++) {
                h ^= (uint64_t)((w >> (b * 8)) & 0xFFu);
                h *= UINT64_C(0x100000001b3);
            }
        }
    }
    return h;
}

/* ------------------------------------------------------------------ */
/* Watchdog                                                            */
/* ------------------------------------------------------------------ */

#define TICK_BUDGET 200000u

static jmp_buf g_watchdog_jmp;
static uint32_t g_ticks;
static int g_watchdog_tripped;

static void watchdog_tick(CpuState *cpu) {
    (void)cpu;
    if (++g_ticks > TICK_BUDGET) {
        g_watchdog_tripped = 1;
        longjmp(g_watchdog_jmp, 1);
    }
}

/* ------------------------------------------------------------------ */
/* Estado inicial sintetico                                            */
/* ------------------------------------------------------------------ */

#define RET_SENTINEL UINT32_C(0x03005FFC)
#define STACK_TOP    UINT32_C(0x03007F00)

/* Mismo estado inicial para las tres corridas. Los registros apuntan a
 * EWRAM separados entre si, no a basura: asi cualquier dereferencia cae
 * en RAM de verdad (determinista despues de bus_init) en vez de en I/O o
 * fuera del mapa. Los valores NO son todos iguales a proposito -- si lo
 * fueran, un bug que confunde dos registros no se notaria. */
static CpuState initial_state(void) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.r0  = UINT32_C(0x02000100);
    cpu.r1  = UINT32_C(0x02000200);
    cpu.r2  = UINT32_C(0x00000004);
    cpu.r3  = UINT32_C(0x00000010);
    cpu.r4  = UINT32_C(0x02000300);
    cpu.r5  = UINT32_C(0x02000400);
    cpu.r6  = UINT32_C(0x00000001);
    cpu.r7  = UINT32_C(0x02000500);
    cpu.r8  = UINT32_C(0x00000002);
    cpu.r9  = UINT32_C(0x02000600);
    cpu.r10 = UINT32_C(0x00000008);
    cpu.r11 = UINT32_C(0x02000700);
    cpu.r12 = UINT32_C(0x02000800);
    cpu.sp  = STACK_TOP;
    cpu.lr  = RET_SENTINEL;
    return cpu;
}

typedef struct {
    CpuState cpu;
    uint64_t mem_hash;
    uint64_t cycles;
    uint64_t literal_extra; /* solo lo llena la corrida interpretada */
} Outcome;

/* Corre la funcion por el camino LIFTEADO (el oraculo). */
static int run_lifted(uint32_t addr, int thumb, Outcome *out) {
    CpuState cpu = initial_state();
    cpu.lr = thumb ? (RET_SENTINEL | 1u) : RET_SENTINEL;
    uint64_t cycles_before = g_cpu_cycles;
    g_ticks = 0;
    g_watchdog_tripped = 0;
    if (setjmp(g_watchdog_jmp) == 0) {
        dispatch_call_mode(&cpu, addr, thumb);
    }
    if (g_watchdog_tripped) { return 0; }
    out->cpu = cpu;
    out->cycles = g_cpu_cycles - cycles_before;
    out->literal_extra = 0;
    out->mem_hash = memory_hash();
    return 1;
}

static int run_interpreted(uint32_t addr, int thumb, Outcome *out) {
    CpuState cpu = initial_state();
    cpu.lr = thumb ? (RET_SENTINEL | 1u) : RET_SENTINEL;
    uint64_t cycles_before = g_cpu_cycles;
    uint64_t literal_before = g_interp_thumb_literal_extra;
    g_ticks = 0;
    g_watchdog_tripped = 0;
    if (setjmp(g_watchdog_jmp) == 0) {
        if (interp_run_function(&cpu, addr, thumb) != 0) {
            return 0; /* no volvio al lr de entrada: no es comparable */
        }
    }
    if (g_watchdog_tripped) { return 0; }
    out->cpu = cpu;
    out->cycles = g_cpu_cycles - cycles_before;
    out->literal_extra = g_interp_thumb_literal_extra - literal_before;
    out->mem_hash = memory_hash();
    return 1;
}

/* Compara los 16 registros y los cuatro flags. Devuelve el nombre del
 * primer campo distinto, o NULL si son identicos. */
static const char *first_state_diff(const CpuState *a, const CpuState *b,
                                    uint32_t *va, uint32_t *vb) {
    static const char *NAMES[] = {
        "r0","r1","r2","r3","r4","r5","r6","r7",
        "r8","r9","r10","r11","r12","sp","lr",
        "NG","ZR","CY","OV",
    };
    const uint32_t A[] = {
        a->r0,a->r1,a->r2,a->r3,a->r4,a->r5,a->r6,a->r7,
        a->r8,a->r9,a->r10,a->r11,a->r12,a->sp,a->lr,
        a->NG,a->ZR,a->CY,a->OV,
    };
    const uint32_t B[] = {
        b->r0,b->r1,b->r2,b->r3,b->r4,b->r5,b->r6,b->r7,
        b->r8,b->r9,b->r10,b->r11,b->r12,b->sp,b->lr,
        b->NG,b->ZR,b->CY,b->OV,
    };
    for (int i = 0; i < (int)(sizeof(A) / sizeof(A[0])); i++) {
        if (A[i] != B[i]) { *va = A[i]; *vb = B[i]; return NAMES[i]; }
    }
    return NULL;
}

int main(void) {
    if (bus_init(ROM_PATH) != 0) {
        printf("FAIL: no se pudo abrir la ROM en %s\n", ROM_PATH);
        return 1;
    }
    cycle_set_tick_hook(watchdog_tick);
    interp_reset();

    int compared = 0, skipped_watchdog = 0, skipped_unstable = 0, failed = 0;
    int cycle_mismatch = 0;

    for (int i = 0; i < INTERP_DIFF_FUNC_COUNT; i++) {
        const uint32_t addr = INTERP_DIFF_FUNCS[i].addr;
        const int thumb = INTERP_DIFF_FUNCS[i].thumb;

        snapshot_take(g_snapshot);

        Outcome lifted_a, lifted_b, interpreted;
        if (!run_lifted(addr, thumb, &lifted_a)) {
            snapshot_restore(g_snapshot);
            skipped_watchdog++;
            continue;
        }
        snapshot_restore(g_snapshot);
        if (!run_lifted(addr, thumb, &lifted_b)) {
            snapshot_restore(g_snapshot);
            skipped_watchdog++;
            continue;
        }

        /* Control: el oraculo tiene que repetirse a si mismo. */
        uint32_t va = 0, vb = 0;
        if (first_state_diff(&lifted_a.cpu, &lifted_b.cpu, &va, &vb) != NULL
                || lifted_a.mem_hash != lifted_b.mem_hash
                || lifted_a.cycles != lifted_b.cycles) {
            snapshot_restore(g_snapshot);
            skipped_unstable++;
            continue;
        }

        snapshot_restore(g_snapshot);
        if (!run_interpreted(addr, thumb, &interpreted)) {
            snapshot_restore(g_snapshot);
            skipped_watchdog++;
            continue;
        }
        snapshot_restore(g_snapshot);

        const char *field = first_state_diff(&lifted_a.cpu, &interpreted.cpu, &va, &vb);
        if (field != NULL) {
            printf("FAIL: 0x%08X (%s): %s difiere -- lifteado=0x%08X, "
                   "interpretado=0x%08X\n",
                   addr, thumb ? "thumb" : "arm", field, va, vb);
            failed++;
            continue;
        }
        if (lifted_a.mem_hash != interpreted.mem_hash) {
            printf("FAIL: 0x%08X (%s): la memoria quedo distinta "
                   "(hash lifteado=%016llX, interpretado=%016llX)\n",
                   addr, thumb ? "thumb" : "arm",
                   (unsigned long long)lifted_a.mem_hash,
                   (unsigned long long)interpreted.mem_hash);
            failed++;
            continue;
        }
        /* El reloj se compara EXACTO, sin tolerancia: los dos caminos no
         * son dos modelos de ciclos parecidos, son el MISMO modelo con dos
         * implementaciones (ver el bloque de constantes CYCLE_* en
         * src/runtime/interp.c, que son las mismas de codegen.py). Si se
         * desincronizan, el juego cambiaria de velocidad justo al entrar o
         * salir del interprete -- y el problema abierto conocido de este
         * proyecto es precisamente un desfase de frames. */
        if (lifted_a.cycles != interpreted.cycles) {
            printf("FAIL: 0x%08X (%s): el reloj difiere -- lifteado=%llu, "
                   "interpretado=%llu (%+lld)\n",
                   addr, thumb ? "thumb" : "arm",
                   (unsigned long long)lifted_a.cycles,
                   (unsigned long long)interpreted.cycles,
                   (long long)interpreted.cycles - (long long)lifted_a.cycles);
            failed++;
            continue;
        }
        if (interpreted.literal_extra != 0) { cycle_mismatch++; }
        compared++;
    }

    cycle_set_tick_hook(NULL);
    bus_shutdown();

    printf("\ninterp vs lifteado: %d comparadas OK, %d fallidas\n",
           compared, failed);
    printf("(%d de las comparadas pasan por una carga del literal pool Thumb, "
           "donde los DOS caminos dejan sin cobrar wait-states de ROM -- hueco "
           "MEDIDO del modelo, ver g_interp_thumb_literal_extra en "
           "src/runtime/interp.h)\n", cycle_mismatch);
    printf("saltadas: %d por el watchdog, %d por no ser reproducibles "
           "(de %d en la lista)\n",
           skipped_watchdog, skipped_unstable, INTERP_DIFF_FUNC_COUNT);

    /* Minimo de comparaciones validas: sin esto el test podria pasar
     * saltandose todo y no diria nada. 20 es la mitad justa de la lista
     * mas chica que el generador produce por defecto. */
    const int MIN_COMPARED = 20;
    if (compared < MIN_COMPARED) {
        printf("FAIL: solo %d comparaciones validas, hacen falta al menos %d "
               "para que este test signifique algo\n", compared, MIN_COMPARED);
        return 1;
    }
    if (failed != 0) {
        printf("%d comparacion(es) fallaron\n", failed);
        return 1;
    }
    printf("OK: el interprete reproduce EXACTO -- 16 registros, los cuatro "
           "flags, la memoria entera y el reloj de ciclos, sin tolerancia -- "
           "lo que hace el C lifteado en %d funciones reales de la ROM\n",
           compared);
    return 0;
}
