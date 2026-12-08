/* Interprete ARM7TDMI (ARMv4T) de respaldo -- ver src/runtime/interp.h
 * para el POR QUE y la relacion con el codigo lifteado.
 *
 * Alcance: TODO el set de instrucciones del ARM7TDMI que puede aparecer
 * en esta ROM -- ARM (procesamiento de datos, transferencias simples y
 * de bloque, halfword/signed, multiplicacion corta y larga, SWP, B/BL,
 * BX, SWI, MRS/MSR) y los 19 formatos de Thumb. Lo que NO esta es lo que
 * el ARM7TDMI del GBA fisicamente no tiene: instrucciones de
 * coprocesador y de punto flotante. Si aparece una, se avisa con la
 * direccion y el encoding exactos y se aborta -- nunca se sigue
 * ejecutando a ciegas (mismo criterio que tenia dispatch_call()).
 *
 * Decision de diseño clave: este archivo NO usa `cpu->pc` como registro
 * de trabajo. El codigo lifteado no mantiene `pc` instruccion por
 * instruccion (ver src/runtime/cpu.h), asi que no se puede confiar en su
 * valor al entrar ni dejarlo "correcto" al salir; el PC de la ejecucion
 * interpretada vive en la estructura `Ctx` local. Lo que SI se respeta es
 * la semantica real de LEER r15 (vale la direccion de la instruccion + 8
 * en ARM, + 4 en Thumb), que es de donde salen todos los accesos al
 * literal pool de esta ROM.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "interp.h"
#include "bus.h"
#include "bios.h"
#include "dispatch.h"
#include "cycle_hook.h"
#include "stack_balance.h"

#define ROM_BASE UINT32_C(0x08000000)
#define ROM_END  UINT32_C(0x0A000000)

/* Limite de seguridad. No es un presupuesto de rendimiento: es la red que
 * detecta "el `lr` de entrada no era una direccion de retorno valida"
 * (modo equivocado, entrada a media funcion) sin colgar el proceso para
 * siempre. Un frame completo de este juego son ~280.000 ciclos de CPU,
 * asi que 100 millones de instrucciones interpretadas en UNA sola
 * llamada es, con enorme margen, imposible para una funcion real. */
#define INTERP_MAX_INSNS UINT64_C(100000000)

uint64_t g_interp_insns = 0;
uint64_t g_interp_entries = 0;
uint64_t g_interp_thumb_literal_extra = 0;

/* ------------------------------------------------------------------ */
/* Registro ("log") de direcciones no resueltas                        */
/* ------------------------------------------------------------------ */

#define UNRESOLVED_MAX 512

typedef struct {
    uint32_t addr;
    int      thumb;
    uint64_t hits;
} Unresolved;

static Unresolved g_unresolved[UNRESOLVED_MAX];
static int        g_unresolved_n = 0;
static int        g_unresolved_overflow = 0;

static FILE *unresolved_log_file(void) {
    static FILE *f = NULL;
    static int tried = 0;
    if (!tried) {
        const char *path = getenv("RECOMP_INTERP_LOG");
        tried = 1;
        if (path && path[0]) {
            f = fopen(path, "w");
            if (f) {
                fprintf(f, "# direcciones que hubo que INTERPRETAR (no estaban en la\n"
                           "# tabla de despacho). Candidatas a agregar a\n"
                           "# symbols/functions.csv y liftear de verdad.\n"
                           "# address,mode\n");
            }
        }
    }
    return f;
}

void interp_log_unresolved(uint32_t addr, int thumb) {
    for (int i = 0; i < g_unresolved_n; i++) {
        if (g_unresolved[i].addr == addr && g_unresolved[i].thumb == thumb) {
            g_unresolved[i].hits++;
            return;
        }
    }
    if (g_unresolved_n >= UNRESOLVED_MAX) {
        if (!g_unresolved_overflow) {
            g_unresolved_overflow = 1;
            fprintf(stderr,
                "interp: mas de %d direcciones distintas sin liftear -- se deja de "
                "registrar (las %d primeras ya alcanzan para saber por donde "
                "empezar)\n", UNRESOLVED_MAX, UNRESOLVED_MAX);
        }
        return;
    }
    g_unresolved[g_unresolved_n].addr = addr;
    g_unresolved[g_unresolved_n].thumb = thumb;
    g_unresolved[g_unresolved_n].hits = 1;
    g_unresolved_n++;
    /* Una sola linea por direccion nueva: un juego a 60 fps llamaria a
     * esto miles de veces por segundo si no se deduplicara. */
    fprintf(stderr, "interp: 0x%08X (%s) no esta lifteada -- se interpreta\n",
            addr, thumb ? "thumb" : "arm");
    FILE *f = unresolved_log_file();
    if (f) {
        fprintf(f, "0x%08X,%s\n", addr, thumb ? "thumb" : "arm");
        fflush(f);
    }
}

int interp_unresolved_count(void) { return g_unresolved_n; }

uint32_t interp_unresolved_at(int index, int *thumb_out) {
    if (index < 0 || index >= g_unresolved_n) {
        if (thumb_out) { *thumb_out = 0; }
        return 0;
    }
    if (thumb_out) { *thumb_out = g_unresolved[index].thumb; }
    return g_unresolved[index].addr;
}

void interp_reset(void) {
    g_interp_insns = 0;
    g_interp_entries = 0;
    g_interp_thumb_literal_extra = 0;
    g_unresolved_n = 0;
    g_unresolved_overflow = 0;
}

/* ------------------------------------------------------------------ */
/* Contexto de una ejecucion interpretada                              */
/* ------------------------------------------------------------------ */

typedef struct {
    CpuState *cpu;
    uint32_t  pc;       /* direccion de la instruccion EN CURSO */
    uint32_t  next;     /* direccion de la siguiente (la escriben los saltos) */
    int       thumb;    /* modo actual */
    int       len;      /* largo en bytes de la instruccion en curso (2 o 4) */
    int       in_rom;   /* la instruccion en curso vive en ROM */
    int       loads;    /* lecturas ya cobradas en ESTA instruccion */
    int       branched; /* ya se cobro el castigo de rama de ESTA instruccion */
} Ctx;

/* ------------------------------------------------------------------ */
/* Acceso a registros                                                  */
/* ------------------------------------------------------------------ */

static uint32_t *reg_ptr(CpuState *cpu, uint32_t n) {
    switch (n) {
    case 0:  return &cpu->r0;
    case 1:  return &cpu->r1;
    case 2:  return &cpu->r2;
    case 3:  return &cpu->r3;
    case 4:  return &cpu->r4;
    case 5:  return &cpu->r5;
    case 6:  return &cpu->r6;
    case 7:  return &cpu->r7;
    case 8:  return &cpu->r8;
    case 9:  return &cpu->r9;
    case 10: return &cpu->r10;
    case 11: return &cpu->r11;
    case 12: return &cpu->r12;
    case 13: return &cpu->sp;
    case 14: return &cpu->lr;
    default: return &cpu->pc; /* r15: solo para no devolver NULL */
    }
}

/* Lectura de un registro con la semantica REAL de r15: el pipeline del
 * ARM7TDMI va dos instrucciones adelante, asi que leer r15 da la
 * direccion de la instruccion en curso + 8 (ARM) o + 4 (Thumb). `extra`
 * permite el caso especial de ARM: una instruccion con shift POR
 * REGISTRO lee r15 como +12 (ARM ARM / GBATEK). */
static uint32_t read_reg_ex(const Ctx *c, uint32_t n, uint32_t extra) {
    if (n == 15) {
        return c->pc + extra;
    }
    return *reg_ptr(c->cpu, n);
}

static uint32_t read_reg(const Ctx *c, uint32_t n) {
    return read_reg_ex(c, n, c->thumb ? 4u : 8u);
}

