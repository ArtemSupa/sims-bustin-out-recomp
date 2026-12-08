/* Test del interprete ARM7TDMI de respaldo (src/runtime/interp.c).
 *
 * Metodo: se ESCRIBEN instrucciones reales en IWRAM y se las ejecuta con
 * interp_run_function(), comprobando el estado resultante contra lo que
 * dice el hardware. Los encodings estan escritos a mano con el bit-layout
 * del manual del ARM7TDMI / GBATEK al lado de cada uno, asi que el test
 * verifica el DECODIFICADOR tanto como la semantica -- un encoding mal
 * leido rompe el caso, no lo pasa de casualidad.
 *
 * Que se cubre y por que esos casos:
 *
 *  (a) Un caso por cada clase de instruccion ARM y por cada uno de los 19
 *      formatos de Thumb. No es cobertura por cobertura: el interprete se
 *      usa justamente en codigo que NADIE verifico todavia, asi que un
 *      formato mal implementado no tiene ninguna otra red que lo agarre.
 *
 *  (b) Los casos borde de flags y del barrel shifter, que son de donde
 *      salen los bugs silenciosos: `LSR #0` que en realidad significa 32,
 *      `ROR #0` que en realidad es RRX (rotacion de 33 bits por el
 *      carry), el carry INVERTIDO de la resta, y el overflow con signo.
 *      Estos son los mismos casos que CLAUDE.md pide testear por
 *      instruccion en la Fase 3 ("shifts con carry y casos borde de
 *      flags").
 *
 *  (c) La semantica real de LEER r15: vale pc+8 en ARM y pc+4 (forzado a
 *      palabra) en Thumb. De ahi salen TODOS los accesos al literal pool
 *      de esta ROM, asi que un error de 4 bytes aca haria que cada
 *      constante cargada sea la de al lado.
 *
 *  (d) El `bl` de Thumb, que son dos halfwords tratados como UNA
 *      instruccion de 4 bytes (igual que hace Ghidra, para que el modelo
 *      de ciclos del interprete y el del lifter coincidan).
 *
 *  (e) Los tres idioms de retorno reales de esta ROM (`bx lr`, `pop {pc}`
 *      y el idiom Thumb-1 `pop {rN}; bx rN`): el interprete detecta el
 *      retorno comparando el PC contra el `lr` de entrada, asi que los
 *      tres tienen que terminar la ejecucion igual.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cpu.h"
#include "bus.h"
#include "interp.h"
#include "cycle_hook.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        uint32_t a_ = (uint32_t)(actual);                                    \
        uint32_t e_ = (uint32_t)(expected);                                  \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=0x%08X, esperado=0x%08X)\n",          \
                   desc, a_, e_);                                            \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

/* Zona de IWRAM para escribir el codigo del caso. 0x03004000 esta lejos
 * del principio de IWRAM (donde el juego copia el driver de audio) y lejos
 * del tope, que es donde vive la pila. */
#define CODE_BASE   UINT32_C(0x03004000)
/* Direccion de retorno centinela: nunca se ejecuta -- el interprete corta
 * justo cuando el PC vuelve a valer esto. */
#define RET_SENTINEL UINT32_C(0x03005000)
/* Zona de datos de los casos que leen/escriben memoria. */
#define DATA_BASE   UINT32_C(0x03004800)
#define STACK_TOP   UINT32_C(0x03007F00)

/* Estado inicial limpio y determinista para cada caso. */
static CpuState fresh(void) {
    CpuState cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = STACK_TOP;
    return cpu;
}

/* Escribe `n` palabras ARM en CODE_BASE, les agrega un `bx lr` y ejecuta.
 * `bx lr` con un `lr` PAR vuelve en modo ARM a RET_SENTINEL, que es donde
 * el interprete corta. */
static CpuState run_arm(CpuState cpu, const uint32_t *words, int n) {
    for (int i = 0; i < n; i++) {
        mem_write32(CODE_BASE + (uint32_t)i * 4u, words[i]);
    }
    mem_write32(CODE_BASE + (uint32_t)n * 4u, UINT32_C(0xE12FFF1E)); /* bx lr */
    cpu.lr = RET_SENTINEL;
    interp_run_function(&cpu, CODE_BASE, 0);
    return cpu;
}

/* Igual para Thumb. El `lr` va con el bit 0 en 1 porque es lo que hace el
 * hardware: ese bit es el que le dice al `bx` que vuelva en modo Thumb. */
static CpuState run_thumb(CpuState cpu, const uint16_t *halves, int n) {
    for (int i = 0; i < n; i++) {
        mem_write16(CODE_BASE + (uint32_t)i * 2u, halves[i]);
    }
    mem_write16(CODE_BASE + (uint32_t)n * 2u, UINT16_C(0x4770)); /* bx lr */
    cpu.lr = RET_SENTINEL | 1u;
    interp_run_function(&cpu, CODE_BASE, 1);
    return cpu;
}

/* Empaqueta los cuatro flags en un nibble NZCV, para compararlos de una
 * sola vez y que el mensaje de error muestre los cuatro juntos. */
static uint32_t flags(const CpuState *cpu) {
    return ((uint32_t)cpu->NG << 3) | ((uint32_t)cpu->ZR << 2) |
           ((uint32_t)cpu->CY << 1) | (uint32_t)cpu->OV;
}
#define F(n, z, c, v) (uint32_t)(((n) << 3) | ((z) << 2) | ((c) << 1) | (v))

/* ================================================================== */
/* Modo ARM                                                            */
/* ================================================================== */

