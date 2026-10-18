#ifndef RECOMP_CPU_H
#define RECOMP_CPU_H

#include <stdint.h>

/* Estado de CPU que usa el codigo generado por el lifter (tools/lifter/).
 * Los nombres de los campos calzan 1:1 con los nombres de registro que
 * expone el lenguaje ARM:LE:32:v4t de Ghidra (incluye los pseudo-registros
 * de SLEIGH, no solo los registros reales de ARM) -- eso simplifica mucho
 * el traductor: "REG:<nombre>" en el p-code exportado se mapea siempre a
 * "cpu-><nombre>" sin tablas de excepciones.
 *
 * No incluye registros de coprocesador (cr0-cr15) ni de punto flotante
 * (fp0-fp7, fpsr): el ARM7TDMI del GBA no tiene FPU ni coprocesador, asi
 * que si esos aparecieran en el p-code de alguna funcion seria señal de
 * que algo esta mal analizado, no que falten campos.
 */
typedef struct CpuState {
    /* Registros generales */
    uint32_t r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12;
    uint32_t sp, lr, pc;

    /* Flags de CPSR, cada uno su propio pseudo-registro en Ghidra */
    uint8_t NG, ZR, CY, OV;
    /* Temporales que usa el p-code de Ghidra al calcular flags antes de
     * confirmarlos a los registros de arriba (ver ARM.sinc) */
    uint8_t tmpNG, tmpZR, tmpCY, tmpOV;
    uint8_t shift_carry;

    uint8_t TB;                 /* bit de modo Thumb (informativo; el modo
                                  * de cada funcion generada ya es estatico,
                                  * no hace falta leerlo en runtime) */
    uint8_t Q;                  /* flag de saturacion, no usado en ARMv4T */
    uint8_t GE1, GE2, GE3, GE4; /* bits SIMD greater-equal, no usados en ARMv4T */

    uint32_t cpsr, spsr;        /* vista empaquetada, para MRS/MSR */
    uint32_t mult_addr;         /* temporal interno de Ghidra para LDM/STM */
    uint8_t mult_dat16[16];     /* buffer temporal interno para LDM/STM */

    /* Banco de modo SVC (entrada a SWI); otros bancos (FIQ/IRQ/ABT/UND) se
     * agregan si alguna funcion lifteada los llega a usar */
    uint32_t r13_svc, r14_svc, spsr_svc;
} CpuState;

#endif /* RECOMP_CPU_H */