static void charge_branch(Ctx *c);

/* Escritura de un registro. Escribir r15 es un salto: se guarda en `next`
 * y se cobra el castigo de rama (igual que hace el lifter al ver un
 * BRANCHIND en el p-code). El modo NO cambia -- en ARMv4T solo `bx`
 * cambia de modo, y ese caso se maneja aparte. */
static void write_reg(Ctx *c, uint32_t n, uint32_t value) {
    if (n == 15) {
        charge_branch(c);
        c->next = c->thumb ? (value & ~UINT32_C(1)) : (value & ~UINT32_C(3));
        return;
    }
    *reg_ptr(c->cpu, n) = value;
}

/* ------------------------------------------------------------------ */
/* Flags y condiciones                                                 */
/* ------------------------------------------------------------------ */

static uint32_t pack_cpsr(const CpuState *cpu) {
    uint32_t v = cpu->cpsr & UINT32_C(0x0FFFFFFF);
    v |= (uint32_t)cpu->NG << 31;
    v |= (uint32_t)cpu->ZR << 30;
    v |= (uint32_t)cpu->CY << 29;
    v |= (uint32_t)cpu->OV << 28;
    return v;
}

static void unpack_cpsr_flags(CpuState *cpu, uint32_t v) {
    cpu->NG = (uint8_t)((v >> 31) & 1u);
    cpu->ZR = (uint8_t)((v >> 30) & 1u);
    cpu->CY = (uint8_t)((v >> 29) & 1u);
    cpu->OV = (uint8_t)((v >> 28) & 1u);
}

static int cond_passes(const CpuState *cpu, uint32_t cond) {
    switch (cond) {
    case 0x0: return cpu->ZR;                          /* EQ */
    case 0x1: return !cpu->ZR;                         /* NE */
    case 0x2: return cpu->CY;                          /* CS/HS */
    case 0x3: return !cpu->CY;                         /* CC/LO */
    case 0x4: return cpu->NG;                          /* MI */
    case 0x5: return !cpu->NG;                         /* PL */
    case 0x6: return cpu->OV;                          /* VS */
    case 0x7: return !cpu->OV;                         /* VC */
    case 0x8: return cpu->CY && !cpu->ZR;              /* HI */
    case 0x9: return !cpu->CY || cpu->ZR;              /* LS */
    case 0xA: return cpu->NG == cpu->OV;               /* GE */
    case 0xB: return cpu->NG != cpu->OV;               /* LT */
    case 0xC: return !cpu->ZR && (cpu->NG == cpu->OV); /* GT */
    case 0xD: return cpu->ZR || (cpu->NG != cpu->OV);  /* LE */
    case 0xE: return 1;                                /* AL */
    default:  return 0; /* 0xF = "NV": no existe en ARMv4T, nunca se toma */
    }
}

static void set_nz(CpuState *cpu, uint32_t result) {
    cpu->NG = (uint8_t)((result >> 31) & 1u);
    cpu->ZR = (uint8_t)(result == 0u);
}

/* Suma y resta con flags. Misma semantica que los helpers del codigo
 * lifteado (src/runtime/pcode_ops.h): el carry de una suma es el
 * desborde sin signo, y el de una resta es "NO hubo borrow". */
static uint32_t add_with_flags(CpuState *cpu, uint32_t a, uint32_t b, uint32_t carry_in) {
    uint64_t wide = (uint64_t)a + (uint64_t)b + (uint64_t)carry_in;
    uint32_t r = (uint32_t)wide;
    set_nz(cpu, r);
    cpu->CY = (uint8_t)((wide >> 32) & 1u);
    cpu->OV = (uint8_t)((((a ^ r) & (b ^ r)) >> 31) & 1u);
    return r;
}

static uint32_t sub_with_flags(CpuState *cpu, uint32_t a, uint32_t b, uint32_t carry_in) {
    /* a - b - (1 - carry_in): la forma en que el ARM define SBC/RSC, y de
     * la que SUB/CMP son el caso particular carry_in = 1. */
    uint64_t wide = (uint64_t)a + (uint64_t)(~b) + (uint64_t)carry_in;
    uint32_t r = (uint32_t)wide;
    set_nz(cpu, r);
    cpu->CY = (uint8_t)((wide >> 32) & 1u);
    cpu->OV = (uint8_t)((((a ^ b) & (a ^ r)) >> 31) & 1u);
    return r;
}

/* ------------------------------------------------------------------ */
/* Barrel shifter                                                      */
/* ------------------------------------------------------------------ */

static uint32_t ror32(uint32_t v, uint32_t n) {
    n &= 31u;
    return n ? ((v >> n) | (v << (32u - n))) : v;
}

/* Shift por cantidad INMEDIATA, con los cuatro casos especiales de
 * "cantidad 0" del ARM (ARM ARM / GBATEK): LSL #0 no hace nada, LSR #0 y
 * ASR #0 significan 32, y ROR #0 es RRX (rotacion de 33 bits a traves del
 * carry). */
static uint32_t shift_imm(uint32_t type, uint32_t value, uint32_t amount, uint8_t *carry) {
    switch (type) {
    case 0: /* LSL */
        if (amount == 0) { return value; }
        *carry = (uint8_t)((value >> (32u - amount)) & 1u);
        return value << amount;
    case 1: /* LSR */
        if (amount == 0) { *carry = (uint8_t)((value >> 31) & 1u); return 0u; }
        *carry = (uint8_t)((value >> (amount - 1u)) & 1u);
        return value >> amount;
    case 2: /* ASR */
        if (amount == 0 || amount >= 32u) {
            *carry = (uint8_t)((value >> 31) & 1u);
            return (uint32_t)((int32_t)value >> 31);
        }
        *carry = (uint8_t)((value >> (amount - 1u)) & 1u);
        return (uint32_t)((int32_t)value >> amount);
    default: /* ROR, o RRX si la cantidad es 0 */
        if (amount == 0) {
            uint32_t r = (uint32_t)(((uint32_t)*carry << 31) | (value >> 1));
            *carry = (uint8_t)(value & 1u);
            return r;
        }
        *carry = (uint8_t)((value >> (amount - 1u)) & 1u);
        return ror32(value, amount);
    }
}

/* Shift por cantidad en REGISTRO: cantidad 0 no toca el carry, y cada
 * caso >= 32 tiene su propia regla. */
static uint32_t shift_reg(uint32_t type, uint32_t value, uint32_t amount, uint8_t *carry) {
    if (amount == 0u) { return value; }
    switch (type) {
    case 0: /* LSL */
        if (amount < 32u) { *carry = (uint8_t)((value >> (32u - amount)) & 1u); return value << amount; }
        if (amount == 32u) { *carry = (uint8_t)(value & 1u); return 0u; }
        *carry = 0u; return 0u;
    case 1: /* LSR */
        if (amount < 32u) { *carry = (uint8_t)((value >> (amount - 1u)) & 1u); return value >> amount; }
        if (amount == 32u) { *carry = (uint8_t)((value >> 31) & 1u); return 0u; }
        *carry = 0u; return 0u;
    case 2: /* ASR */
        if (amount < 32u) {
            *carry = (uint8_t)((value >> (amount - 1u)) & 1u);
            return (uint32_t)((int32_t)value >> amount);
        }
        *carry = (uint8_t)((value >> 31) & 1u);
        return (uint32_t)((int32_t)value >> 31);
    default: /* ROR */
        if ((amount & 31u) == 0u) { *carry = (uint8_t)((value >> 31) & 1u); return value; }
        *carry = (uint8_t)((value >> ((amount & 31u) - 1u)) & 1u);
        return ror32(value, amount & 31u);
    }
}