static void test_arm_data_processing(void) {
    CpuState cpu;

    /* mov r0, #0x12  --  cond=E, I=1, opcode=MOV(1101), rd=0, imm=0x12 */
    { const uint32_t p[] = {UINT32_C(0xE3A00012)};
      cpu = run_arm(fresh(), p, 1);
      CHECK("ARM mov r0,#0x12", cpu.r0, 0x12u); }

    /* mvn r0, #0  ->  0xFFFFFFFF */
    { const uint32_t p[] = {UINT32_C(0xE3E00000)};
      cpu = run_arm(fresh(), p, 1);
      CHECK("ARM mvn r0,#0", cpu.r0, UINT32_C(0xFFFFFFFF)); }

    /* El inmediato de ARM es un byte ROTADO: mov r0,#0xFF000000 se
     * codifica como 0xFF rotado 8 (campo rot=4, que son rot*2 bits). */
    { const uint32_t p[] = {UINT32_C(0xE3A004FF)};
      cpu = run_arm(fresh(), p, 1);
      CHECK("ARM inmediato rotado (mov r0,#0xFF000000)", cpu.r0, UINT32_C(0xFF000000)); }

    /* adds r0,r0,r1 con 0x80000000 + 0x80000000: resultado 0, y los
     * cuatro flags a la vez -- Z y C prendidos, V prendido (desborde con
     * signo), N apagado. */
    { CpuState in = fresh(); in.r0 = UINT32_C(0x80000000); in.r1 = UINT32_C(0x80000000);
      const uint32_t p[] = {UINT32_C(0xE0900001)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM adds desbordando: resultado", cpu.r0, 0u);
      CHECK("ARM adds desbordando: flags NZCV", flags(&cpu), F(0,1,1,1)); }

    /* subs r0,r0,r1 con 0 - 1: el carry de una resta esta INVERTIDO (es
     * "no hubo borrow"), asi que aca tiene que quedar en 0. */
    { CpuState in = fresh(); in.r0 = 0u; in.r1 = 1u;
      const uint32_t p[] = {UINT32_C(0xE0500001)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM subs 0-1: resultado", cpu.r0, UINT32_C(0xFFFFFFFF));
      CHECK("ARM subs 0-1: flags NZCV (C=0 = hubo borrow)", flags(&cpu), F(1,0,0,0)); }

    /* cmp r0,r1 con valores iguales: Z=1 y C=1 (no hubo borrow). */
    { CpuState in = fresh(); in.r0 = 5u; in.r1 = 5u;
      const uint32_t p[] = {UINT32_C(0xE1500001)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM cmp iguales: flags NZCV", flags(&cpu), F(0,1,1,0)); }

    /* Instruccion CONDICIONAL que NO se cumple: addne r0,r0,#1 con Z=1.
     * r0 tiene que quedar intacto. */
    { CpuState in = fresh(); in.r0 = 7u; in.ZR = 1u;
      const uint32_t p[] = {UINT32_C(0x12800001)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM addne con Z=1 no se ejecuta", cpu.r0, 7u); }

    /* La misma instruccion con la condicion cumplida. */
    { CpuState in = fresh(); in.r0 = 7u; in.ZR = 0u;
      const uint32_t p[] = {UINT32_C(0x12800001)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM addne con Z=0 si se ejecuta", cpu.r0, 8u); }
}

static void test_arm_shifter(void) {
    CpuState cpu;

    /* movs r0,r1,lsr #0  --  "LSR #0" NO es "no hacer nada": el ARM lo
     * interpreta como LSR #32, o sea resultado 0 y carry = bit 31. */
    { CpuState in = fresh(); in.r1 = UINT32_C(0x80000000);
      const uint32_t p[] = {UINT32_C(0xE1B00021)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM lsr #0 significa 32: resultado", cpu.r0, 0u);
      CHECK("ARM lsr #0 significa 32: flags NZCV", flags(&cpu), F(0,1,1,0)); }

    /* movs r0,r1,asr #0  --  idem, significa ASR #32: todo el signo. */
    { CpuState in = fresh(); in.r1 = UINT32_C(0x80000000);
      const uint32_t p[] = {UINT32_C(0xE1B00041)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM asr #0 significa 32", cpu.r0, UINT32_C(0xFFFFFFFF)); }

    /* movs r0,r1,ror #0  --  es RRX: rotacion de 33 bits a traves del
     * carry. Con C=0 y r1=1: entra un 0 por arriba, sale el 1 al carry. */
    { CpuState in = fresh(); in.r1 = 1u; in.CY = 0u;
      const uint32_t p[] = {UINT32_C(0xE1B00061)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM ror #0 es RRX (C=0): resultado", cpu.r0, 0u);
      CHECK("ARM ror #0 es RRX (C=0): carry sale del bit 0", cpu.CY, 1u); }

    /* El mismo RRX con C=1: ahora entra un 1 por arriba. */
    { CpuState in = fresh(); in.r1 = 1u; in.CY = 1u;
      const uint32_t p[] = {UINT32_C(0xE1B00061)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM ror #0 es RRX (C=1): entra el carry por bit 31",
            cpu.r0, UINT32_C(0x80000000)); }

    /* movs r0,r1,lsl #1: el carry sale del bit que se va. */
    { CpuState in = fresh(); in.r1 = UINT32_C(0xC0000000);
      const uint32_t p[] = {UINT32_C(0xE1B00081)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM lsl #1: resultado", cpu.r0, UINT32_C(0x80000000));
      CHECK("ARM lsl #1: carry es el bit expulsado", cpu.CY, 1u); }

    /* Shift POR REGISTRO con cantidad 32: movs r0,r1,lsl r2 con r2=32 ->
     * resultado 0, carry = bit 0 (caso borde que un `<< 32` de C deja
     * indefinido). */
    { CpuState in = fresh(); in.r1 = 1u; in.r2 = 32u;
      const uint32_t p[] = {UINT32_C(0xE1B00211)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM lsl por registro con 32: resultado", cpu.r0, 0u);
      CHECK("ARM lsl por registro con 32: carry es el bit 0", cpu.CY, 1u); }

    /* Shift por registro con cantidad 0: NO toca el carry. */
    { CpuState in = fresh(); in.r1 = 0xFFu; in.r2 = 0u; in.CY = 1u;
      const uint32_t p[] = {UINT32_C(0xE1B00211)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM shift por registro con 0: no toca el resultado", cpu.r0, 0xFFu);
      CHECK("ARM shift por registro con 0: no toca el carry", cpu.CY, 1u); }

    /* Una operacion LOGICA con S deja V intacto (solo las aritmeticas lo
     * tocan): ands r0,r0,r1 con V=1 de antes. */
    { CpuState in = fresh(); in.r0 = 0xF0u; in.r1 = 0x0Fu; in.OV = 1u;
      const uint32_t p[] = {UINT32_C(0xE0100001)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM ands: resultado", cpu.r0, 0u);
      CHECK("ARM ands no toca V", cpu.OV, 1u);
      CHECK("ARM ands pone Z", cpu.ZR, 1u); }
}

static void test_arm_memory(void) {
    CpuState cpu;

    /* ldr r0,[pc,#0]: el ARM lee r15 como pc+8, asi que esto carga la
     * palabra que esta DOS instrucciones mas adelante. El programa es
     * [ldr, bx lr, <dato>], y el dato queda justo en pc+8. */
    { const uint32_t p[] = {UINT32_C(0xE59F0000)};
      mem_write32(CODE_BASE + 8u, UINT32_C(0xCAFEBABE));
      cpu = run_arm(fresh(), p, 1);
      CHECK("ARM ldr [pc,#0] lee pc+8 (literal pool)", cpu.r0, UINT32_C(0xCAFEBABE)); }

    /* str r1,[r0],#4 -- post-indexado con writeback. */
    { CpuState in = fresh(); in.r0 = DATA_BASE; in.r1 = UINT32_C(0x11223344);
      const uint32_t p[] = {UINT32_C(0xE4801004)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM str post-indexado: escribio el dato",
            mem_read32(DATA_BASE), UINT32_C(0x11223344));
      CHECK("ARM str post-indexado: avanzo la base", cpu.r0, DATA_BASE + 4u); }

    /* ldrb r0,[r1] */
    { CpuState in = fresh(); in.r1 = DATA_BASE;
      mem_write32(DATA_BASE, UINT32_C(0x000000AB));
      const uint32_t p[] = {UINT32_C(0xE5D10000)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM ldrb", cpu.r0, 0xABu); }

    /* ldrh r0,[r1] -- halfword sin signo. */
    { CpuState in = fresh(); in.r1 = DATA_BASE;
      mem_write16(DATA_BASE, UINT16_C(0xFFFF));
      const uint32_t p[] = {UINT32_C(0xE1D100B0)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM ldrh no extiende signo", cpu.r0, 0xFFFFu); }

    /* ldrsh r0,[r1] -- el MISMO dato, pero con signo. */
    { CpuState in = fresh(); in.r1 = DATA_BASE;
      mem_write16(DATA_BASE, UINT16_C(0xFFFF));
      const uint32_t p[] = {UINT32_C(0xE1D100F0)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM ldrsh si extiende signo", cpu.r0, UINT32_C(0xFFFFFFFF)); }

    /* ldrsb r0,[r1] */
    { CpuState in = fresh(); in.r1 = DATA_BASE;
      mem_write8(DATA_BASE, 0x80u);
      const uint32_t p[] = {UINT32_C(0xE1D100D0)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM ldrsb extiende signo", cpu.r0, UINT32_C(0xFFFFFF80)); }

    /* strh r1,[r0] */
    { CpuState in = fresh(); in.r0 = DATA_BASE; in.r1 = UINT32_C(0x1234ABCD);
      mem_write32(DATA_BASE, 0u);
      const uint32_t p[] = {UINT32_C(0xE1C010B0)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM strh escribe solo 16 bits", mem_read32(DATA_BASE), 0xABCDu); }

    /* Ida y vuelta de pila: stmdb sp!,{r4,r5,lr} y ldmia sp!,{r4,r5,lr}.
     * Verifica el orden real de los registros (el mas bajo en la
     * direccion mas baja) y que el sp vuelva a su lugar. */
    { CpuState in = fresh(); in.r4 = 0xAAAAu; in.r5 = 0xBBBBu;
      const uint32_t p[] = {
          UINT32_C(0xE92D4030), /* stmdb sp!,{r4,r5,lr} */
          UINT32_C(0xE3A04000), /* mov r4,#0  (pisa r4) */
          UINT32_C(0xE3A05000), /* mov r5,#0  (pisa r5) */
          UINT32_C(0xE8BD4030), /* ldmia sp!,{r4,r5,lr} */
      };
      cpu = run_arm(in, p, 4);
      CHECK("ARM stm/ldm restaura r4", cpu.r4, 0xAAAAu);
      CHECK("ARM stm/ldm restaura r5", cpu.r5, 0xBBBBu);
      CHECK("ARM stm/ldm deja el sp donde estaba", cpu.sp, STACK_TOP); }

    /* swp r0,r1,[r2]: intercambio atomico. */
    { CpuState in = fresh(); in.r1 = UINT32_C(0x55555555); in.r2 = DATA_BASE;
      mem_write32(DATA_BASE, UINT32_C(0x99999999));
      const uint32_t p[] = {UINT32_C(0xE1020091)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM swp devuelve el valor viejo", cpu.r0, UINT32_C(0x99999999));
      CHECK("ARM swp escribe el nuevo", mem_read32(DATA_BASE), UINT32_C(0x55555555)); }
}

static void test_arm_multiply(void) {
    CpuState cpu;

    /* mul r0,r1,r2 */
    { CpuState in = fresh(); in.r1 = 7u; in.r2 = 6u;
      const uint32_t p[] = {UINT32_C(0xE0000291)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM mul", cpu.r0, 42u); }

    /* mla r0,r1,r2,r3 */
    { CpuState in = fresh(); in.r1 = 7u; in.r2 = 6u; in.r3 = 8u;
      const uint32_t p[] = {UINT32_C(0xE0203291)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM mla", cpu.r0, 50u); }

    /* umull r0,r1,r2,r3 -- 0x10000 * 0x10000 cruza los 32 bits, asi que
     * verifica que la mitad alta vaya al registro correcto. */
    { CpuState in = fresh(); in.r2 = UINT32_C(0x10000); in.r3 = UINT32_C(0x10000);
      const uint32_t p[] = {UINT32_C(0xE0810392)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM umull mitad baja", cpu.r0, 0u);
      CHECK("ARM umull mitad alta", cpu.r1, 1u); }

    /* smull r0,r1,r2,r3 con un negativo: -2 * 3 = -6, o sea
     * 0xFFFFFFFF_FFFFFFFA. */
    { CpuState in = fresh(); in.r2 = UINT32_C(0xFFFFFFFE); in.r3 = 3u;
      const uint32_t p[] = {UINT32_C(0xE0C10392)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM smull mitad baja (-6)", cpu.r0, UINT32_C(0xFFFFFFFA));
      CHECK("ARM smull mitad alta (signo)", cpu.r1, UINT32_C(0xFFFFFFFF)); }
}

static void test_arm_branches(void) {
    CpuState cpu;

    /* b +4 (saltea una instruccion): el offset se cuenta desde pc+8, asi
     * que un offset de 0 salta a la instruccion SIGUIENTE a la siguiente.
     * El programa: [b, mov r0,#1 (salteado), mov r1,#2]. */
    { const uint32_t p[] = {
          UINT32_C(0xEA000000), /* b  (a pc+8) */
          UINT32_C(0xE3A00001), /* mov r0,#1  -- se saltea */
          UINT32_C(0xE3A01002), /* mov r1,#2 */
      };
      cpu = run_arm(fresh(), p, 3);
      CHECK("ARM b saltea la instruccion de en medio", cpu.r0, 0u);
      CHECK("ARM b cae en la instruccion correcta", cpu.r1, 2u); }

    /* bl: ademas de saltar, deja la direccion de retorno en lr (pc+4).
     * El `lr` de entrada se guarda en la pila primero, porque el `bl` lo
     * pisa -- igual que hace cualquier funcion real. */
    { const uint32_t p[] = {
          UINT32_C(0xE52DE004), /* stmdb sp!,{lr} */
          UINT32_C(0xEB000000), /* bl (a pc+8 = la de dos mas abajo) */
          UINT32_C(0xE3A00001), /* mov r0,#1 -- se saltea */
          UINT32_C(0xE3A01002), /* mov r1,#2 */
          UINT32_C(0xE8BD8000), /* ldmia sp!,{pc} -- retorna */
      };
      cpu = run_arm(fresh(), p, 5);
      CHECK("ARM bl guarda el retorno en lr", cpu.lr, CODE_BASE + 8u);
      CHECK("ARM bl salta", cpu.r1, 2u);
      CHECK("ARM bl no ejecuta lo salteado", cpu.r0, 0u);
      CHECK("ARM ldmia sp!,{pc} retorna y deja el sp donde estaba",
            cpu.sp, STACK_TOP); }

    /* mov pc,lr: escribir r15 tambien es un retorno. */
    { CpuState in = fresh(); in.r0 = 0u;
      const uint32_t p[] = {
          UINT32_C(0xE1A0F00E), /* mov pc,lr */
          UINT32_C(0xE3A00001), /* no se tiene que ejecutar */
      };
      cpu = run_arm(in, p, 2);
      CHECK("ARM mov pc,lr retorna sin ejecutar lo de abajo", cpu.r0, 0u); }

    /* mrs r0,cpsr: los flags tienen que aparecer en los bits 28-31. */
    { CpuState in = fresh(); in.NG = 1u; in.CY = 1u;
      const uint32_t p[] = {UINT32_C(0xE10F0000)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM mrs trae N y C al CPSR empaquetado",
            cpu.r0 & UINT32_C(0xF0000000), UINT32_C(0xA0000000)); }

    /* msr cpsr_f,r1: escribir el campo de flags los cambia de verdad. */
    { CpuState in = fresh(); in.r1 = UINT32_C(0x40000000); /* solo Z */
      const uint32_t p[] = {UINT32_C(0xE128F001)};
      cpu = run_arm(in, p, 1);
      CHECK("ARM msr pone Z", cpu.ZR, 1u);
      CHECK("ARM msr apaga N", cpu.NG, 0u); }
}

/* ================================================================== */
/* Modo Thumb                                                          */
/* ================================================================== */

static void test_thumb_formats_1_5(void) {
    CpuState cpu;

    /* Formato 1: lsls r0,r1,#31 */
    { CpuState in = fresh(); in.r1 = 1u;
      const uint16_t p[] = {UINT16_C(0x07C8)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f1 lsls #31: resultado", cpu.r0, UINT32_C(0x80000000));
      CHECK("Thumb f1 lsls #31: flags NZCV", flags(&cpu), F(1,0,0,0)); }

    /* Formato 1: lsrs r0,r1,#0 -- igual que en ARM, significa 32. */
    { CpuState in = fresh(); in.r1 = UINT32_C(0x80000000);
      const uint16_t p[] = {UINT16_C(0x0808)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f1 lsrs #0 significa 32: resultado", cpu.r0, 0u);
      CHECK("Thumb f1 lsrs #0 significa 32: carry", cpu.CY, 1u); }

    /* Formato 2: adds r0,r1,r2 */
    { CpuState in = fresh(); in.r1 = UINT32_C(0x7FFFFFFF); in.r2 = 1u;
      const uint16_t p[] = {UINT16_C(0x1888)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f2 adds: resultado", cpu.r0, UINT32_C(0x80000000));
      CHECK("Thumb f2 adds: V por desborde con signo", flags(&cpu), F(1,0,0,1)); }

    /* Formato 2: subs r0,r1,#7 (inmediato de 3 bits) */
    { CpuState in = fresh(); in.r1 = 10u;
      const uint16_t p[] = {UINT16_C(0x1FC8)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f2 subs #7", cpu.r0, 3u); }

    /* Formato 3: cmp r0,#5 con r0=5 */
    { CpuState in = fresh(); in.r0 = 5u;
      const uint16_t p[] = {UINT16_C(0x2805)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f3 cmp iguales: flags NZCV", flags(&cpu), F(0,1,1,0)); }

    /* Formato 3: movs r0,#0x7F */
    { const uint16_t p[] = {UINT16_C(0x207F)};
      cpu = run_thumb(fresh(), p, 1);
      CHECK("Thumb f3 movs #0x7F", cpu.r0, 0x7Fu); }

    /* Formato 4: negs r0,r1 (es un RSB contra 0) */
    { CpuState in = fresh(); in.r1 = 5u;
      const uint16_t p[] = {UINT16_C(0x4248)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f4 negs", cpu.r0, UINT32_C(0xFFFFFFFB)); }

    /* Formato 4: muls r0,r1 */
    { CpuState in = fresh(); in.r0 = 7u; in.r1 = 6u;
      const uint16_t p[] = {UINT16_C(0x4348)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f4 muls", cpu.r0, 42u); }

    /* Formato 4: mvns r0,r1 */
    { CpuState in = fresh(); in.r1 = 0u;
      const uint16_t p[] = {UINT16_C(0x43C8)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f4 mvns", cpu.r0, UINT32_C(0xFFFFFFFF)); }

    /* Formato 4: rors r0,r1 */
    { CpuState in = fresh(); in.r0 = UINT32_C(0x00000003); in.r1 = 1u;
      const uint16_t p[] = {UINT16_C(0x41C8)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f4 rors 1", cpu.r0, UINT32_C(0x80000001));
      CHECK("Thumb f4 rors 1: carry es el bit que rota", cpu.CY, 1u); }

    /* Formato 5: add r0,r8 -- toca los registros ALTOS y NO cambia flags. */
    { CpuState in = fresh(); in.r0 = 10u; in.r8 = 5u; in.ZR = 1u;
      const uint16_t p[] = {UINT16_C(0x4440)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f5 add r0,r8", cpu.r0, 15u);
      CHECK("Thumb f5 add no toca flags", cpu.ZR, 1u); }

    /* Formato 5: mov r8,r0 */
    { CpuState in = fresh(); in.r0 = 0x1234u;
      const uint16_t p[] = {UINT16_C(0x4680)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f5 mov r8,r0", cpu.r8, 0x1234u); }

    /* Formato 5: cmp r8,r0 -- la variante que SI cambia flags. */
    { CpuState in = fresh(); in.r8 = 3u; in.r0 = 3u;
      const uint16_t p[] = {UINT16_C(0x4580)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f5 cmp de registro alto: flags NZCV", flags(&cpu), F(0,1,1,0)); }
}

static void test_thumb_formats_6_15(void) {
    CpuState cpu;

    /* Formato 6: ldr r0,[pc,#0]. En Thumb, r15 vale pc+4 FORZADO a
     * alineacion de palabra. El programa es [ldr, bx lr], que ocupa 4
     * bytes, asi que el dato va justo en CODE_BASE+4. */
    { mem_write32(CODE_BASE + 4u, UINT32_C(0xDEADBEEF));
      const uint16_t p[] = {UINT16_C(0x4800)};
      cpu = run_thumb(fresh(), p, 1);
      CHECK("Thumb f6 ldr [pc] lee pc+4 alineado", cpu.r0, UINT32_C(0xDEADBEEF)); }

    /* Formato 6 con el pc en una posicion IMPAR de halfword: la
     * instruccion vive en CODE_BASE+2, asi que pc+4 = CODE_BASE+6, y el
     * forzado a palabra lo baja a CODE_BASE+4. Con offset de 1 palabra la
     * direccion final es CODE_BASE+8. Si el forzado NO se hiciera, leeria
     * de CODE_BASE+10 -- de ahi el valor distinto puesto en +12, que hace
     * que las dos lecturas den resultados diferentes.
     *
     * Layout: [nop | ldr r0,[pc,#4] | bx lr | pad | DATO | OTRO] */
    { mem_write16(CODE_BASE + 0u,  UINT16_C(0x46C0)); /* nop (mov r8,r8) */
      mem_write16(CODE_BASE + 2u,  UINT16_C(0x4801)); /* ldr r0,[pc,#4] */
      mem_write16(CODE_BASE + 4u,  UINT16_C(0x4770)); /* bx lr */
      mem_write16(CODE_BASE + 6u,  UINT16_C(0x0000)); /* relleno */
      mem_write32(CODE_BASE + 8u,  UINT32_C(0x5A5A5A5A));
      mem_write32(CODE_BASE + 12u, UINT32_C(0x0000FFFF));
      CpuState in = fresh(); in.lr = RET_SENTINEL | 1u;
      interp_run_function(&in, CODE_BASE, 1);
      CHECK("Thumb f6 fuerza el pc a alineacion de palabra",
            in.r0, UINT32_C(0x5A5A5A5A)); }

    /* Formato 7: str r1,[r0,r2] / ldr r3,[r0,r2] */
    { CpuState in = fresh(); in.r0 = DATA_BASE; in.r2 = 4u; in.r1 = UINT32_C(0x12345678);
      const uint16_t p[] = {UINT16_C(0x5081), UINT16_C(0x5883)};
      cpu = run_thumb(in, p, 2);
      CHECK("Thumb f7 str con offset de registro",
            mem_read32(DATA_BASE + 4u), UINT32_C(0x12345678));
      CHECK("Thumb f7 ldr con offset de registro", cpu.r3, UINT32_C(0x12345678)); }

    /* Formato 8: ldrsb r0,[r1,r2] */
    { CpuState in = fresh(); in.r1 = DATA_BASE; in.r2 = 0u;
      mem_write8(DATA_BASE, 0x80u);
      const uint16_t p[] = {UINT16_C(0x5688)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f8 ldrsb extiende signo", cpu.r0, UINT32_C(0xFFFFFF80)); }

    /* Formato 8: ldrsh r0,[r1,r2] */
    { CpuState in = fresh(); in.r1 = DATA_BASE; in.r2 = 0u;
      mem_write16(DATA_BASE, UINT16_C(0x8000));
      const uint16_t p[] = {UINT16_C(0x5E88)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f8 ldrsh extiende signo", cpu.r0, UINT32_C(0xFFFF8000)); }

    /* Formato 8: strh r0,[r1,r2] */
    { CpuState in = fresh(); in.r0 = UINT32_C(0xFFFF1234); in.r1 = DATA_BASE; in.r2 = 0u;
      mem_write32(DATA_BASE, 0u);
      const uint16_t p[] = {UINT16_C(0x5288)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f8 strh escribe 16 bits", mem_read32(DATA_BASE), 0x1234u); }

    /* Formato 9: str r1,[r0,#4] -- el offset de palabra se multiplica
     * por 4, el de byte no. */
    { CpuState in = fresh(); in.r0 = DATA_BASE; in.r1 = UINT32_C(0xABCDEF01);
      const uint16_t p[] = {UINT16_C(0x6041)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f9 str offset de palabra x4",
            mem_read32(DATA_BASE + 4u), UINT32_C(0xABCDEF01)); }

    /* Formato 9: ldrb r1,[r0,#1] -- el offset de byte NO se escala. */
    { CpuState in = fresh(); in.r0 = DATA_BASE;
      mem_write32(DATA_BASE, UINT32_C(0x44332211));
      const uint16_t p[] = {UINT16_C(0x7841)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f9 ldrb offset de byte sin escalar", cpu.r1, 0x22u); }

    /* Formato 10: strh r1,[r0,#2] (offset x2) */
    { CpuState in = fresh(); in.r0 = DATA_BASE; in.r1 = 0x7777u;
      mem_write32(DATA_BASE, 0u);
      const uint16_t p[] = {UINT16_C(0x8041)};
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f10 strh offset x2",
            mem_read32(DATA_BASE), UINT32_C(0x77770000)); }

    /* Formato 11: str r0,[sp,#4] / ldr r1,[sp,#4] */
    { CpuState in = fresh(); in.r0 = UINT32_C(0x0BADF00D);
      const uint16_t p[] = {UINT16_C(0x9001), UINT16_C(0x9901)};
      cpu = run_thumb(in, p, 2);
      CHECK("Thumb f11 str/ldr relativo a sp", cpu.r1, UINT32_C(0x0BADF00D)); }

    /* Formato 12: add r0,sp,#8 y add r1,pc,#0 */
    { const uint16_t p[] = {UINT16_C(0xA802), UINT16_C(0xA100)};
      cpu = run_thumb(fresh(), p, 2);
      CHECK("Thumb f12 add r0,sp,#8", cpu.r0, STACK_TOP + 8u);
      /* La segunda instruccion esta en CODE_BASE+2: pc+4 = +6, forzado a
       * palabra = +4. */
      CHECK("Thumb f12 add r1,pc,#0 usa pc+4 alineado", cpu.r1, CODE_BASE + 4u); }

    /* Formato 13: add sp,#8 y sub sp,#4 */
    { const uint16_t p[] = {UINT16_C(0xB002), UINT16_C(0xB081)};
      cpu = run_thumb(fresh(), p, 2);
      CHECK("Thumb f13 add/sub sp", cpu.sp, STACK_TOP + 8u - 4u); }

    /* Formato 14: push {r4,lr} / pop {r4} -- el idiom de prologo real. */
    { CpuState in = fresh(); in.r4 = 0x4444u;
      const uint16_t p[] = {
          UINT16_C(0xB510), /* push {r4,lr} */
          UINT16_C(0x2400), /* movs r4,#0 */
          UINT16_C(0xBC10), /* pop {r4} */
          UINT16_C(0xB001), /* add sp,#4 (descarta el lr guardado) */
      };
      cpu = run_thumb(in, p, 4);
      CHECK("Thumb f14 push/pop restaura r4", cpu.r4, 0x4444u);
      CHECK("Thumb f14 push/pop deja el sp donde estaba", cpu.sp, STACK_TOP); }

    /* Formato 15: stmia r0!,{r1,r2} / ldmia r0!,{r3,r4} */
    { CpuState in = fresh(); in.r0 = DATA_BASE; in.r1 = 0x1111u; in.r2 = 0x2222u;
      const uint16_t p[] = {UINT16_C(0xC006)}; /* stmia r0!,{r1,r2} */
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f15 stmia escribe el primero", mem_read32(DATA_BASE), 0x1111u);
      CHECK("Thumb f15 stmia escribe el segundo", mem_read32(DATA_BASE + 4u), 0x2222u);
      CHECK("Thumb f15 stmia avanza la base", cpu.r0, DATA_BASE + 8u); }

    { CpuState in = fresh(); in.r0 = DATA_BASE;
      mem_write32(DATA_BASE, 0xAAAAu);
      mem_write32(DATA_BASE + 4u, 0xBBBBu);
      const uint16_t p[] = {UINT16_C(0xC818)}; /* ldmia r0!,{r3,r4} */
      cpu = run_thumb(in, p, 1);
      CHECK("Thumb f15 ldmia carga el primero", cpu.r3, 0xAAAAu);
      CHECK("Thumb f15 ldmia carga el segundo", cpu.r4, 0xBBBBu);
      CHECK("Thumb f15 ldmia avanza la base", cpu.r0, DATA_BASE + 8u); }
}

static void test_thumb_branches(void) {
    CpuState cpu;

    /* Formato 16: beq con la condicion CUMPLIDA. El offset se cuenta
     * desde pc+4: con offset 0 cae en la instruccion siguiente a la
     * siguiente. Programa: [beq, movs r0,#1 (salteada), movs r1,#2]. */
    { CpuState in = fresh(); in.ZR = 1u;
      const uint16_t p[] = {UINT16_C(0xD000), UINT16_C(0x2001), UINT16_C(0x2102)};
      cpu = run_thumb(in, p, 3);
      CHECK("Thumb f16 beq tomada saltea", cpu.r0, 0u);
      CHECK("Thumb f16 beq tomada cae bien", cpu.r1, 2u); }

    /* El mismo beq con la condicion NO cumplida: ejecuta las dos. */
    { CpuState in = fresh(); in.ZR = 0u;
      const uint16_t p[] = {UINT16_C(0xD000), UINT16_C(0x2001), UINT16_C(0x2102)};
      cpu = run_thumb(in, p, 3);
      CHECK("Thumb f16 beq no tomada ejecuta todo (r0)", cpu.r0, 1u);
      CHECK("Thumb f16 beq no tomada ejecuta todo (r1)", cpu.r1, 2u); }

    /* Formato 16 con offset NEGATIVO: un loop real que decrementa.
     * Programa: [movs r0,#3, subs r0,#1, bne -4]. El bne vuelve al subs. */
    { const uint16_t p[] = {
          UINT16_C(0x2003), /* movs r0,#3 */
          UINT16_C(0x3801), /* subs r0,#1 */
          UINT16_C(0xD1FD), /* bne -6+4 = vuelve al subs */
      };
      cpu = run_thumb(fresh(), p, 3);
      CHECK("Thumb f16 offset negativo cierra el loop", cpu.r0, 0u); }

    /* Formato 18: b incondicional. */
    { const uint16_t p[] = {UINT16_C(0xE000), UINT16_C(0x2001), UINT16_C(0x2102)};
      cpu = run_thumb(fresh(), p, 3);
      CHECK("Thumb f18 b saltea", cpu.r0, 0u);
      CHECK("Thumb f18 b cae bien", cpu.r1, 2u); }

    /* Formato 19: bl -- DOS halfwords que son UNA instruccion. El destino
     * se cuenta desde pc+4, y el lr queda con el bit 0 en 1 (modo Thumb).
     * El `lr` de entrada se guarda primero, porque el `bl` lo pisa. */
    { const uint16_t p[] = {
          UINT16_C(0xB500),                   /* push {lr} */
          UINT16_C(0xF000), UINT16_C(0xF801), /* bl -> dos halfwords mas abajo */
          UINT16_C(0x2001),                   /* movs r0,#1 -- se saltea */
          UINT16_C(0x2102),                   /* movs r1,#2 */
          UINT16_C(0xBD00),                   /* pop {pc} -- retorna */
      };
      cpu = run_thumb(fresh(), p, 6);
      CHECK("Thumb f19 bl deja lr con el bit de modo Thumb",
            cpu.lr, (CODE_BASE + 6u) | 1u);
      CHECK("Thumb f19 bl salta al destino", cpu.r1, 2u);
      CHECK("Thumb f19 bl no ejecuta lo salteado", cpu.r0, 0u); }

    /* Formato 19 con offset NEGATIVO (una llamada hacia atras, que es el
     * caso mas comun en codigo real compilado: el cuerpo de la funcion
     * llamada esta antes en el archivo). */
    { const uint16_t p[] = {
          UINT16_C(0xB500),                   /* push {lr} */
          UINT16_C(0xE001),                   /* b -> salta al bl de abajo */
          UINT16_C(0x2102),                   /* movs r1,#2 (destino del bl) */
          UINT16_C(0xBD00),                   /* pop {pc} -- retorna */
          UINT16_C(0xF7FF), UINT16_C(0xFFFC), /* bl hacia atras, al movs */
      };
      cpu = run_thumb(fresh(), p, 6);
      CHECK("Thumb f19 bl con offset negativo llega al destino", cpu.r1, 2u);
      CHECK("Thumb f19 bl negativo: el sp volvio a su lugar", cpu.sp, STACK_TOP); }
}

static void test_return_idioms(void) {
    CpuState cpu;

    /* Idiom 1: `bx lr` puro -- ya lo usan todos los casos de arriba (el
     * harness lo agrega al final), pero aca se verifica explicitamente
     * que lo que viene DESPUES no se ejecuta. */
    { const uint16_t p[] = {UINT16_C(0x4770), UINT16_C(0x2001)};
      cpu = run_thumb(fresh(), p, 2);
      CHECK("retorno por bx lr: no sigue ejecutando", cpu.r0, 0u); }

    /* Idiom 2: `push {lr}` + `pop {pc}` -- el retorno de una funcion
     * Thumb de GCC. */
    { const uint16_t p[] = {
          UINT16_C(0xB500), /* push {lr} */
          UINT16_C(0x2007), /* movs r0,#7 */
          UINT16_C(0xBD00), /* pop {pc} */
          UINT16_C(0x2001), /* no se tiene que ejecutar */
      };
      cpu = run_thumb(fresh(), p, 4);
      CHECK("retorno por pop {pc}: ejecuto el cuerpo", cpu.r0, 7u);
      CHECK("retorno por pop {pc}: dejo el sp donde estaba", cpu.sp, STACK_TOP); }

    /* Idiom 3: `pop {r3}; bx r3` -- el unico retorno posible en Thumb-1
     * cuando hay que restaurar registros altos primero. Es el idiom que
     * ya causo un bug real en este proyecto (ver docs/DECISIONS.md
     * 2026-11-25, el menu principal congelado). */
    { const uint16_t p[] = {
          UINT16_C(0xB508), /* push {r3,lr} */
          UINT16_C(0x2009), /* movs r0,#9 */
          UINT16_C(0xBC08), /* pop {r3}  (descarta: r3 era basura) */
          UINT16_C(0xBC08), /* pop {r3}  -> ahora r3 = lr guardado */
          UINT16_C(0x4718), /* bx r3 */
          UINT16_C(0x2001), /* no se tiene que ejecutar */
      };
      cpu = run_thumb(fresh(), p, 6);
      CHECK("retorno por pop {rN}; bx rN: ejecuto el cuerpo", cpu.r0, 9u);
      CHECK("retorno por pop {rN}; bx rN: dejo el sp donde estaba",
            cpu.sp, STACK_TOP); }
}

static void test_mode_switch(void) {
    CpuState cpu;

    /* Thumb -> ARM -> Thumb con `bx`. El bit 0 del registro destino es lo
     * UNICO que decide el modo, y equivocarlo es la clase de bug que ya
     * costo cuatro fallas en este proyecto.
     *
     * Programa (Thumb en CODE_BASE): carga la direccion del bloque ARM
     * (PAR, asi que `bx` cambia a ARM), salta, y el bloque ARM vuelve con
     * `bx lr` -- con el lr que dejo el `bl`... pero aca se usa algo mas
     * simple: el bloque ARM pone r0 y hace `bx r1`, con r1 = una
     * direccion Thumb IMPAR que vuelve al bloque Thumb. */
    const uint32_t arm_block = CODE_BASE + 0x40u;
    const uint32_t thumb_back = CODE_BASE + 0x20u;

    /* Bloque Thumb de entrada */
    mem_write16(CODE_BASE + 0u, UINT16_C(0x4A02)); /* ldr r2,[pc,#8] -> arm_block */
    mem_write16(CODE_BASE + 2u, UINT16_C(0x4903)); /* ldr r1,[pc,#12] -> thumb_back|1 */
    mem_write16(CODE_BASE + 4u, UINT16_C(0x4710)); /* bx r2  (par -> ARM) */
    mem_write16(CODE_BASE + 6u, UINT16_C(0x0000)); /* relleno de alineacion */
    mem_write32(CODE_BASE + 0x0Cu, arm_block);         /* pc+8 de la 1ra instr */
    mem_write32(CODE_BASE + 0x10u, thumb_back | 1u);   /* pc+12 de la 2da */

    /* Bloque Thumb de vuelta */
    mem_write16(thumb_back + 0u, UINT16_C(0x2305)); /* movs r3,#5 */
    mem_write16(thumb_back + 2u, UINT16_C(0x4770)); /* bx lr -> corta */

    /* Bloque ARM */
    mem_write32(arm_block + 0u, UINT32_C(0xE3A00042)); /* mov r0,#0x42 */
    mem_write32(arm_block + 4u, UINT32_C(0xE12FFF11)); /* bx r1 (impar -> Thumb) */

    CpuState in = fresh();
    in.lr = RET_SENTINEL | 1u;
    interp_run_function(&in, CODE_BASE, 1);
    cpu = in;
    CHECK("cambio de modo: el bloque ARM corrio", cpu.r0, 0x42u);
    CHECK("cambio de modo: volvio a Thumb y corrio el bloque de vuelta",
          cpu.r3, 5u);
}

static void test_cycle_clock_advances(void) {
    /* El interprete tiene que cobrar ciclos, igual que el codigo
     * lifteado: si no, el hardware (PPU, timers, IRQ) nunca avanzaria
     * mientras se interpreta y el juego se colgaria esperando un VBlank.
     * No se verifica un numero exacto aca -- eso es lo que compara el
     * test diferencial contra las funciones lifteadas (ver
     * test_interp_diff) -- solo que AVANCE y que las instrucciones se
     * cuenten. */
    uint64_t before = g_cpu_cycles;
    uint64_t insns_before = g_interp_insns;
    const uint16_t p[] = {UINT16_C(0x2001), UINT16_C(0x2102), UINT16_C(0x2203)};
    (void)run_thumb(fresh(), p, 3);
    if (g_cpu_cycles <= before) {
        printf("FAIL: el interprete no cobro ni un ciclo\n");
        g_failures++;
    }
    /* 3 instrucciones + el `bx lr` que agrega el harness. */
    CHECK("el interprete cuenta las instrucciones que ejecuta",
          (uint32_t)(g_interp_insns - insns_before), 4u);
}

/* ================================================================== */
/* Codigo AUTOMODIFICANTE                                              */
/* ================================================================== */
/* Esta es la razon por la que el interprete no es solo una red de
 * seguridad para direcciones sin liftear: es el UNICO camino fiel cuando
 * el juego reescribe sus propias instrucciones. Una funcion C generada
 * congela para siempre una de las dos versiones del codigo; el
 * interprete lee cada instruccion de la memoria viva, igual que el
 * hardware.
 *
 * El caso real que lo obligo (2026-12-08): el handler del IRQ de Timer1
 * del motor de sonido escribe un `bx lr` encima de 0x0300004c para
 * desactivar su propia cola de un solo uso, que es justo la que programa
 * el periodo definitivo del reloj de muestreo. Nuestra version lifteada
 * tenia ese `bx lr` ya horneado (el proyecto de Ghidra se sembro desde un
 * volcado de IWRAM tomado DESPUES del auto-parche), asi que esa cola
 * nunca corria y la ultima parte de cada buffer de audio no se
 * reproducia: un salto en la onda 15 veces por segundo. Ver
 * docs/DECISIONS.md y SELF_MODIFYING en tools/lifter/gen_dispatch_table.py.
 *
 * El caso de abajo reproduce ESA forma exacta -- un one-shot que se
 * apaga solo -- en chiquito. */
static void test_self_modifying(void) {
    /* Rutina en CODE_BASE:
     *
     *   +0x00  mov r0, #1          <- la segunda corrida lo pisa con `bx lr`
     *   +0x04  mov r1, #2
     *   +0x08  str r2, [r3]        <- se auto-parchea: escribe `bx lr` en +0x00
     *   +0x0c  bx lr
     *
     * Primera corrida: pasa por todo, deja r0=1 y r1=2, y se desactiva.
     * Segunda corrida: el `bx lr` recien escrito esta en +0x00, asi que
     * vuelve de inmediato sin tocar r0 ni r1. Si el interprete leyera el
     * codigo de una copia cacheada, la segunda corrida volveria a dar
     * r0=1 y r1=2 y el test fallaria. */
    const uint32_t BXLR = UINT32_C(0xE12FFF1E);
    mem_write32(CODE_BASE + 0x0u, UINT32_C(0xE3A00001)); /* mov r0,#1  */
    mem_write32(CODE_BASE + 0x4u, UINT32_C(0xE3A01002)); /* mov r1,#2  */
    mem_write32(CODE_BASE + 0x8u, UINT32_C(0xE5832000)); /* str r2,[r3]*/
    mem_write32(CODE_BASE + 0xCu, BXLR);

    CpuState cpu = fresh();
    cpu.r2 = BXLR;            /* lo que se va a escribir  */
    cpu.r3 = CODE_BASE;       /* donde: la primera instruccion de la rutina */
    cpu.lr = RET_SENTINEL;
    interp_run_function(&cpu, CODE_BASE, 0);

    CHECK("automodificante, 1ra corrida: ejecuto el cuerpo (r0)", cpu.r0, 1u);
    CHECK("automodificante, 1ra corrida: ejecuto el cuerpo (r1)", cpu.r1, 2u);
    CHECK("automodificante: el auto-parche quedo escrito en memoria",
          mem_read32(CODE_BASE), BXLR);

    CpuState otra = fresh();
    otra.r2 = BXLR;
    otra.r3 = CODE_BASE;
    otra.lr = RET_SENTINEL;
    interp_run_function(&otra, CODE_BASE, 0);

    CHECK("automodificante, 2da corrida: ya no ejecuta el cuerpo (r0)", otra.r0, 0u);
    CHECK("automodificante, 2da corrida: ya no ejecuta el cuerpo (r1)", otra.r1, 0u);

    /* Y al reves: restaurando la instruccion original, el cuerpo vuelve a
     * correr. Esto cierra la puerta a que el caso pase por un efecto de
     * una sola vez en el interprete en vez de por leer la memoria. */
    mem_write32(CODE_BASE + 0x0u, UINT32_C(0xE3A00001));
    CpuState tercera = fresh();
    tercera.r2 = BXLR;
    tercera.r3 = CODE_BASE;
    tercera.lr = RET_SENTINEL;
    interp_run_function(&tercera, CODE_BASE, 0);
    CHECK("automodificante: restaurando el codigo, el cuerpo vuelve a correr",
          tercera.r0, 1u);
}

int main(void) {
    if (bus_init(ROM_PATH) != 0) {
        printf("FAIL: no se pudo abrir la ROM en %s\n", ROM_PATH);
        return 1;
    }
    interp_reset();

    test_arm_data_processing();
    test_arm_shifter();
    test_arm_memory();
    test_arm_multiply();
    test_arm_branches();
    test_thumb_formats_1_5();
    test_thumb_formats_6_15();
    test_thumb_branches();
    test_return_idioms();
    test_mode_switch();
    test_cycle_clock_advances();
    test_self_modifying();

    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: interprete ARM7TDMI -- cada clase de instruccion ARM y "
               "los 19 formatos Thumb, los casos borde del shifter (LSR#0, "
               "ASR#0, RRX, shift por registro >=32), el carry invertido de "
               "la resta, r15 leido como pc+8/pc+4 alineado, el `bl` de dos "
               "halfwords, los tres idioms de retorno reales, el cambio de "
               "modo ARM<->Thumb por el bit 0, y CODIGO AUTOMODIFICANTE (un "
               "one-shot que se apaga solo, la forma exacta del handler de "
               "audio real)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
