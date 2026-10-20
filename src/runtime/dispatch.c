/* Implementacion real del dispatcher de saltos/llamadas indirectas (ver
 * src/runtime/dispatch.h). Busca `target` en la tabla de funciones
 * lifteadas conocidas y la llama.
 *
 * La tabla hoy se arma a mano, con las funciones que ya se lifteraron
 * (ver tools/lifter/) y se registraron explicitamente aca -- todavia no
 * hay automatizacion que la genere sola a partir de symbols/functions.csv
 * (eso es un paso pendiente, ver docs/PROGRESS.md). Mientras tanto, cada
 * vez que se agrega una funcion lifteada que pueda ser destino de un
 * salto indirecto, hay que agregarla a DISPATCH_TABLE a mano.
 *
 * Si la direccion no esta en la tabla: por ahora se registra en stderr y
 * se aborta -- el interprete de respaldo que pide el CLAUDE.md
 * ("Saltos indirectos... si la direccion no esta en la tabla, se registra
 * en un log y se cae a un interprete de respaldo") todavia no existe, es
 * una pieza mucho mas grande (basicamente un intérprete ARM/Thumb
 * completo) que se construye mas adelante en la Fase 3/4. Abortar en vez
 * de seguir como si nada es intencional: seguir ejecutando sin saber que
 * instruccion viene a continuacion corrompería el estado silenciosamente.
 */
#include <stdio.h>
#include <stdlib.h>

#include "dispatch.h"

/* Declaraciones de las funciones lifteadas que pueden ser destino de un
 * salto indirecto conocido hasta ahora. */
void func_0801fa28(CpuState *cpu);

typedef struct {
    uint32_t address;
    void (*func)(CpuState *cpu);
} DispatchEntry;

static const DispatchEntry DISPATCH_TABLE[] = {
    {0x0801fa28u, func_0801fa28},
};

static const int DISPATCH_TABLE_LEN = (int)(sizeof(DISPATCH_TABLE) / sizeof(DISPATCH_TABLE[0]));

void dispatch_call(CpuState *cpu, uint32_t target) {
    for (int i = 0; i < DISPATCH_TABLE_LEN; i++) {
        if (DISPATCH_TABLE[i].address == target) {
            DISPATCH_TABLE[i].func(cpu);
            return;
        }
    }
    fprintf(stderr,
        "dispatch_call: direccion no resuelta: 0x%08X "
        "(falta liftearla y/o registrarla en DISPATCH_TABLE; el "
        "interprete de respaldo todavia no existe)\n",
        target);
    abort();
}

int dispatch_is_registered(uint32_t addr) {
    for (int i = 0; i < DISPATCH_TABLE_LEN; i++) {
        if (DISPATCH_TABLE[i].address == addr) {
            return 1;
        }
    }
    return 0;
}