/* ------------------------------------------------------------------ */
/* Modelo de ciclos -- replica el de tools/lifter/codegen.py            */
/* ------------------------------------------------------------------ */
/* Las constantes son las MISMAS que las CYCLE_* de codegen.py. Si una
 * cambia alla, tiene que cambiar aca: tests/runtime/test_interp.c compara
 * el reloj del interprete contra el de la funcion lifteada EQUIVALENTE,
 * asi que una desincronizacion rompe el test. */
#define CYCLE_BASE        1u
#define CYCLE_LOAD_FIRST  2u
#define CYCLE_LOAD_EXTRA  1u
#define CYCLE_STORE_EACH  1u
#define CYCLE_MULT        3u
#define CYCLE_BRANCH      2u
#define CYCLE_CALL_EXTRA  1u
#define CYCLE_SWI         9u

static void charge_branch(Ctx *c) {
    /* codegen.py: "un solo castigo por instruccion", aunque el p-code de
     * la instruccion tenga mas de una operacion de rama (tipico de una
     * instruccion condicional: una rama para saltear el cuerpo y otra
     * para el salto en si). */
    if (!c->branched) {
        g_cpu_cycles += CYCLE_BRANCH;
        c->branched = 1;
    }
}

/* Refill real del pipeline al TOMAR una rama cuyo destino vive en ROM --
 * aditivo sobre el costo normal, exactamente como lo emite codegen.py
 * para un CBRANCH/BRANCH con destino en ROM. */
static void charge_refill(uint32_t target) {
    if (target >= ROM_BASE && target < ROM_END) {
        g_cpu_cycles += cycle_rom_fetch_extra(1) + cycle_rom_fetch_extra(0);
    }
}

/* Lectura de memoria con todo el costo que le cobra el codigo lifteado:
 * wait-states del dato, el costo del acceso en si (2 el primero de la
 * instruccion, 1 cada uno despues) y -- solo si la instruccion vive en
 * ROM -- el marcado de "la proxima fetch es N" y el credito del buffer de
 * prefetch. */
static uint32_t interp_load(Ctx *c, uint32_t addr, uint32_t size) {
    g_cpu_cycles += cycle_mem_access_extra(addr, size);
    c->loads++;
    uint32_t base = (c->loads == 1) ? CYCLE_LOAD_FIRST : CYCLE_LOAD_EXTRA;
    g_cpu_cycles += base;
    if (c->in_rom) {
        cycle_rom_mark_next_fetch_n();
        /* El credito puede ser NEGATIVO: se suma a un uint64_t igual que
         * lo hace el codigo generado (aritmetica modular -- el total
         * nunca baja de cero). */
        g_cpu_cycles += (uint64_t)(int64_t)cycle_rom_prefetch_credit(
            (int32_t)(cycle_mem_access_extra(addr, size) + base),
            addr, c->pc, c->len == 2);
    }
    switch (size) {
    case 1:  return mem_read8(addr);
    case 2:  return mem_read16(addr);
    default: return mem_read32(addr);
    }
}

static void interp_store(Ctx *c, uint32_t addr, uint32_t size, uint32_t value) {
    g_cpu_cycles += cycle_mem_access_extra(addr, size);
    g_cpu_cycles += CYCLE_STORE_EACH;
    if (c->in_rom) {
        cycle_rom_mark_next_fetch_n();
        g_cpu_cycles += (uint64_t)(int64_t)cycle_rom_prefetch_credit(
            (int32_t)(cycle_mem_access_extra(addr, size) + CYCLE_STORE_EACH),
            addr, c->pc, c->len == 2);
    }
    switch (size) {
    case 1:  mem_write8(addr, (uint8_t)value); break;
    case 2:  mem_write16(addr, (uint16_t)value); break;
    default: mem_write32(addr, value); break;
    }
}

/* Carga del literal pool en Thumb (`ldr rd,[pc,#imm]`, formato 6).
 *
 * Cobra SOLO el costo base del acceso: ni los wait-states del dato, ni el
 * marcado de "la proxima fetch es N", ni el credito del buffer de
 * prefetch. Es un espejo DELIBERADO de lo que hace el lifter con esta
 * instruccion -- no un descuido. Ver g_interp_thumb_literal_extra en
 * interp.h para el analisis completo: Ghidra representa la forma Thumb de
 * esta carga como la lectura directa de un varnode RAM en vez de una
 * operacion LOAD, y la rama de `_translate_op()` que emite los
 * wait-states es la de LOAD.
 *
 * Por que espejarlo en vez de "arreglarlo" aca: el interprete existe para
 * que el juego siga corriendo donde no hay codigo lifteado, y para eso
 * tiene que correr a la MISMA velocidad que correria el codigo lifteado.
 * Un segundo modelo de ciclos -- aunque fuera el fisicamente correcto --
 * haria que el pacing cambie de regimen justo en los tramos nuevos y sin
 * verificar, en un proyecto cuyo problema abierto conocido es
 * precisamente un desfase de frames. Un solo modelo con dos
 * implementaciones identicas es una invariante mucho mas fuerte, y es la
 * que tests/runtime/test_interp_diff.c verifica exacto.
 *
 * Lo que SI se hace es MEDIR el hueco sin cobrarlo, en
 * g_interp_thumb_literal_extra: cuanto habria que agregar si el modelo
 * pasara a ser fisicamente correcto. Eso es dato util para la linea de
 * trabajo de calibracion, que es donde corresponde cambiarlo. */
static uint32_t interp_load_thumb_literal(Ctx *c, uint32_t addr) {
    c->loads++;
    g_cpu_cycles += (c->loads == 1) ? CYCLE_LOAD_FIRST : CYCLE_LOAD_EXTRA;
    g_interp_thumb_literal_extra += cycle_mem_access_extra(addr, 4);
    return mem_read32(addr);
}

/* Carga de palabra NO alineada: el ARM7TDMI no falla, rota el resultado
 * (GBATEK, "unaligned LDR"). GCC no genera esto, pero el codigo escrito a
 * mano del driver de audio podria, y hacerlo bien cuesta tres lineas. */
static uint32_t interp_load_word_rotated(Ctx *c, uint32_t addr) {
    uint32_t value = interp_load(c, addr & ~UINT32_C(3), 4);
    return ror32(value, (addr & 3u) * 8u);
}

/* ------------------------------------------------------------------ */
/* Error no recuperable                                                */
/* ------------------------------------------------------------------ */

static void interp_fatal(const Ctx *c, uint32_t insn, const char *what) {
    fprintf(stderr,
        "interp: %s en 0x%08X (%s), encoding=0x%08X\n"
        "  El ARM7TDMI del GBA no tiene coprocesador ni FPU, asi que esto\n"
        "  normalmente significa que la direccion de entrada o el modo\n"
        "  (ARM/Thumb) estaban mal -- la misma clase de bug que ya causo\n"
        "  cuatro fallas en este proyecto (ver docs/PROGRESS.md).\n",
        what, c->pc, c->thumb ? "thumb" : "arm", insn);
    abort();
}

/* ------------------------------------------------------------------ */
/* Ejecucion: modo ARM                                                 */
/* ------------------------------------------------------------------ */

static int popcount16(uint32_t v) {
    int n = 0;
    while (v) { n += (int)(v & 1u); v >>= 1; }
    return n;
}

static void arm_block_transfer(Ctx *c, uint32_t insn) {
    uint32_t P = (insn >> 24) & 1u, U = (insn >> 23) & 1u;
    uint32_t S = (insn >> 22) & 1u, W = (insn >> 21) & 1u, L = (insn >> 20) & 1u;
    uint32_t rn = (insn >> 16) & 0xFu;
    uint32_t list = insn & 0xFFFFu;
    int n = popcount16(list);

    if (n == 0) { return; } /* lista vacia: no aparece en codigo real */

    uint32_t base = read_reg(c, rn);
    uint32_t addr = U ? (base + (P ? 4u : 0u))
                      : (base - 4u * (uint32_t)n + (P ? 0u : 4u));
    uint32_t final_base = U ? (base + 4u * (uint32_t)n) : (base - 4u * (uint32_t)n);

    /* En un LDM el writeback va ANTES de las cargas: si `rn` esta en la
     * lista, el valor CARGADO gana (comportamiento real del ARM7). */
    if (L && W) { *reg_ptr(c->cpu, rn) = final_base; }

    for (uint32_t i = 0; i < 16u; i++) {
        if (!(list & (1u << i))) { continue; }
        if (L) {
            uint32_t value = interp_load(c, addr, 4);
            if (i == 15u) {
                charge_branch(c);
                c->next = value & ~UINT32_C(3);
                if (S) {
                    /* `ldm ... {pc}^`: restaura CPSR desde SPSR -- el
                     * retorno clasico de un handler de excepcion. El bit
                     * T del SPSR decide el modo al volver. */
                    c->cpu->cpsr = c->cpu->spsr;
                    unpack_cpsr_flags(c->cpu, c->cpu->spsr);
                    c->thumb = (int)((c->cpu->spsr >> 5) & 1u);
                    c->next = c->thumb ? (value & ~UINT32_C(1)) : (value & ~UINT32_C(3));
                }
            } else {
                *reg_ptr(c->cpu, i) = value;
            }
        } else {
            /* STM guarda el valor VIEJO de la base (writeback al final). */
            interp_store(c, addr, 4, read_reg_ex(c, i, 12u));
        }
        addr += 4u;
    }

    if (!L && W) { *reg_ptr(c->cpu, rn) = final_base; }
}

static void arm_single_transfer(Ctx *c, uint32_t insn) {
    uint32_t I = (insn >> 25) & 1u, P = (insn >> 24) & 1u, U = (insn >> 23) & 1u;
    uint32_t B = (insn >> 22) & 1u, W = (insn >> 21) & 1u, L = (insn >> 20) & 1u;
    uint32_t rn = (insn >> 16) & 0xFu, rd = (insn >> 12) & 0xFu;

    uint32_t offset;
    if (I) {
        uint8_t ignored = c->cpu->CY; /* el offset de un LDR/STR nunca toca el carry */
        offset = shift_imm((insn >> 5) & 3u, read_reg(c, insn & 0xFu),
                           (insn >> 7) & 0x1Fu, &ignored);
    } else {
        offset = insn & 0xFFFu;
    }

    uint32_t base = read_reg(c, rn);
    uint32_t addr = P ? (U ? base + offset : base - offset) : base;
    uint32_t writeback = U ? base + offset : base - offset;

    if (L) {
        uint32_t value = B ? interp_load(c, addr, 1) : interp_load_word_rotated(c, addr);
        /* El writeback va antes de escribir rd: si rd == rn, el valor
         * cargado tiene que ganar. */
        if ((!P || W) && rn != 15u) { *reg_ptr(c->cpu, rn) = writeback; }
        write_reg(c, rd, value);
    } else {
        interp_store(c, B ? addr : (addr & ~UINT32_C(3)), B ? 1u : 4u,
                     read_reg_ex(c, rd, 12u));
        if ((!P || W) && rn != 15u) { *reg_ptr(c->cpu, rn) = writeback; }
    }
}

static void arm_halfword_transfer(Ctx *c, uint32_t insn) {
    uint32_t P = (insn >> 24) & 1u, U = (insn >> 23) & 1u, I = (insn >> 22) & 1u;
    uint32_t W = (insn >> 21) & 1u, L = (insn >> 20) & 1u;
    uint32_t rn = (insn >> 16) & 0xFu, rd = (insn >> 12) & 0xFu;
    uint32_t sh = (insn >> 5) & 3u;

    uint32_t offset = I ? ((((insn >> 8) & 0xFu) << 4) | (insn & 0xFu))
                        : read_reg(c, insn & 0xFu);
    uint32_t base = read_reg(c, rn);
    uint32_t addr = P ? (U ? base + offset : base - offset) : base;
    uint32_t writeback = U ? base + offset : base - offset;

    if (L) {
        uint32_t value;
        if (sh == 1u) {        /* LDRH */
            value = interp_load(c, addr & ~UINT32_C(1), 2);
        } else if (sh == 2u) { /* LDRSB */
            value = (uint32_t)(int32_t)(int8_t)(uint8_t)interp_load(c, addr, 1);
        } else {               /* LDRSH */
            value = (uint32_t)(int32_t)(int16_t)(uint16_t)interp_load(c, addr & ~UINT32_C(1), 2);
        }
        if ((!P || W) && rn != 15u) { *reg_ptr(c->cpu, rn) = writeback; }
        write_reg(c, rd, value);
    } else {
        if (sh != 1u) { interp_fatal(c, insn, "LDRD/STRD (no existe en ARMv4T)"); }
        interp_store(c, addr & ~UINT32_C(1), 2, read_reg_ex(c, rd, 12u));
        if ((!P || W) && rn != 15u) { *reg_ptr(c->cpu, rn) = writeback; }
    }
}

static void arm_data_processing(Ctx *c, uint32_t insn) {
    uint32_t I = (insn >> 25) & 1u;
    uint32_t opc = (insn >> 21) & 0xFu;
    uint32_t S = (insn >> 20) & 1u;
    uint32_t rn = (insn >> 16) & 0xFu, rd = (insn >> 12) & 0xFu;
    CpuState *cpu = c->cpu;

    uint8_t shifter_carry = cpu->CY;
    uint32_t op2;
    /* Con shift POR REGISTRO, leer r15 da pc+12 en vez de pc+8. */
    uint32_t pc_extra = 8u;

    if (I) {
        uint32_t imm = insn & 0xFFu;
        uint32_t rot = ((insn >> 8) & 0xFu) * 2u;
        op2 = ror32(imm, rot);
        if (rot) { shifter_carry = (uint8_t)((op2 >> 31) & 1u); }
    } else if (insn & 0x10u) {
        uint32_t rs = (insn >> 8) & 0xFu;
        uint32_t amount = read_reg(c, rs) & 0xFFu;
        pc_extra = 12u;
        op2 = shift_reg((insn >> 5) & 3u, read_reg_ex(c, insn & 0xFu, pc_extra),
                        amount, &shifter_carry);
    } else {
        op2 = shift_imm((insn >> 5) & 3u, read_reg(c, insn & 0xFu),
                        (insn >> 7) & 0x1Fu, &shifter_carry);
    }

    uint32_t a = read_reg_ex(c, rn, pc_extra);
    uint32_t result = 0;
    int writes = 1;
    int logical = 1;

    switch (opc) {
    case 0x0: result = a & op2; break;  /* AND */
    case 0x1: result = a ^ op2; break;  /* EOR */
    case 0x2: logical = 0; result = S ? sub_with_flags(cpu, a, op2, 1u) : a - op2; break;  /* SUB */
    case 0x3: logical = 0; result = S ? sub_with_flags(cpu, op2, a, 1u) : op2 - a; break;  /* RSB */
    case 0x4: logical = 0; result = S ? add_with_flags(cpu, a, op2, 0u) : a + op2; break;  /* ADD */
    case 0x5: logical = 0; result = S ? add_with_flags(cpu, a, op2, cpu->CY)
                                      : a + op2 + cpu->CY; break;                          /* ADC */
    case 0x6: logical = 0; result = S ? sub_with_flags(cpu, a, op2, cpu->CY)
                                      : a - op2 - (1u - cpu->CY); break;                    /* SBC */
    case 0x7: logical = 0; result = S ? sub_with_flags(cpu, op2, a, cpu->CY)
                                      : op2 - a - (1u - cpu->CY); break;                    /* RSC */
    case 0x8: result = a & op2; writes = 0; break;  /* TST */
    case 0x9: result = a ^ op2; writes = 0; break;  /* TEQ */
    case 0xA: logical = 0; writes = 0; result = sub_with_flags(cpu, a, op2, 1u); break;  /* CMP */
    case 0xB: logical = 0; writes = 0; result = add_with_flags(cpu, a, op2, 0u); break;  /* CMN */
    case 0xC: result = a | op2; break;   /* ORR */
    case 0xD: result = op2; break;       /* MOV */
    case 0xE: result = a & ~op2; break;  /* BIC */
    default:  result = ~op2; break;      /* MVN */
    }

    if (S && logical) {
        /* Las operaciones logicas dejan V intacto y toman C del shifter. */
        set_nz(cpu, result);
        cpu->CY = shifter_carry;
    }

    if (!writes) { return; }

    if (rd == 15u && S) {
        /* `movs pc, lr`: ademas del salto, restaura CPSR desde SPSR. */
        cpu->cpsr = cpu->spsr;
        unpack_cpsr_flags(cpu, cpu->spsr);
        c->thumb = (int)((cpu->spsr >> 5) & 1u);
        charge_branch(c);
        c->next = c->thumb ? (result & ~UINT32_C(1)) : (result & ~UINT32_C(3));
        return;
    }
    write_reg(c, rd, result);
}

static void arm_multiply(Ctx *c, uint32_t insn) {
    uint32_t rd = (insn >> 16) & 0xFu, rn = (insn >> 12) & 0xFu;
    uint32_t rs = (insn >> 8) & 0xFu, rm = insn & 0xFu;
    uint32_t A = (insn >> 21) & 1u, S = (insn >> 20) & 1u;
    g_cpu_cycles += CYCLE_MULT;
    uint32_t result = read_reg(c, rm) * read_reg(c, rs);
    if (A) { result += read_reg(c, rn); }
    *reg_ptr(c->cpu, rd) = result;
    if (S) { set_nz(c->cpu, result); }
}

static void arm_multiply_long(Ctx *c, uint32_t insn) {
    uint32_t rdhi = (insn >> 16) & 0xFu, rdlo = (insn >> 12) & 0xFu;
    uint32_t rs = (insn >> 8) & 0xFu, rm = insn & 0xFu;
    uint32_t U = (insn >> 22) & 1u, A = (insn >> 21) & 1u, S = (insn >> 20) & 1u;
    g_cpu_cycles += CYCLE_MULT;
    uint64_t result;
    if (U) { /* bit 22 = 1: con signo */
        result = (uint64_t)((int64_t)(int32_t)read_reg(c, rm) *
                            (int64_t)(int32_t)read_reg(c, rs));
    } else {
        result = (uint64_t)read_reg(c, rm) * (uint64_t)read_reg(c, rs);
    }
    if (A) {
        result += ((uint64_t)read_reg(c, rdhi) << 32) | (uint64_t)read_reg(c, rdlo);
    }
    *reg_ptr(c->cpu, rdlo) = (uint32_t)result;
    *reg_ptr(c->cpu, rdhi) = (uint32_t)(result >> 32);
    if (S) {
        c->cpu->NG = (uint8_t)((result >> 63) & 1u);
        c->cpu->ZR = (uint8_t)(result == 0u);
    }
}

static void arm_swap(Ctx *c, uint32_t insn) {
    uint32_t rn = (insn >> 16) & 0xFu, rd = (insn >> 12) & 0xFu, rm = insn & 0xFu;
    uint32_t B = (insn >> 22) & 1u;
    uint32_t addr = read_reg(c, rn);
    uint32_t value = read_reg(c, rm);
    if (B) {
        uint32_t old = interp_load(c, addr, 1);
        interp_store(c, addr, 1, value);
        *reg_ptr(c->cpu, rd) = old;
    } else {
        uint32_t old = interp_load_word_rotated(c, addr);
        interp_store(c, addr & ~UINT32_C(3), 4, value);
        *reg_ptr(c->cpu, rd) = old;
    }
}

static void arm_psr_transfer(Ctx *c, uint32_t insn) {
    uint32_t spsr = (insn >> 22) & 1u;
    uint32_t to_psr = (insn >> 21) & 1u;
    CpuState *cpu = c->cpu;

    if (!to_psr) { /* MRS */
        uint32_t rd = (insn >> 12) & 0xFu;
        *reg_ptr(cpu, rd) = spsr ? cpu->spsr : pack_cpsr(cpu);
        return;
    }

    /* MSR */
    uint32_t value;
    if (insn & UINT32_C(0x02000000)) {
        value = ror32(insn & 0xFFu, ((insn >> 8) & 0xFu) * 2u);
    } else {
        value = read_reg(c, insn & 0xFu);
    }
    uint32_t mask = 0;
    if (insn & UINT32_C(0x00080000)) { mask |= UINT32_C(0xFF000000); } /* campo de flags */
    if (insn & UINT32_C(0x00010000)) { mask |= UINT32_C(0x000000FF); } /* campo de control */
    if (spsr) {
        cpu->spsr = (cpu->spsr & ~mask) | (value & mask);
    } else {
        uint32_t packed = (pack_cpsr(cpu) & ~mask) | (value & mask);
        cpu->cpsr = packed;
        unpack_cpsr_flags(cpu, packed);
    }
}

/* Llamada desde codigo interpretado a una direccion que SI esta lifteada:
 * se ejecuta la funcion verificada en vez de interpretarla. Devuelve 1 si
 * la resolvio asi. */
static int interp_try_lifted_call(Ctx *c, uint32_t target) {
    if (!dispatch_is_registered(target)) { return 0; }
    g_rom_next_fetch_is_n = 0u;
    dispatch_call(c->cpu, target);
    g_rom_next_fetch_is_n = 0u;
    return 1;
}

static void arm_exec(Ctx *c, uint32_t insn) {
    uint32_t cond = insn >> 28;
    if (cond != 0xEu) {
        /* Una instruccion condicional se traduce en p-code como una rama
         * que saltea el cuerpo -- de ahi el castigo de rama, se tome o
         * no (igual que estimate_cycles() de codegen.py). */
        charge_branch(c);
        if (!cond_passes(c->cpu, cond)) {
            charge_refill(c->next);
            return;
        }
    }

    if ((insn & UINT32_C(0x0FFFFFF0)) == UINT32_C(0x012FFF10)) { /* BX */
        uint32_t target = read_reg(c, insn & 0xFu);
        charge_branch(c);
        c->thumb = (int)(target & 1u);
        c->next = c->thumb ? (target & ~UINT32_C(1)) : (target & ~UINT32_C(3));
        return;
    }
    if ((insn & UINT32_C(0x0E000000)) == UINT32_C(0x0A000000)) { /* B / BL */
        int32_t offset = (int32_t)(insn << 8) >> 6; /* 24 bits con signo, x4 */
        uint32_t target = c->pc + 8u + (uint32_t)offset;
        charge_branch(c);
        if (insn & UINT32_C(0x01000000)) { /* BL */
            c->cpu->lr = c->pc + 4u;
            g_cpu_cycles += CYCLE_CALL_EXTRA;
            if (interp_try_lifted_call(c, target)) { return; }
            g_rom_next_fetch_is_n = 0u;
        } else {
            charge_refill(target);
        }
        c->next = target;
        return;
    }
    if ((insn & UINT32_C(0x0F000000)) == UINT32_C(0x0F000000)) { /* SWI */
        g_cpu_cycles += CYCLE_SWI;
        bios_swi(c->cpu, (insn >> 16) & 0xFFu);
        return;
    }
    if ((insn & UINT32_C(0x0E000000)) == UINT32_C(0x08000000)) {
        arm_block_transfer(c, insn);
        return;
    }
    if ((insn & UINT32_C(0x0C000000)) == UINT32_C(0x04000000)) {
        if ((insn & UINT32_C(0x0E000010)) == UINT32_C(0x06000010)) {
            interp_fatal(c, insn, "instruccion indefinida");
        }
        arm_single_transfer(c, insn);
        return;
    }
    if ((insn & UINT32_C(0x0C000000)) == UINT32_C(0x00000000)) {
        if ((insn & UINT32_C(0x0F8000F0)) == UINT32_C(0x00800090)) { arm_multiply_long(c, insn); return; }
        if ((insn & UINT32_C(0x0FC000F0)) == UINT32_C(0x00000090)) { arm_multiply(c, insn); return; }
        if ((insn & UINT32_C(0x0FB00FF0)) == UINT32_C(0x01000090)) { arm_swap(c, insn); return; }
        if (!(insn & UINT32_C(0x02000000)) && (insn & UINT32_C(0x90)) == UINT32_C(0x90)
                && (insn & UINT32_C(0x60)) != 0u) {
            arm_halfword_transfer(c, insn);
            return;
        }
        uint32_t opc = (insn >> 21) & 0xFu;
        if (opc >= 0x8u && opc <= 0xBu && !((insn >> 20) & 1u)) {
            arm_psr_transfer(c, insn);
            return;
        }
        arm_data_processing(c, insn);
        return;
    }
    interp_fatal(c, insn, "instruccion de coprocesador (el ARM7TDMI del GBA no tiene)");
}

/* ------------------------------------------------------------------ */
/* Ejecucion: modo Thumb (los 19 formatos del manual)                  */
/* ------------------------------------------------------------------ */

/* Valor que vale r15 en una instruccion Thumb que lo usa como base de
 * direccion: pc + 4 con el bit 1 en cero (GBATEK: "the value is forced to
 * word alignment"). */
static uint32_t thumb_pc_base(const Ctx *c) {
    return (c->pc + 4u) & ~UINT32_C(2);
}

static void thumb_push_pop(Ctx *c, uint16_t insn) {
    uint32_t L = (insn >> 11) & 1u, R = (insn >> 8) & 1u;
    uint32_t list = insn & 0xFFu;
    int n = popcount16(list) + (int)R;
    if (n == 0) { return; }
    CpuState *cpu = c->cpu;

    if (L) { /* POP */
        uint32_t addr = cpu->sp;
        for (uint32_t i = 0; i < 8u; i++) {
            if (list & (1u << i)) { *reg_ptr(cpu, i) = interp_load(c, addr, 4); addr += 4u; }
        }
        if (R) {
            uint32_t value = interp_load(c, addr, 4);
            addr += 4u;
            charge_branch(c);
            /* ARMv4T: `pop {pc}` NO cambia de modo -- el bit 0 se
             * descarta y se sigue en Thumb (el cambio de modo por bit 0
             * recien existe desde ARMv5). */
            c->next = value & ~UINT32_C(1);
        }
        cpu->sp = addr;
    } else { /* PUSH */
        uint32_t addr = cpu->sp - 4u * (uint32_t)n;
        cpu->sp = addr;
        for (uint32_t i = 0; i < 8u; i++) {
            if (list & (1u << i)) { interp_store(c, addr, 4, *reg_ptr(cpu, i)); addr += 4u; }
        }
        if (R) { interp_store(c, addr, 4, cpu->lr); }
    }
}

static void thumb_block_transfer(Ctx *c, uint16_t insn) {
    uint32_t L = (insn >> 11) & 1u, rb = (insn >> 8) & 7u;
    uint32_t list = insn & 0xFFu;
    int n = popcount16(list);
    if (n == 0) { return; }
    CpuState *cpu = c->cpu;
    uint32_t addr = *reg_ptr(cpu, rb);
    uint32_t final_base = addr + 4u * (uint32_t)n;
    if (L) { *reg_ptr(cpu, rb) = final_base; }
    for (uint32_t i = 0; i < 8u; i++) {
        if (!(list & (1u << i))) { continue; }
        if (L) { *reg_ptr(cpu, i) = interp_load(c, addr, 4); }
        else   { interp_store(c, addr, 4, *reg_ptr(cpu, i)); }
        addr += 4u;
    }
    if (!L) { *reg_ptr(cpu, rb) = final_base; }
}

static void thumb_alu(Ctx *c, uint16_t insn) {
    uint32_t op = (uint32_t)((insn >> 6) & 0xFu);
    uint32_t rs = (uint32_t)((insn >> 3) & 7u), rd = (uint32_t)(insn & 7u);
    CpuState *cpu = c->cpu;
    uint32_t a = *reg_ptr(cpu, rd), b = *reg_ptr(cpu, rs);
    uint8_t carry = cpu->CY;
    uint32_t r;

    switch (op) {
    case 0x0: r = a & b;  *reg_ptr(cpu, rd) = r; set_nz(cpu, r); break; /* AND */
    case 0x1: r = a ^ b;  *reg_ptr(cpu, rd) = r; set_nz(cpu, r); break; /* EOR */
    case 0x2: r = shift_reg(0, a, b & 0xFFu, &carry); *reg_ptr(cpu, rd) = r;
              set_nz(cpu, r); cpu->CY = carry; break;                   /* LSL */
    case 0x3: r = shift_reg(1, a, b & 0xFFu, &carry); *reg_ptr(cpu, rd) = r;
              set_nz(cpu, r); cpu->CY = carry; break;                   /* LSR */
    case 0x4: r = shift_reg(2, a, b & 0xFFu, &carry); *reg_ptr(cpu, rd) = r;
              set_nz(cpu, r); cpu->CY = carry; break;                   /* ASR */
    case 0x5: *reg_ptr(cpu, rd) = add_with_flags(cpu, a, b, cpu->CY); break; /* ADC */
    case 0x6: *reg_ptr(cpu, rd) = sub_with_flags(cpu, a, b, cpu->CY); break; /* SBC */
    case 0x7: r = shift_reg(3, a, b & 0xFFu, &carry); *reg_ptr(cpu, rd) = r;
              set_nz(cpu, r); cpu->CY = carry; break;                   /* ROR */
    case 0x8: set_nz(cpu, a & b); break;                                /* TST */
    case 0x9: *reg_ptr(cpu, rd) = sub_with_flags(cpu, 0u, b, 1u); break;/* NEG */
    case 0xA: (void)sub_with_flags(cpu, a, b, 1u); break;               /* CMP */
    case 0xB: (void)add_with_flags(cpu, a, b, 0u); break;               /* CMN */
    case 0xC: r = a | b;  *reg_ptr(cpu, rd) = r; set_nz(cpu, r); break; /* ORR */
    case 0xD: g_cpu_cycles += CYCLE_MULT; r = a * b;
              *reg_ptr(cpu, rd) = r; set_nz(cpu, r); break;             /* MUL */
    case 0xE: r = a & ~b; *reg_ptr(cpu, rd) = r; set_nz(cpu, r); break; /* BIC */
    default:  r = ~b;     *reg_ptr(cpu, rd) = r; set_nz(cpu, r); break; /* MVN */
    }
}

static void thumb_hi_reg(Ctx *c, uint16_t insn) {
    uint32_t op = (uint32_t)((insn >> 8) & 3u);
    uint32_t h1 = (uint32_t)((insn >> 7) & 1u), h2 = (uint32_t)((insn >> 6) & 1u);
    uint32_t rs = (uint32_t)(((insn >> 3) & 7u) | (h2 << 3));
    uint32_t rd = (uint32_t)((insn & 7u) | (h1 << 3));

    if (op == 3u) { /* BX */
        uint32_t target = read_reg(c, rs);
        charge_branch(c);
        c->thumb = (int)(target & 1u);
        c->next = c->thumb ? (target & ~UINT32_C(1)) : (target & ~UINT32_C(3));
        return;
    }
    uint32_t a = read_reg(c, rd), b = read_reg(c, rs);
    if (op == 0u) {        /* ADD (no toca flags) */
        write_reg(c, rd, a + b);
    } else if (op == 1u) { /* CMP (solo flags) */
        (void)sub_with_flags(c->cpu, a, b, 1u);
    } else {               /* MOV (no toca flags) */
        write_reg(c, rd, b);
    }
}

static void thumb_exec(Ctx *c, uint16_t insn) {
    CpuState *cpu = c->cpu;

    if ((insn & 0xF800u) == 0x1800u) {               /* formato 2: ADD/SUB */
        uint32_t I = (uint32_t)((insn >> 10) & 1u), sub = (uint32_t)((insn >> 9) & 1u);
        uint32_t rn = (uint32_t)((insn >> 6) & 7u);
        uint32_t rs = (uint32_t)((insn >> 3) & 7u), rd = (uint32_t)(insn & 7u);
        uint32_t b = I ? rn : *reg_ptr(cpu, rn);
        uint32_t a = *reg_ptr(cpu, rs);
        *reg_ptr(cpu, rd) = sub ? sub_with_flags(cpu, a, b, 1u)
                                : add_with_flags(cpu, a, b, 0u);
        return;
    }
    if ((insn & 0xE000u) == 0x0000u) {               /* formato 1: shift inmediato */
        uint32_t op = (uint32_t)((insn >> 11) & 3u);
        uint32_t amount = (uint32_t)((insn >> 6) & 0x1Fu);
        uint32_t rs = (uint32_t)((insn >> 3) & 7u), rd = (uint32_t)(insn & 7u);
        uint8_t carry = cpu->CY;
        /* LSL #0 es un MOV puro (no toca C); LSR #0 y ASR #0 significan
         * 32, igual que en ARM -- shift_imm() ya lo implementa. */
        uint32_t r = shift_imm(op, *reg_ptr(cpu, rs), amount, &carry);
        *reg_ptr(cpu, rd) = r;
        set_nz(cpu, r);
        cpu->CY = carry;
        return;
    }
    if ((insn & 0xE000u) == 0x2000u) {               /* formato 3: inmediato de 8 bits */
        uint32_t op = (uint32_t)((insn >> 11) & 3u);
        uint32_t rd = (uint32_t)((insn >> 8) & 7u);
        uint32_t imm = (uint32_t)(insn & 0xFFu);
        switch (op) {
        case 0: *reg_ptr(cpu, rd) = imm; set_nz(cpu, imm); break;                 /* MOV */
        case 1: (void)sub_with_flags(cpu, *reg_ptr(cpu, rd), imm, 1u); break;     /* CMP */
        case 2: *reg_ptr(cpu, rd) = add_with_flags(cpu, *reg_ptr(cpu, rd), imm, 0u); break; /* ADD */
        default: *reg_ptr(cpu, rd) = sub_with_flags(cpu, *reg_ptr(cpu, rd), imm, 1u); break; /* SUB */
        }
        return;
    }
    if ((insn & 0xFC00u) == 0x4000u) { thumb_alu(c, insn); return; }      /* formato 4 */
    if ((insn & 0xFC00u) == 0x4400u) { thumb_hi_reg(c, insn); return; }   /* formato 5 */
    if ((insn & 0xF800u) == 0x4800u) {               /* formato 6: ldr pc-relativo */
        uint32_t rd = (uint32_t)((insn >> 8) & 7u);
        uint32_t addr = thumb_pc_base(c) + (uint32_t)(insn & 0xFFu) * 4u;
        *reg_ptr(cpu, rd) = interp_load_thumb_literal(c, addr);
        return;
    }
    if ((insn & 0xF200u) == 0x5000u) {               /* formato 7: ldr/str reg offset */
        uint32_t L = (uint32_t)((insn >> 11) & 1u), B = (uint32_t)((insn >> 10) & 1u);
        uint32_t ro = (uint32_t)((insn >> 6) & 7u), rb = (uint32_t)((insn >> 3) & 7u);
        uint32_t rd = (uint32_t)(insn & 7u);
        uint32_t addr = *reg_ptr(cpu, rb) + *reg_ptr(cpu, ro);
        if (L) {
            *reg_ptr(cpu, rd) = B ? interp_load(c, addr, 1)
                                  : interp_load_word_rotated(c, addr);
        } else {
            interp_store(c, B ? addr : (addr & ~UINT32_C(3)), B ? 1u : 4u,
                         *reg_ptr(cpu, rd));
        }
        return;
    }
    if ((insn & 0xF200u) == 0x5200u) {               /* formato 8: halfword/signed reg */
        uint32_t H = (uint32_t)((insn >> 11) & 1u), S = (uint32_t)((insn >> 10) & 1u);
        uint32_t ro = (uint32_t)((insn >> 6) & 7u), rb = (uint32_t)((insn >> 3) & 7u);
        uint32_t rd = (uint32_t)(insn & 7u);
        uint32_t addr = *reg_ptr(cpu, rb) + *reg_ptr(cpu, ro);
        if (!S && !H) {        /* STRH */
            interp_store(c, addr & ~UINT32_C(1), 2, *reg_ptr(cpu, rd));
        } else if (!S) {       /* LDRH */
            *reg_ptr(cpu, rd) = interp_load(c, addr & ~UINT32_C(1), 2);
        } else if (!H) {       /* LDRSB */
            *reg_ptr(cpu, rd) = (uint32_t)(int32_t)(int8_t)(uint8_t)interp_load(c, addr, 1);
        } else {               /* LDRSH */
            *reg_ptr(cpu, rd) = (uint32_t)(int32_t)(int16_t)(uint16_t)
                                interp_load(c, addr & ~UINT32_C(1), 2);
        }
        return;
    }
    if ((insn & 0xE000u) == 0x6000u) {               /* formato 9: ldr/str imm5 */
        uint32_t B = (uint32_t)((insn >> 12) & 1u), L = (uint32_t)((insn >> 11) & 1u);
        uint32_t off = (uint32_t)((insn >> 6) & 0x1Fu);
        uint32_t rb = (uint32_t)((insn >> 3) & 7u), rd = (uint32_t)(insn & 7u);
        uint32_t addr = *reg_ptr(cpu, rb) + (B ? off : off * 4u);
        if (L) {
            *reg_ptr(cpu, rd) = B ? interp_load(c, addr, 1)
                                  : interp_load_word_rotated(c, addr);
        } else {
            interp_store(c, B ? addr : (addr & ~UINT32_C(3)), B ? 1u : 4u,
                         *reg_ptr(cpu, rd));
        }
        return;
    }
    if ((insn & 0xF000u) == 0x8000u) {               /* formato 10: ldrh/strh imm5 */
        uint32_t L = (uint32_t)((insn >> 11) & 1u);
        uint32_t off = (uint32_t)((insn >> 6) & 0x1Fu) * 2u;
        uint32_t rb = (uint32_t)((insn >> 3) & 7u), rd = (uint32_t)(insn & 7u);
        uint32_t addr = (*reg_ptr(cpu, rb) + off) & ~UINT32_C(1);
        if (L) { *reg_ptr(cpu, rd) = interp_load(c, addr, 2); }
        else   { interp_store(c, addr, 2, *reg_ptr(cpu, rd)); }
        return;
    }
    if ((insn & 0xF000u) == 0x9000u) {               /* formato 11: relativo a sp */
        uint32_t L = (uint32_t)((insn >> 11) & 1u);
        uint32_t rd = (uint32_t)((insn >> 8) & 7u);
        uint32_t addr = cpu->sp + (uint32_t)(insn & 0xFFu) * 4u;
        if (L) { *reg_ptr(cpu, rd) = interp_load_word_rotated(c, addr); }
        else   { interp_store(c, addr & ~UINT32_C(3), 4, *reg_ptr(cpu, rd)); }
        return;
    }
    if ((insn & 0xF000u) == 0xA000u) {               /* formato 12: direccion */
        uint32_t use_sp = (uint32_t)((insn >> 11) & 1u);
        uint32_t rd = (uint32_t)((insn >> 8) & 7u);
        uint32_t imm = (uint32_t)(insn & 0xFFu) * 4u;
        *reg_ptr(cpu, rd) = (use_sp ? cpu->sp : thumb_pc_base(c)) + imm;
        return;
    }
    if ((insn & 0xFF00u) == 0xB000u) {               /* formato 13: add sp, imm */
        uint32_t neg = (uint32_t)((insn >> 7) & 1u);
        uint32_t imm = (uint32_t)(insn & 0x7Fu) * 4u;
        cpu->sp = neg ? (cpu->sp - imm) : (cpu->sp + imm);
        return;
    }
    if ((insn & 0xF600u) == 0xB400u) { thumb_push_pop(c, insn); return; } /* formato 14 */
    if ((insn & 0xF000u) == 0xC000u) { thumb_block_transfer(c, insn); return; } /* formato 15 */
    if ((insn & 0xFF00u) == 0xDF00u) {               /* formato 17: swi */
        g_cpu_cycles += CYCLE_SWI;
        bios_swi(cpu, (uint32_t)(insn & 0xFFu));
        return;
    }
    if ((insn & 0xF000u) == 0xD000u) {               /* formato 16: rama condicional */
        uint32_t cond = (uint32_t)((insn >> 8) & 0xFu);
        int32_t off = (int32_t)(int8_t)(uint8_t)(insn & 0xFFu) * 2;
        uint32_t target = c->pc + 4u + (uint32_t)off;
        charge_branch(c);
        /* El refill del pipeline SOLO cuando la rama se toma de verdad.
         * No es simetrico con una instruccion CONDICIONAL de ARM (ver
         * arm_exec(), que cobra el refill cuando la condicion FALLA), y la
         * asimetria es real, no un descuido: Ghidra traduce la rama
         * condicional de Thumb como UNA sola rama de p-code hacia el
         * DESTINO, mientras que una instruccion condicional de ARM se
         * traduce como una rama que SALTEA el cuerpo. El lifter emite el
         * refill en el lado que salta en cada caso, y el interprete tiene
         * que cobrarlo en el mismo lado -- medido con
         * tests/runtime/test_interp_diff.c, que lo encontro como una
         * diferencia de exactamente 2 ciclos por rama no tomada. */
        if (cond_passes(cpu, cond)) { charge_refill(target); c->next = target; }
        return;
    }
    if ((insn & 0xF800u) == 0xE000u) {               /* formato 18: rama incondicional */
        int32_t off = ((int32_t)((uint32_t)(insn & 0x7FFu) << 21) >> 21) * 2;
        uint32_t target = c->pc + 4u + (uint32_t)off;
        charge_branch(c);
        charge_refill(target);
        c->next = target;
        return;
    }
    interp_fatal(c, insn, "instruccion Thumb no reconocida");
}

/* `bl` de Thumb: el manual lo define como DOS halfwords (formato 19), y
 * Ghidra lo trata como UNA instruccion de 4 bytes -- por eso el lifter le
 * cobra un solo fetch. Se hace igual aca para que el modelo de ciclos
 * coincida. */
static void thumb_long_branch_link(Ctx *c, uint16_t hi, uint16_t lo) {
    int32_t upper = (int32_t)((uint32_t)(hi & 0x7FFu) << 21) >> 21; /* 11 bits con signo */
    int32_t offset = (upper << 12) | (int32_t)((uint32_t)(lo & 0x7FFu) << 1);
    uint32_t target = c->pc + 4u + (uint32_t)offset;
    charge_branch(c);
    g_cpu_cycles += CYCLE_CALL_EXTRA;
    c->cpu->lr = (c->pc + 4u) | 1u;
    if (interp_try_lifted_call(c, target)) { return; }
    g_rom_next_fetch_is_n = 0u;
    c->next = target;
}

/* ------------------------------------------------------------------ */
/* Lazo principal                                                      */
/* ------------------------------------------------------------------ */

int interp_run_function(CpuState *cpu, uint32_t entry, int thumb) {
    Ctx c;
    memset(&c, 0, sizeof(c));
    c.cpu = cpu;
    c.thumb = thumb ? 1 : 0;
    c.next = c.thumb ? (entry & ~UINT32_C(1)) : (entry & ~UINT32_C(3));

    /* La direccion de retorno de ESTA llamada. El lazo termina cuando el
     * PC vuelve a valer esto -- la definicion de "la funcion retorno" que
     * usa el hardware, sin tener que reconocer el idiom de retorno. */
    const uint32_t entry_lr = cpu->lr & ~UINT32_C(1);

    /* El interprete participa del chequeo de balance de pila igual que
     * una funcion lifteada (ver src/runtime/stack_balance.h). Sin esto,
     * una funcion INTERPRETADA que pierde pila es invisible para el
     * chequeo, y la culpa le cae al llamador lifteado mas cercano -- que
     * tipicamente es un veneer `_call_via_rN` de 4 bytes, o sea una pista
     * que no lleva a ningun lado. Caso real: una sesion larga de juego
     * reportaba `func_0804ccf4` perdiendo 40 y 68 bytes, y esa "funcion"
     * son dos instrucciones que no tocan la pila. */
    const uint32_t sp_entry = stack_balance_enter(cpu->sp);

    g_interp_entries++;

    uint64_t budget = INTERP_MAX_INSNS;
    while (budget--) {
        if ((c.next & ~UINT32_C(1)) == entry_lr) {
            stack_balance_leave(entry & ~UINT32_C(1), sp_entry, cpu->sp);
            return 0;
        }

        c.pc = c.next;
        c.in_rom = (c.pc >= ROM_BASE && c.pc < ROM_END);
        c.loads = 0;
        c.branched = 0;
        g_interp_insns++;

        if (c.thumb) {
            uint16_t insn = mem_read16(c.pc);
            /* Deteccion del par `bl` (formato 19) ANTES de cobrar el
             * fetch: es una sola instruccion de 4 bytes. */
            if ((insn & 0xF800u) == 0xF000u) {
                uint16_t lo = mem_read16(c.pc + 2u);
                if ((lo & 0xF800u) == 0xF800u) {
                    c.len = 4;
                    c.next = c.pc + 4u;
                    g_cpu_cycles += CYCLE_BASE;
                    if (c.in_rom) { g_cpu_cycles += cycle_rom_fetch_cost(); }
                    thumb_long_branch_link(&c, insn, lo);
                    cycle_tick(cpu);
                    continue;
                }
            }
            c.len = 2;
            c.next = c.pc + 2u;
            g_cpu_cycles += CYCLE_BASE;
            if (c.in_rom) { g_cpu_cycles += cycle_rom_fetch_cost(); }
            thumb_exec(&c, insn);
        } else {
            uint32_t insn = mem_read32(c.pc);
            c.len = 4;
            c.next = c.pc + 4u;
            g_cpu_cycles += CYCLE_BASE;
            if (c.in_rom) { g_cpu_cycles += cycle_rom_fetch_cost(); }
            arm_exec(&c, insn);
        }
        cycle_tick(cpu);
    }

    fprintf(stderr,
        "interp: se corto en 0x%08X despues de %llu instrucciones sin volver a\n"
        "  0x%08X (el `lr` con el que se entro). Eso significa que la direccion\n"
        "  de entrada o el modo ARM/Thumb estaban mal, no que la funcion sea\n"
        "  larga: ninguna funcion real de este juego ejecuta tanto.\n",
        c.pc, (unsigned long long)INTERP_MAX_INSNS, entry_lr);
    stack_balance_leave(entry & ~UINT32_C(1), sp_entry, cpu->sp);
    return 1;
}
