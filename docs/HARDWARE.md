# HARDWARE.md

Notas de hardware y de la ROM relevantes para la recompilación de
**The Sims: Bustin' Out (GBA)**.

## Estado de verificación de la ROM

Todavía no se cargó una ROM local en `rom/baserom.gba`. Cuando esté disponible:

```sh
python tools/analysis/verify_rom.py --update
```

La primera vez con `--update` registra el SHA1 y los datos del header de la
ROM del usuario como el valor esperado (sección autogenerada más abajo, entre
los marcadores `ROM-INFO`). Corridas posteriores sin `--update` solo verifican
que la ROM presente siga calzando contra ese hash, y abortan con error si no.

No se debe volver a correr con `--update` salvo que el usuario autorice
explícitamente un cambio de versión de ROM (ver CLAUDE.md, principios 2 y 5).

<!-- ROM-INFO:START -->
### Header de la ROM (generado por `tools/analysis/verify_rom.py`)

- **Archivo:** `rom/baserom.gba`
- **SHA1 esperado:** `fb5662172fadebf4577f6f6f163741fc041c11e6`
- **Tamaño:** 16777216 bytes (16.00 MiB)
- **Título:** `THE SIMS ADV`
- **Código de juego:** `ASIE`
- **Código de fabricante:** `69`
- **Byte fijo (0x96) OK:** True
- **Versión de software:** 0
- **Checksum de header OK:** True
<!-- ROM-INFO:END -->

## Mapa de memoria del GBA

| Región   | Dirección base |
|----------|-----------------|
| BIOS     | `0x00000000`    |
| EWRAM    | `0x02000000`    |
| IWRAM    | `0x03000000`    |
| I/O      | `0x04000000`    |
| Paleta   | `0x05000000`    |
| VRAM     | `0x06000000`    |
| OAM      | `0x07000000`    |
| ROM      | `0x08000000`    |
| SRAM     | `0x0E000000`    |

## Chip de guardado

**Confirmado: EEPROM.** La ROM contiene las strings `EEPROM_V124` y
`EEPROM_NOWAIT` (offsets `0xD70740` y `0xD70780` del archivo), que son los
tags de versión que la librería oficial de backup del AGB SDK de Nintendo
compila dentro del binario cuando el juego usa el driver de EEPROM. Se
descartaron SRAM y Flash: no aparece ninguna string `SRAM`/`FLASH` en la ROM.
(Hallazgo del script `tools/analysis/scan_rom_strings.py`.)

**Formato de sector y checksum confirmados (Fase 3, tests funcionales
reales).** El buffer de guardado en RAM vive en `0x03005d90` (IWRAM).
`FUN_08037f54` "formatea" los primeros 16 bytes: copia una plantilla
REAL de la ROM en `0x0806a17c` (bytes ASCII tipo `"ASIE0000"` seguidos
de `0xFF80,0,0,0`) vía memcpy real, calcula un checksum de
complemento-a-16-bits sobre las 8 halfwords del bloque, y lo escribe
en el último halfword (offset `0xE`) — después de esto, la suma de
las 8 halfwords da 0 módulo 65536. `FUN_08037f94` es la VALIDACIÓN
inversa: llama a `FUN_08037fec` (sin investigar, probable carga desde
el chip EEPROM), recalcula el mismo checksum (si no da 0, sector
inválido) y compara 8 bytes del buffer contra la misma plantilla de
ROM byte a byte (gotcha "LS" de nuevo, límite 7 → 8 comparaciones) —
si checksum válido Y firma coincide, retorna 1; si no, 0.
`FUN_08037b90` recorre 4 slots (`0x03005da4`, stride 40 bytes) del
mismo buffer, leyendo un byte-flag por slot en `0x03005d90+0xB4+i`
para decidir si memset-earlos (flag==0) o procesarlos vía
`FUN_0801bb68` (flag!=0, sin investigar). Ver `docs/PROGRESS.md` para
el detalle de los tests.

**Estado inicial real del chip (2026-10-22):** un chip EEPROM/Flash real
nunca escrito (o recién borrado) se lee como **todos los bits en 1**
(`0xFF` por byte) — estas memorias solo pueden llevar bits de 1 a 0 al
escribir; GBATEK da este estado por sentado al documentar el protocolo.
`src/runtime/save.c` inicializaba su buffer implícitamente a `0x00` (el
default de BSS en C) en vez de `0xFF` — corregido con `save_init()`
(llamada desde `bus_init()`). No era la causa del dead-end "voz 8" que se
investigó en Fase 5 (ver `docs/DECISIONS.md` 2026-10-22), pero es una
corrección real de fidelidad de hardware, respaldada por GBATEK.

## Motor de sonido

**La marca del motor quedó CONFIRMADA más abajo (Sappy/M4A) — esta sección
documenta cómo se llegó a la evidencia de hardware primero.** No se
encontraron strings "SAPPY"/"M4A"/"MP2K" en la ROM (los hits iniciales de
"M4A" eran ruido de bytes al azar, no texto real; esa ausencia no descarta
Sappy/M4A, ese motor no suele dejar un literal reconocible).

El primer pase estático (247 funciones, solo ROM) no tenía ninguna
referencia a registros de sonido/timers/DMA — el driver no estaba entre el
código alcanzable por descenso recursivo estático desde el entry point.
Eso se resolvió combinando la Fase 2 (traza real hasta el menú principal,
`tests/golden/main_menu_1050.csv`) con la Fase 1: se leyó el puntero fijo
que la BIOS del GBA usa para el manejador de interrupciones de usuario
(IWRAM `0x03007FFC`, convención de GBATEK) directo de una captura de
memoria real (`tools/trace/run_trace.py --keep-scratch`), y se importó esa
captura completa de IWRAM a Ghidra (`ImportIwramSnapshot.java`) en vez del
bloque vacío por defecto — esto encuentra **código copiado a IWRAM en
runtime**, que no existe como tal en la ROM estática y por eso el primer
pase nunca lo vio.

Resultado: el puntero resolvió a `0x03001BA0` (modo ARM), y es
efectivamente el dispatcher maestro de interrupciones del GBA (lee
`IE`/`IF` en `0x04000200`, los enmascara, despacha según prioridad). **Dentro
de este handler hay una escritura directa a `0x04000084` (`SOUNDCNT_X`,
control maestro de sonido)** — primera referencia real a hardware de audio
encontrada en todo el análisis. El handler también indexa una tabla de
punteros a sub-handlers en IWRAM `0x03001CE4` (uno por tipo de
interrupción: VBlank, timers, DMA, etc. — ahí debería estar el mixer de
sonido si usa Timer+DMA como la mayoría de los juegos de GBA).

**Mecanismo de sonido confirmado de forma concluyente** (sesión del mismo
día): decodificar la tabla de sub-handlers con pseudocódigo solo no
alcanzaba (un intento de sembrar un slot candidato dio una función espuria
de 12 bytes, "Bad instruction data" — se descartó en vez de dejarlo como
válido). El problema real era otro: `0x03001CE4` **no es la tabla en sí**,
es un slot de literal pool (constante embebida en el código) que contiene
el *puntero* a la tabla real, en `0x03004290`. Eso solo se ve leyendo el
**desensamblado real** (`tools/analysis/ghidra_scripts/
ExportDisassembly.java`, script nuevo — vuelca instrucción por instrucción
de una función, para los casos donde el pseudocódigo del decompilador
simplifica demasiado el control de flujo).

Con el desensamblado real de `_user_irq_handler` se reconstruyó el orden
de prioridad exacto de los 13 tipos de interrupción (no es secuencial por
número de bit: primero `Timer3|Serial` combinado, después `VBlank`,
`VCount`, `Timer1`, `HBlank`, `Timer0`, `Timer2`, `DMA0-3`, `Keypad`), y se
volcó la tabla real en `0x03004290` (`tools/analysis/ghidra_scripts/
DumpDwords.java`, script de uso puntual). El slot de **Timer1** (offset
`+0x0C`) apunta a `0x03000004` — **ya una de las 16 funciones encontradas
en IWRAM**. Su desensamblado:

**Actualización 2026-10-18 (Fase 3): tabla completa re-volcada y los 4
slots restantes identificados.** Se re-grabó la traza al menú principal
(`tools/trace/run_trace.py --frames 1050 --inputs tools/trace/inputs/
to_main_menu.csv --keep-scratch`) y se leyeron los 13 dwords de
`0x03004290` directo del `frame1049_iwram.bin` resultante (lectura cruda
con Python, sin pasar por Ghidra — el dato ya está en RAM, no hace falta
reanalizar nada):

| Offset | Valor crudo | Destino (bit Thumb limpio) | Tipo de IRQ | Evidencia |
|---|---|---|---|---|
| `+0x00` | `0x0801FA89` | `FUN_0801fa88` | `Timer3\|Serial` combinado | escribe bit `0x40` (Timer3) en IE/IF — ver abajo |
| `+0x04` | `0x0801F681` | `FUN_0801f680` | `VBlank` | ya confirmado en Fase 1 |
| `+0x08` | `0x0801FA29` | `FUN_0801fa28` | `VCount` | ya lifteado y probado (Fase 3); escribe bit `0x04` |
| `+0x0C` | `0x03000004` | `FUN_03000004` | `Timer1` | ya confirmado (retrigger de DMA Sound) |
| `+0x10` | `0x0801F9F1` | `FUN_0801f9f0` | `HBlank` | escribe bit `0x02` |
| `+0x14` | `0x0801FA61` | `FUN_0801fa60` | `Timer0` | escribe bit `0x08` |
| `+0x18`…`+0x30` (7 slots) | `0x0801FAB1` (igual en los 7) | `FUN_0801fab0` | `Timer2`, `DMA0-3`, `Keypad` + 1 más | handler genérico de 2 bytes (`bx lr`, no hace nada) para los tipos de IRQ que el juego no usa |

**Los 4 slots que quedaban pendientes desde Fase 1 (`Timer0`, `Timer3|Serial`,
`HBlank`) quedan identificados con evidencia doble, no solo por posición
en la tabla:** cada handler candidato escribe, como constante inmediata
en su propio código, exactamente el bit de IE/IF que le corresponde a su
tipo de interrupción según GBATEK (`FUN_0801fa28`=VCount confirmada
escribe `0x04` = bit2 = VCount; `FUN_0801fa60` escribe `0x08` = bit3 =
Timer0; `FUN_0801f9f0` escribe `0x02` = bit1 = HBlank; `FUN_0801fa88`
escribe `0x40` = bit6 = Timer3) — la posición en la tabla coincide
exactamente con el orden de prioridad ya reconstruido por desensamblado
real en la sesión anterior, Y el valor que cada uno escribe coincide con
el bit real de su tipo de interrupción. Dos fuentes independientes de
evidencia, consistente con CLAUDE.md principio 1. Los nombres NO se
cambiaron en `symbols/functions.csv` (se mantiene la convención de dejar
`FUN_<dirección>` ahí incluso para funciones ya confirmadas, ej.
`FUN_0801fa28` sigue así pese a tener test funcional real — la
identificación semántica vive en este documento).

`FUN_0801fab0` (el handler genérico compartido por los tipos de IRQ sin
uso) es trivial: `generated/func_0801fab0.c` es literalmente `bx lr`
(2 bytes, sin cuerpo).

**Confirmado con test funcional real** (`tests/runtime/
test_func_0801f9f0.c`, `test_func_0801fa60.c`, `test_func_0801fa88.c`,
`test_func_0801fab0.c`): los tres handlers nuevos comparten exactamente
las mismas tres direcciones de literal pool que la VCount ya confirmada
(`0x03004280` puntero de estado, `0x04000202` `REG_IF`, `0x03001da0` IE
shadow en IWRAM), y cada uno incrementa su propio contador dentro del
struct de estado compartido: HBlank en `+0x24`, Timer0 en `+0xC`,
Timer3|Serial en `+0x18` (VCount, ya confirmada, en `+0x28`) — otro
grupo de offsets de ese mismo bloque de estado global, además de los ya
documentados en la tabla de `FUN_08027cac` más arriba. HBlank, igual que
VCount, tiene además su propio flag de "pendiente" (en `+0x4`, VCount en
`+0x8`) que decide si llama a `FUN_0804ccf0` (el mismo trampolín
genérico `bx r0` de VCount) — no se prueba esa rama por la misma razón
que en VCount (destino dependiente de contexto real sin investigar).

Desensamblado de **Timer1** (offset `+0x0C`, `0x03000004`):

```
ldr r0,[0x300007c]   ; r0 = &contador_ticks (EWRAM 0x020008B0)
ldr r1,[r0]; add r1,r1,#1; str r1,[r0]   ; contador++
ldr r0,[0x3000080]   ; r0 = DMA1CNT_H (0x040000C6)
ldrh r1,[r0]; bic r1,r1,#0x8000; strh r1,[r0]   ; apaga DMA1 (bit15=0)
orr r1,r1,#0x8000; strh r1,[r0]                 ; prende DMA1 (bit15=1)
ldr r0,[0x3000084]   ; r0 = DMA2CNT_H (0x040000D2)
ldrh r1,[r0]; tst r1,#0x8000
beq 0x300004c         ; si DMA2 no estaba activo, listo
bic r1,...; strh ...; orr r1,...; strh ...       ; mismo apagar/prender para DMA2
bx lr
```

Esto es el patrón textbook de **DMA Sound / Direct Sound** del GBA:
Timer1 desborda, y el handler "re-dispara" las transmisiones DMA1→`FIFO_A`
(`0x040000A0`) y DMA2→`FIFO_B`(`0x040000A4`) apagando y prendiendo el bit
de enable (bit 15) de `DMA1CNT_H`/`DMA2CNT_H` — el único mecanismo que
tiene el GBA para reproducir audio digital, y el que usa prácticamente
cualquier motor de sonido de GBA (Sappy/M4A incluido). **Confirma que el
juego reproduce audio digital vía Timer1+DMA1/DMA2**; la marca específica
(Sappy/M4A) se confirmó más abajo con la huella estructural del mixer —
no hacía falta para avanzar con el runtime de audio en Fase 4 (el
mecanismo de hardware es lo que hay que emular), pero quedó resuelta de
todas formas.

Con esta técnica (IWRAM real + desensamblado real), `symbols/functions.csv`
pasó de 247 a **389 funciones** (16 nuevas en IWRAM, incluyendo el handler
de IRQ y el retrigger de DMA Sound; el resto en ROM, alcanzadas
transitivamente). Reproducible con `python tools/analysis/
run_ghidra_analysis.py --overwrite --iwram-dump <ruta a un
frameN_iwram.bin>` (el dump de IWRAM es derivado de la ROM y nunca se
commitea; hay que regenerarlo con `tools/trace/run_trace.py
--keep-scratch`).

### Pipeline completo de audio identificado

Revisando el handler de `VBlank` (`0x0801F680`, uno de los 13 slots de la
tabla de interrupción — ver "Código copiado a IWRAM" abajo para cómo se
ubicó): llama a 8 subrutinas cada frame, una de ellas condicional
(`thunk_FUN_03001080`, salta a IWRAM `0x03001080`). El desensamblado real
de esa función muestra el patrón clásico de un **feeder de buffer
circular**: lee cuántas muestras hay disponibles (vía puntero a función en
`0x300114c`), compara contra el nivel de llenado de un buffer
(`[0x3001150]`), y si hay espacio llama a `0x03000c48` (copia los datos) y
actualiza el contador de llenado — repite mientras queden muestras.

`0x03000c48` es, de las 16 funciones de IWRAM encontradas, **la más
grande (1048 bytes)** — altamente probable que sea el *mixer* real
(combina canales/muestras en el buffer de salida). Esto completa la
arquitectura de audio de punta a punta:

1. **`VBlank`** (cada frame) → llama condicionalmente a
   **`FUN_03001080`** (IWRAM) cuando el secuenciador tiene trabajo pendiente.
2. **`FUN_03001080`** → llama a **`FUN_03000c48`** (IWRAM, el mixer) para
   llenar el buffer circular con las muestras mezcladas.
3. **Timer1 IRQ** (ver arriba) → re-dispara DMA1/DMA2 para transmitir ese
   buffer a `FIFO_A`/`FIFO_B` cada vez que se vacían.

Las tres piezas ya están en `symbols/functions.csv` (no hizo falta sembrar
nada nuevo — se encontraron por descenso recursivo normal una vez que el
handler de interrupciones estuvo disponible). Entender el detalle interno
del mixer (`0x03000c48`) en profundidad queda para cuando se recompile
esa función en la Fase 3 — para la Fase 1 alcanza con tener identificada
la arquitectura completa.

### Marca del motor: Sappy/M4A (MusicPlayer2000/MP2K) — **conclusión de Fase 1, REABIERTA el 2026-12-08, ver abajo**

**Resuelto leyendo el desensamblado real del mixer (`0x03000c48`) con
`ExportDisassembly.java`.** Aunque no hay un string "SAPPY"/"M4A" embebido
(ese motor no deja ese tipo de literal — la ausencia de strings no era
evidencia en contra), la estructura del mixer es una huella dactilar
inconfundible y públicamente documentada del motor de Nintendo:

- **Loop de 32 canales** (`mov r9,#0x20`), cada uno de **0x2C bytes de
  stride**, comprobando un byte de estado en el offset `+0x2` (`ldrb
  r0,[r7,#0x2]; cmp r0,#0x1; beq ...` — "¿está este canal activo?").
- **Llama a la BIOS real vía `swi 0x06` (`Div`, GBATEK)** para calcular la
  relación de frecuencia/tono de reproducción — exactamente como hace el
  setup de canal de Sappy/M4A (`ply_memacc`/`SampleFreqTable`, documentado
  en la decompilación pública de `pokeemerald`/`pokeruby`).
- Acumula una posición de reproducción en punto fijo por canal
  (`ldr r2,[r5,#0x0]; ... add r2,r2,r12; str r2,[r5,#0x0]`) y la usa para
  indexar una tabla de muestras vía `ldr r6,[r4,r12,lsl #0x2]` — el patrón
  clásico de resampleo PCM por tabla de Sappy.
- Encaja exactamente con el pipeline de hardware YA confirmado arriba
  (secuenciador en VBlank → este mixer → DMA1/DMA2 re-disparado por
  Timer1 → `FIFO_A`/`FIFO_B`) — la arquitectura estándar de DMA Sound de
  Sappy/M4A.

Ningún motor "custom" reproduciría casualmente los 4 detalles de
implementación a la vez (32 canales, SWI `Div` para el tono, acumulador de
posición + tabla, pipeline VBlank→mixer→DMA-Timer1). **Cierra el pendiente
permanente de Fase 1.**

### Codigo AUTOMODIFICANTE en el driver de audio (auditado 2026-12-08)

El driver de audio se copia a IWRAM desde **ROM 0x08FDA478** (IWRAM
0x03000000). El resto del codigo de IWRAM viene de varios bloques
separados (0x08000160, 0x080002EC, 0x08007C9C, 0x08008F40...), no de uno
contiguo.

Comparando la imagen original de la ROM contra la IWRAM viva de hardware
real (`tools/analysis/audit_self_modifying.py`, sobre las 34 funciones de
IWRAM del CSV), **exactamente dos** se reescriben en runtime:

| Funcion | Palabras | Que cambia |
|---|---|---|
| `FUN_03000004` (handler del IRQ de Timer1) | 1 | `0x0300004C`: `ldr r0,[pc,#0x34]` -> `bx lr`. Un one-shot que se apaga solo: la primera vez programa el periodo definitivo del reloj de muestreo (`TM1CNT_L=0xFBB0`, 1104 muestras = el largo del buffer) y despues se desactiva. **Ya resuelto**: corre interpretada, ver `SELF_MODIFYING` en `tools/lifter/gen_dispatch_table.py`. |
| `FUN_03000b38` (el mezclador) | 8 | Cuatro pares de `ldrb rN,[r12, rN, ASR #5]` pasan a `ASR #4`. Es el shift del indice de muestra del lazo de mezcla: Krawall se parchea el lazo interno en vez de leer una variable. |

Sobre el mezclador: nuestro codigo lifteado tiene `ASR #4`, que es lo que
hay en la IWRAM viva, asi que **hoy no divergimos**. El riesgo es que el
juego vuelva a poner `ASR #5` en alguna condicion que no se midio todavia
(otra musica, otro volumen): ahi nuestra version quedaria fija en #4. No se
paso a interpretada todavia a proposito -- es el lazo de mezcla, el codigo
mas caliente del driver, y no hay evidencia de que hoy este mal. Si alguna
vez el audio suena raro de una forma que dependa de la pista, mirar esto
PRIMERO.

Limitacion conocida de la auditoria: a `FUN_03003424` (12 bytes) no le
entra ninguna ventana de firma, asi que su origen en la ROM no se encuentra
automaticamente.

### REABIERTO (2026-12-08): el mecanismo medido NO es el de Sappy/M4A

Arreglando el audio hizo falta entender el streaming de verdad, y lo que se
midió **contradice una parte de la conclusión de arriba**. Los hechos, todos
medidos en hardware real con `tools/trace/sound_dma_probe.lua` (BizHawk):

| Qué | Valor medido |
|---|---|
| Buffer de mezcla | `0x02000000` (canal A) y `0x02000450` (canal B) |
| Largo por canal | `0x450` = 1104 bytes, en dos mitades de 552 |
| Setup, una vez | `DMA1SAD=0x02000000 → FIFO_A`, `DMA2SAD=0x02000450 → FIFO_B`, los dos con `CNT_H=0xb640` |
| Reloj de muestreo | TM0 reload `0xFC00` → 1024 ciclos → **16384 Hz** |
| Swap de buffer | TM1 en modo count-up con IRQ (`TM1CNT_H=0xC4`), reload `0xFBB0` = 1104 cuentas |
| Ruteo | `SOUNDCNT_H=0x9a0c`: canal A **solo a la izquierda** (bit9), canal B **solo a la derecha** (bit12), los dos al 100% |
| Reinicio del DMA | cada ~4 frames, apagar+prender `DMA1CNT_H` y `DMA2CNT_H`, desde `0x03000004` (IWRAM, ARM) |

Lo **discriminante** es el último punto, y no es sutil: los reinicios caen en
scanlines que van **corriendo** frame a frame — L69, L75, L80, L86, L91,
L97… unas 5-6 líneas de corrimiento por período. Un swap de buffer disparado
desde VBlank cae SIEMPRE en la misma línea. Este corre libre, o sea lo
dispara el **IRQ del Timer1**, cuyo reload es exactamente el largo del
buffer en muestras (1104).

Sappy/M4A (MP2K) no hace eso: su `m4aSoundVSync` reinicia los DMA **desde el
handler de VBlank**, y su frecuencia sale de una tabla fija que **no incluye
16384 Hz**. Un swap por IRQ de timer, a una frecuencia potencia de dos, con
A/B como los dos lados de un estéreo, es la forma de **Krawall** (la
librería de audio de Sebastian Kienzl), que es justo lo que dice de forma
independiente `tsbodp` (decompilación matching de esta misma ROM: *"GCC
3.0.2 for the Krawall audio library"*).

Qué queda en pie y qué no:

- **En pie**: todo el pipeline de hardware (secuenciador → mixer por
  software → DMA1/DMA2 → FIFO por timer). Eso está medido y no cambia.
- **Cae**: que el *mecanismo* sea el de MP2K. La huella estructural del
  mixer (32 canales, `swi Div` para el tono, acumulador en punto fijo +
  tabla) la cumplen varios replayers de GBA, Krawall incluido — era
  evidencia más débil de lo que parecía, y sobreestimarla llevó a dar por
  cerrado un pendiente que no lo estaba.
- **Sin resolver**: la marca exacta. La evidencia hoy apunta a Krawall, por
  dos vías independientes. No afecta nada del runtime: lo que el runtime
  tiene que emular es el hardware, no la librería.

## Compilador original

**Resuelto — con evidencia indirecta fuerte, por patrón de prólogo, no por
string.** No se encontraron strings de banner de compilador (`CodeWarrior`,
`GCC`, `Metrowerks`, `arm-none-eabi`) — los hits de "GCC" eran coincidencias
de bytes al azar en datos binarios, no texto real.

**Hallazgo clave: el prólogo de función distingue dos toolchains distintas
conviviendo en la misma ROM**, comparando varias funciones ya confirmadas
como código propio del juego contra el mixer de sonido (`0x03000c48`,
código de biblioteca de Nintendo, ver "Motor de sonido" arriba):

- **Código del juego — prólogo simple, sin frame pointer** (el estilo
  típico de GCC/devkitARM): `main` (`0x08025c0c`, Thumb) usa
  `push {r4,r5,lr}`; el runtime de IWRAM `FUN_03000afc` (ARM, confirmada
  con test real) usa `stmdb sp!,{r4,r5}`; `FUN_08000288` (ARM, memcpy
  real) ni siquiera necesita prólogo (hoja). Ningún push/pop de frame
  pointer (`ip`/`fp`) en ninguna de las funciones del juego ya confirmadas
  con test real.
- **El mixer de sonido (Sappy/M4A, código de biblioteca de Nintendo) —
  prólogo APCS con frame pointer completo**: `mov r12,sp` /
  `stmdb sp!,{r4-r11,r12,lr,pc}` / `sub r11,r12,#0x4` — la firma clásica
  del *ARM Procedure Call Standard* con cadena de frame pointer (`ip`→`fp`),
  generada históricamente por el compilador propio de ARM (ADS/RVCT,
  `armcc`), **no** por GCC en su configuración habitual para GBA.

**Conclusión: el código propio del juego se compiló con un toolchain tipo
GCC (sin frame pointer, prólogos mínimos, consistente con devkitARM/agbcc de
la época) — el motor de sonido Sappy/M4A se enlazó como objeto
precompilado con el compilador propio de ARM (ADS), que es exactamente como
Nintendo distribuía esa biblioteca a los licenciatarios, sin importar qué
compilador usara el estudio para el resto del juego.** Esto es coherente y
no contradictorio: son dos piezas de código con distinto origen (juego vs.
biblioteca de terceros), cada una con el prólogo de SU compilador real.

**Otros candidatos de código de runtime, re-identificados:** las funciones
chicas entre `0x080003a0` y `0x08000420` (12-32 bytes), antes descritas
genéricamente como "helpers de aritmética de precisión extendida", se
identificaron en Fase 3 con precisión como un **lector de bitstream
MSB-primero multi-entrada** (patrón de decodificador Huffman/RLE) — ver
"Las 6 funciones mal delimitadas" más abajo. Su convención `r8`/`r9` como
entrada implícita es parte de ESE diseño específico (registros dedicados
para el estado del bitstream a través de múltiples puntos de entrada), no
necesariamente una pista de compilador por sí sola.

## Análisis estático con Ghidra (Fase 1)

Pipeline reproducible: `python tools/analysis/run_ghidra_analysis.py
[--ghidra-dir RUTA] [--overwrite]` (requiere Ghidra instalado, variable de
entorno `GHIDRA_INSTALL_DIR` o `--ghidra-dir`; en esta máquina: `C:\ghidra`,
versión 12.1.4).

Importa `rom/baserom.gba` con `BinaryLoader` en `0x08000000`, procesador
`ARM:LE:32:v4t`, y corre tres pre-scripts seguidos de auto-análisis y un
post-script de exportación (todos en `tools/analysis/ghidra_scripts/`):

1. **`DisableAggressiveFunctionSearch.java`** — desactiva los analizadores
   que buscan inicios de función por patrón de bytes en todo el binario
   (`Function Start Search` y variantes, `Create Address Tables`,
   `Non-Returning Functions - Discovered`). **Necesario**: con estos
   activados (configuración por defecto de Ghidra), el primer intento de
   auto-análisis interpretó gráficos/audio/datos de nivel como código y
   generó 171.841 "funciones" espurias (80% de las funciones Thumb
   reportadas tenían tamaño impar — imposible, porque cada instrucción
   Thumb mide 2 bytes exactos). Ver `docs/DECISIONS.md`.
2. **`SetupGbaMemoryMap.java`** — agrega los bloques de memoria del GBA que
   no vienen en el binario crudo de la ROM (BIOS, EWRAM, IWRAM, I/O,
   paleta, VRAM, OAM, SRAM — ver mapa de memoria arriba), para que las
   referencias cruzadas del auto-análisis se resuelvan contra regiones
   válidas.
3. **`SeedEntryPoint.java`** — `BinaryLoader` no marca puntos de entrada
   por sí solo (a diferencia de un loader de ELF/PE), así que sin esto no
   hay nada de donde arrancar el análisis. Marca `0x08000000` (modo ARM) y
   lo desensambla; desde ahí los analizadores de flujo de control real
   (`ARM Constant Reference Analyzer`, `Reference`, `Subroutine
   References`) descubren recursivamente el resto del código alcanzable
   por saltos/llamadas directas o resueltas.
4. **`ExportFunctionsCsv.java`** (post-script) — exporta la lista final de
   funciones a `symbols/functions.csv` (dirección, modo ARM/Thumb, tamaño,
   nombre), determinando el modo vía el registro de contexto `TMode` del
   lenguaje ARM de Ghidra.

**Resultado actual: 247 funciones** (7 ARM + 240 Thumb), direcciones entre
`0x08000000` y el final del código alcanzable estáticamente. El tamaño de
cuerpo de cada función Thumb es par en el 100% de los casos — consistente
con código real.

**Revisión manual (no solo estadística):** se decompiló el pseudocódigo de
las 247 funciones con `ExportDecompiledCode.java` (post-script adicional,
uso local — el .c de salida nunca se commitea, contiene código derivado de
la ROM) y se leyó una muestra, incluyendo el arranque completo. El código
es coherente (arranque = AgbMain estándar de Nintendo, helpers de runtime,
recorridos de listas enlazadas, control de video) — no se encontró ninguna
señal de basura/desensamblado erróneo. Esta revisión también sirvió para
los hallazgos de motor de sonido y compilador de arriba.

**Esto es un primer pase, no la lista completa.** El descenso recursivo
desde un solo entry point solo encuentra código alcanzable por saltos y
llamadas que Ghidra puede resolver estáticamente. Quedan sin descubrir,
casi con certeza, funciones alcanzadas únicamente por punteros a función en
RAM/tablas de datos (tablas de callbacks, posible motor de sonido Sappy/M4A,
dispatchers de estado del juego) — el propio CLAUDE.md anticipa esto
("Saltos indirectos... Si la dirección no está en la tabla, se registra en
un log") y lo resuelve en la Fase 2 con trazas de ejecución reales. No
reactivar los analizadores desactivados en el paso 1 para "encontrar más
funciones": eso reintroduce los falsos positivos masivos.

## Código copiado a IWRAM en runtime

**Confirmado.** `_user_irq_handler` (`0x03001BA0`) y el retrigger de DMA
Sound (`0x03000004`, ver "Motor de sonido") no existen en la ROM estática
— se copian a IWRAM en el arranque. Esperable y estándar en juegos de GBA
(código sensible a latencia corriendo desde IWRAM, más rápida que la ROM
en wait states; especialmente crítico para el handler de Timer1 que debe
responder rápido para no cortar el audio).

La tabla de sub-handlers vive en dos niveles: `0x03001CE4` (en IWRAM,
dentro del código del handler) es un literal pool que contiene el
*puntero* a la tabla real, que está en `0x03004290` (también IWRAM). No
confundir los dos — fue la causa de un intento fallido anterior (ver
`docs/DECISIONS.md`).

**Mecanismo de copia confirmado (Fase 3, lifter/tests sobre `FUN_080000ec`).**
El propio arranque de la ROM (cadena `FUN_08000000` → `FUN_080000c0` →
`FUN_080000ec`, antes de saltar a `main` en `0x08025C0C`) hace dos copias
tipo memcpy (vía `FUN_08000288`) usando los parámetros leídos del literal
pool en `0x08000114..0x8000128`:

1. ROM `0x08FDA478` → IWRAM `0x03000000`, 5552 bytes (`0x15B0`, hasta
   `0x030015B0`).
2. ROM `0x08FDBA28` → EWRAM `0x02000000`, 10232 bytes (`0x27F8`).

`0x03001BA0` (`_user_irq_handler`) y `0x03004290` (la tabla de
sub-handlers) caen **fuera** del rango `0x03000000-0x030015B0` de la
copia 1 — **CORREGIDO un hallazgo impreciso de una sesión anterior**
que asumía incorrectamente que esa copia los cubría. El mecanismo real
que los puebla es otro, completamente distinto, y se encontró y
confirmó después (ver más abajo): dos transferencias DMA3 reales
disparadas por `FUN_0801f854`, una de las funciones de inicialización
de `main`.

**Mecanismo real confirmado (Fase 3, test funcional sobre
`FUN_0801f854`, sin dependencias, 100% auto-contenida):** dispara DOS
transferencias DMA3 reales (ver `tests/runtime/test_func_0801f854.c`):

1. `DMA3SAD=0x08000160` (el vector de interrupción temporal que
   `FUN_080000c0` instala en `0x03007FFC` durante el arranque — ver
   test de esa función), `DMA3DAD=0x03001BA0` (`_user_irq_handler`),
   `DMA3CNT=0x84000080` (128 words = 512 bytes, 32-bit, enable) — **esta
   es la copia real que puebla `_user_irq_handler` en IWRAM.**
   Inmediatamente después, `FUN_0801f854` re-instala el vector de
   interrupción (`*(0x03007FFC) = 0x03001BA0`) para que apunte directo
   al handler ya copiado, en vez del trampolín temporal de ROM.
2. `DMA3SAD=0x08053558`, `DMA3DAD=0x03004290` (la tabla de 13
   sub-handlers), `DMA3CNT=0x8400000D` (13 words = 52 bytes —
   exactamente el tamaño de la tabla de 13 slots) — **esta es la copia
   real que puebla la tabla de sub-handlers de IRQ.**

De paso, la misma función también instala el puntero del bloque de
estado global compartido (`*(0x03004280) = 0x030042D0`, ver "`main`
real" y "`FUN_08027cac`" más abajo) — **responde de una sola vez los
dos pendientes históricos de Fase 1/3** sobre cómo se inicializan
`0x03004280` y `0x03004290`.

Confirma el mecanismo general: "código copiado a IWRAM en runtime" no
es una inferencia desde trazas, es exactamente este memcpy (para la
sección grande, Fase 3) + estas dos transferencias DMA3 (para
`_user_irq_handler` y la tabla de sub-handlers), verificado con tests
funcionales reales (`tests/runtime/test_func_080000ec.c`,
`tests/runtime/test_func_0801f854.c`).

## `main` real (0x08025C0C) — arranque de subsistemas y bucle principal

**Confirmado con test funcional (Fase 3, `tests/runtime/test_func_08025c0c.c`).**
Esta es la dirección real a la que salta `FUN_080000ec` al terminar el
arranque (ver arriba). Hace tres cosas, en este orden:

1. **Configura `REG_WAITCNT` (`0x04000204`):** `WAITCNT = (WAITCNT & 0xFFE3) | 0x4014`.
   Es la configuración clásica de wait-states del AGB SDK: limpia por
   completo el campo de WS0 (bits 2-4) y lo fija a 3 ciclos de primer
   acceso + 1 ciclo de acceso secuencial, con el prefetch buffer
   habilitado (bit 14, `0x4000`). Estándar en el *crt0*/`AgbMain` de
   Nintendo, agnóstico al juego.
2. **Llama a 29 funciones de inicialización de subsistema**, en orden
   fijo (ver `symbols/functions.csv` para las direcciones — nombres
   reales todavía no identificados, quedan como `FUN_<dirección>`). Tres
   reciben un argumento relevante en `r0`:
   - `FUN_0803e448(5)`: escribe el valor directo a `*(0x0300217c)` (la
     dirección sale de un segundo nivel de indirección en el literal
     pool de `FUN_0803e448`, no es inmediata).
   - `FUN_0803e460(1)`: función de activar/desactivar un bit en una de
     dos direcciones fijas (el parámetro decide cuál) — tiene la forma
     clásica de un `EnableInterrupt`/`SetBit` del SDK.
   - `FUN_0801f8ec(0x0801F9E5)`: el argumento es un puntero a función
     Thumb (bit 0 puesto). Como es un **dato** que se pasa por registro
     (no un destino de salto), el lifter no le limpia el bit de Thumb —
     correcto, solo se limpia antes de un `dispatch_call`/asignación a
     `pc`. Probable registro de un callback o handler (sin confirmar
     cuál).
3. **Entra a un bucle infinito que nunca retorna** (correcto: el
   `main` real de un juego de GBA jamás vuelve a la BIOS). Usa un
   puntero fijo en IWRAM, `0x03004280` — **a solo 16 bytes de la tabla de
   sub-handlers de IRQ en `0x03004290`** (ver "Código copiado a IWRAM" más
   arriba; ambos caen en el mismo bloque de estado global de IWRAM, type
   de dato todavía sin nombrar) — que apunta a un struct con (al menos)
   dos campos de 32 bits relevantes: `+0x1C` ("target", un contador
   objetivo) y `+0x20` ("current", el contador real). En cada vuelta:
   - Calcula `delta = |target - current|`.
   - Si `delta` es mayor o igual al tope leído de `0x0300430c`
     (escrito a `2` durante la inicialización, justo antes de esta
     lectura — ver más abajo), llama a `FUN_08027cac` (138 bytes;
     probablemente una espera de VBlank / sincronización de timer, sin
     confirmar) y hace `current = target`.
   - Siempre, en cada vuelta, llama a `FUN_0804c8ec` — **y esta función
     es un no-op real en este build** (`mov r2,#0; bx lr`, sin ningún
     acceso a memoria ni I/O). Da la impresión de ser un slot de
     callback que el juego no usa (o un hook de depuración/profiling
     vacío en la build final) — no se puede confirmar sin más contexto.

**Técnica de test nueva: salida de arnés para bucles infinitos.** Como
`main` nunca retorna, el test usa `setjmp`/`longjmp`: el doble de prueba
de `FUN_0804c8ec` (llamado sin condición en cada vuelta) hace `longjmp`
de vuelta al test después de un número fijo de vueltas. El escenario
inicial (`target=10, current=0, tope=2`) se eligió para que la secuencia
de llamadas dentro del bucle sea 100% determinista y verificable exacta
(2 llamadas a `FUN_08027cac`, 3 a `FUN_0804c8ec`, el `current` queda en
`10` tras el catch-up) — ningún valor se "ajustó" para que el test
pasara; se derivó leyendo el p-code generado. Detalle completo en
`docs/DECISIONS.md`.

**No investigado todavía:** el propósito real de los 29 subsistemas
llamados en la inicialización (ninguno se nombró ni se probó
individualmente — el test de `main` los stubea a todos, ver
`tests/runtime/main_subsystem_stubs.c`).

## `FUN_08027830` — conecta la copia ROM→EWRAM con el heap dinámico

**Confirmado con test funcional** (`tests/runtime/
test_func_08027830.c`), una de las 29 funciones de inicialización de
`main`. Lee dos punteros del literal pool (`0x0807FA80`, `0x0807FA7C`)
que en la ROM real valen `0x020027F8` y `0x02000000` — **exactamente el
final y el inicio de la copia ROM→EWRAM que ya se había confirmado en
`FUN_080000ec`** (10232 bytes, ver "Código copiado a IWRAM en runtime"
arriba). Calcula `delta = 0x27F8` (el tamaño de esa copia), lo redondea
hacia arriba a múltiplo de 16 (`0x2800`), y llama a `FUN_08027b20` (64
bytes, sin investigar todavía) con `(flag=0, inicio=0x02002800,
fin=0x02040000)` — `0x02040000` es exactamente `EWRAM_BASE + 0x40000`,
el final real de los 256KB de EWRAM.

Tiene toda la forma de un `InitHeap` clásico del AGB SDK: el heap
dinámico del juego arranca justo después (redondeado a 16 bytes) de la
sección de datos inicializados que copia el arranque, y termina al
final de EWRAM. **Esta es la primera evidencia concreta de que el juego
usa un heap dinámico administrado en EWRAM**, relevante para la Fase 4
(si hace falta modelar allocaciones dinámicas del juego, este es el
punto de partida).

## `FUN_08027cac` — confirma un bloque único de estado global en IWRAM

**Confirmado con test funcional (`tests/runtime/test_func_08027cac.c`).**
Es la función que `main` llama condicionalmente dentro de su bucle de
catch-up (arriba). Todas las direcciones que toca caen en el mismo rango
de IWRAM que ya conocíamos por otros caminos — confirma que
`0x03004280`, `0x03004290` (tabla de IRQ), `0x0300430c` (tope de
catch-up), `0x03004310` (flag que `main` deja en 0) **no son direcciones
sueltas, son todas parte de un único bloque/struct de estado global**
que arranca en `0x03004280`:

| Offset vs `0x03004280` | Dirección    | Qué hace |
|---|---|---|
| `+0x00` | `0x03004280` | puntero al struct de estado usado por el bucle de `main` (campos `+0x1C` target, `+0x20` current, `+0x30` otro contador) |
| `+0x10` | `0x03004290` | tabla de sub-handlers de IRQ (ver arriba) |
| `+0x8C` | `0x0300430c` | tope de catch-up del bucle de `main` |
| `+0x90` | `0x03004310` | flag de bits — `main` lo deja en `0`; `FUN_08027cac` le hace `OR 0x10`, después `AND 0xFFFFF7FF`, después `AND (0-0x11)` |
| `+0xC4` | `0x03004344` | contador independiente, +1 cada vez que corre `FUN_08027cac` |
| `+0xD0` | `0x03004350` | buffer de 24 bytes (origen de una rotación) |
| `+0xF0` | `0x03004370` | buffer de 24 bytes (destino de la rotación) |
| `+0x110` | `0x03004390` | buffer de 24 bytes + su primer word también es flag de bits |

**`FUN_08027cac` hace, condicionalmente (según el valor de retorno de
`FUN_08027e20`, sin confirmar qué representa):**
1. Incrementa `0x03004344` en 1.
2. Si la condición es verdadera: tres operaciones encadenadas sobre el
   flag `0x03004310` (ver tabla), llama a `FUN_08027ea4`, enmascara el
   primer word de `0x03004390` con `AND (0-0x81)`, llama a `FUN_08027e44`,
   y **rota 24 bytes**: copia `0x03004350→0x03004370`, después copia
   `0x03004390→0x03004350` (en ese orden — así no se pierde nada: el
   destino ya recibió la copia antes de que el origen se sobreescriba).
3. Siempre: incrementa el campo `+0x30` del struct apuntado por
   `0x03004280`, y llama a 7 subsistemas más sin nombrar (`FUN_0801f168`,
   `FUN_08027e7c`, `FUN_08001168`, `FUN_0800d17c`, `FUN_080489c4`,
   `FUN_080117d4`, `FUN_0802d054`).

**Gotcha importante de lectura de p-code, encontrado escribiendo este
test (primero falló, causa raíz investigada antes de "corregir"):**
varios de estos enmascaramientos vienen de un `neg`/`rsb` real en el
ensamblador original (negación aritmética de dos complementos: `0 - X`),
**no** de un `bic`/`AND NOT X` bitwise. Son operaciones DISTINTAS para
valores con más de un bit puesto: `0 - 0x11 = 0xFFFFFFEF` limpia *solo*
el bit `0x10` (bit0 de `0xFFFFFFEF` sigue en `1`), mientras que
`~0x11 = 0xFFFFFFEE` limpiaría *ambos* bits `0x10` y `0x01`. Mismo caso
con `0 - 0x81` (limpia solo `0x80`, no `0x80` y `0x01`). **Regla práctica
para seguir leyendo p-code de este tipo:** un literal chico (`0x11`,
`0x81`, etc.) seguido de `INT_SUB` con `0` como primer operando y
`INT_AND` después, casi siempre es este patrón — no asumir bitwise NOT
sin verificar el orden de los operandos de la resta.

**TODOS los 7+1 subsistemas que llama `FUN_08027cac` sin nombrar ya
tienen test funcional real.** `FUN_080117d4`, `FUN_080489c4`,
`FUN_08001168` son wrappers chicos sobre dependencias más grandes
(todavía sin investigar esas dependencias) y, más importante:

- **`FUN_08027e20` (la condición de la rama "pesada"): resuelta.**
  Compara `*(0x03004350)` contra `*(0x03004390)` — las MISMAS dos
  direcciones del rotador de 24 bytes. Retorna `1` si son DISTINTAS,
  `0` si son IGUALES: un clásico "dirty flag por comparación" — si el
  word0 "modo/índice actual" cambió respecto a la última copia
  procesada, hay trabajo nuevo que hacer. Sin dependencias.
- **`FUN_08027e7c`: dispatcher de tabla de punteros a función,
  confirmado con datos REALES de la ROM.** Lee un índice de
  `*(0x03004350)` (el MISMO word0 del buffer rotado por
  `FUN_08027cac`/`FUN_08027d54`, ver arriba — confirma que ese word0
  sirve de "modo/estado actual" seleccionador), calcula
  `índice*12` y lo suma a una tabla real en ROM (`0x08057980`, justo
  después de un header de 4 bytes en `0x0805797C`). Si el primer word
  de la entrada (`índice*12`) es distinto de cero, llama a
  `FUN_0804ccf0` (el mismo trampolín genérico `bx r0` de VCount/HBlank)
  con ese puntero. Probado con índice `0`, usando el valor REAL de la
  ROM (`0x08027EE1`) — no se inventó el dato, se leyó con Python.
- **`FUN_08027e44` y `FUN_08027ea4`: dos dispatchers MÁS hacia la
  MISMA tabla `0x08057980`, mismo índice `*(0x03004350)`.** Junto con
  `FUN_08027e7c` forman un cluster de (al menos) tres sitios de
  despacho sobre el mismo registro por-estado de 12 bytes, cada uno
  mirando un word distinto y con su propia condición de guarda:
  - `FUN_08027e44` lee el **word0** de la entrada (igual que
    `FUN_08027e7c`) pero agrega una guarda extra sobre un contador en
    `0x03004370` ("dest_b" del rotador): si el word0 es distinto de
    cero Y (el contador `!= 2` O el índice `!= 1`), llama a
    `FUN_0804ccf4` — OTRO trampolín genérico real (`bx r1`, pero esta
    vez SÍ pasa por `dispatch_call`, limpiando el bit de Thumb antes).
  - `FUN_08027ea4` lee el **word2** (`+8` del stride de 12 bytes) y
    usa como guarda el flag de `0x03004390` ("src_c", la misma
    dirección que compara `FUN_08027e20`) enmascarado con
    `AND (0-0x81)` (limpia *solo* el bit `0x80` — mismo gotcha de
    negación aritmética documentado arriba): si el word2 es distinto
    de cero Y el flag enmascarado es distinto de `2`, llama a
    `FUN_0804ccf8` — un TERCER trampolín genérico real (`bx r2`, vía
    `dispatch_call`).
  Ambos probados con el valor REAL de la ROM para la entrada de
  índice `0` (word0 y word2 = `0x08027EE1`) y con `RECORD_DISPATCH`
  (no hace falta liftear el destino real para confirmar que el salto
  apunta donde corresponde, con el bit de Thumb ya limpio).
- **`FUN_0802d054`: sin ninguna dependencia (100% auto-contenida).**
  Toca el mismo struct global (`0x03004280`, escribe su campo `+0x38`
  a `1`) y el mismo slot de puntero `0x03004D20` que instala
  `FUN_0802ce7c`. Recorre, desde un índice inicial leído de
  `*(0x03004400)` hasta `127` inclusive, dos arrays paralelos (stride
  de 8 bytes, el segundo 1024 bytes después del primero) limpiando los
  2 bits bajos de un byte en offset `+1` de cada entrada y fijándolos a
  `2`.

`FUN_0800d17c` (558 bytes, la más grande de toda la Fase 3) y
`FUN_0801f168` (lectura de pad) quedaron CONFIRMADAS con test funcional
en una sesión posterior — ver sus secciones dedicadas más abajo.

### `FUN_0803d6c0` — secuencia de "reset" del link de GameCube

Llamada SIN condición al principio de cada vuelta "pesada" de
`FUN_08027cac` (ver tabla de I/O más abajo). Si el bit5 (`0x20`) del
flag compartido `0x03004310` NO está puesto, no hace nada. Si está
puesto, llama a `FUN_0803d850` (328 bytes, **CONFIRMADA por
separado, ver sección dedicada más abajo**) y usa SOLO el byte bajo
de su retorno (patrón `<<24` luego `>>24` sin signo, el mismo idioma
de truncamiento ya documentado para `FUN_08001168`):

- Si byte bajo `!= 1`: rama "link no activo" — llama a `FUN_0803a41c`
  (82 bytes) con un argumento leído de un slot de stack (`sp+4`) que
  el caller **nunca inicializa** en este camino. Demasiado ambiguo
  para testear sin investigar esa inicialización — **queda sin
  probar**, no se inventó un valor.
- Si byte bajo `== 1` (probado): ejecuta la secuencia de reset real,
  con escrituras REALES a registros de I/O:
  - `0x03004310 &= ~0x20` (limpia el bit que disparó todo esto).
  - `0x03007334 &= ~0x4` (otro word de estado, "addrB" del rotador).
  - `0x03002CB0 = 0xFFFFFFFF`, `0x03002CB0+4 = 0x00`,
    `0x03002CB0+5 = 0xFF` ("addrC", un struct de ~6 bytes).
  - `REG_IE` (`0x04000200`) bit6 (`0x40`): se limpia SOLO si el bit2
    (`0x4`) de `REG_SIOCNT` (`0x04000128`) está **limpio** — polaridad
    confirmada con test, el primer intento asumió la condición
    invertida (bit2 puesto → limpiar) y falló.
  - `REG_IE` bit7 (`0x80`): se limpia **siempre**, sin condición,
    después del paso anterior.
  - `REG_SIODATA8` (`0x0400012A`) `= 0xFFFF`.
  No llama a `FUN_0803a41c` en este camino.

### `FUN_0803a41c` — investigada por separado, con sus propios registros de entrada

Era la dependencia de `FUN_0803d6c0` que había quedado sin probar por
depender de un slot de stack (`sp+4`) que ESE caller específico no
inicializaba. Investigada aquí de forma aislada, con registros de
entrada controlados directamente (sin pasar por `FUN_0803d6c0`).

Recibe `r0` como un "índice de acción" de **1 a 13** (1-indexado).
Incrementa SIEMPRE un contador de byte en `0x03007300` y llena un
struct LOCAL de 12 bytes en el stack (limpiado primero con
`FUN_08027a48(ptr, 0, 0xc)` — mismo patrón memset ya visto en
`FUN_0801adf8`), cuyo primer byte es el índice recibido:

- Si `(índice-1)` cae en `[0,12]` (índice válido 1..13): calcula
  `tabla[índice-1]` — una tabla real de **13 punteros a función en
  ROM**, ubicada justo después del propio literal pool en `0x803a454`
  — y hace **tail-dispatch directo ahí vía `dispatch_call`, SIN
  restaurar `sp` ni hacer pop de `r4`/`r5` antes de saltar**, a
  diferencia del camino normal. Esto implica que el handler
  despachado hereda el stack SIN limpiar, con acceso todavía válido a
  los argumentos originales `r1`/`r2` guardados en `[sp+0]`/`[sp+4]`
  — una convención de llamada compartida entre los 13 handlers de esta
  tabla, **no investigada más a fondo** (se documenta el hallazgo, no
  se persigue ninguno de los 13 handlers).
- Si el índice es inválido (`0` o `>13`): entra a la rama de
  "fallback" — relee el MISMO contador de `0x03007300` (ya
  incrementado) como segundo byte del struct local, llama a
  `FUN_08027ab4(0x030072f0, puntero_local, 0xc)` (patrón memcpy, mismo
  visto en `FUN_08046eb0`) copiando el struct local a un buffer fijo,
  y hace `OR 0x40` sobre el MISMO flag compartido de `0x03004310` que
  ya aparece en `FUN_08027cac`/`FUN_0803d6c0` — **un bit nuevo de ese
  campo, no confirmado antes.** Esta rama SÍ restaura `sp`/`r4`/`r5` y
  termina en un `return;` C directo (el heurístico de detección del
  idiom de retorno Thumb-1 SÍ lo reconoció bien aquí).

**Gotcha de sesión (error mío al derivar el test, no bug de código):**
al leer el p-code por primera vez asumí que el `pop {r4,r5,...}` final
de la rama de fallback terminaba en OTRO `dispatch_call` genuino (por
el patrón recurrente de esta sesión de "pop + bx = branchind
explícito"). El test falló (`dispatch_call` nunca se llamaba) y al
releer el `.c` generado con cuidado confirmé que esta vez SÍ se
colapsó en `return;` directo — el heurístico sintáctico de
"la función guardó `lr` en memoria en algún punto" funcionó
correctamente en este caso. Se corrigió la aserción del test, no el
código generado.

La tabla de 13 punteros y los 3 literales de la rama de fallback se
leyeron con Python directo de `rom/baserom.gba` — ningún valor
inventado. Probadas ambas ramas con test funcional real.

### `FUN_0803d850` — CONFIRMADA: es el manejador del protocolo Joybus (link GBA↔GameCube)

La dependencia de `FUN_0803d6c0` que quedaba como la última función
grande pendiente de toda la Fase 3 (328 bytes, ~738 líneas de C
generado). Confirmado que **implementa el protocolo Joybus** (el
link cable GBA↔GameCube) por las direcciones reales:
`REG_JOYCNT` (`0x400010E`), `REG_SIOCNT` (`0x4000128`),
`REG_SIODATA8` (`0x400012A`), y los números mágicos de handshake
`0xC0DE`/`0xBEEF` — todos literales confirmados leyendo
`rom/baserom.gba` con Python, no inventados. No recibe argumentos.

**Estado compartido:** un flag de 32 bits en `0x03007334` (el MISMO
"addrB" ya confirmado en `FUN_0803d6c0`) con bits
`0x8`/`0x10`/`0x20`/`0x40`/`0x200`/`0x8000`; una posición de
referencia ("último checkpoint sincronizado") en `0x03002188`; la
posición actual en `*(*(0x03004280))+0x1c` (el MISMO campo de
posición X usado en `FUN_0800d17c`/`FUN_0800d4f0`); el struct
`addrC` en `0x03002CB0` (ya conocido); un contador de ciclos de
handshake en `0x03007354`; y una dependencia sin investigar,
`FUN_0803a1a4` (128 bytes).

**Máquina de estados (resumen; ver el `.c` generado para el detalle
completo de cada paso):**

1. Si bit `0x40` está LIMPIO: calcula `delta = posición_actual -
   0x03002188`. Si `delta > 300` (lejos): pone bit `0x8000` y
   retorna `1` de inmediato. Si `delta <= 300` (cerca): entra a un
   **loop de espera activa** hasta que bit `0x40` se ponga — presumiblemente
   vía una IRQ del hardware de link, fuera de este código.
2. Con bit `0x40` puesto: si bit `0x10` también está puesto, salta
   directo al paso 4. Si no: entra a un loop de espera esperando bit
   `0x20`. Con bit `0x20` limpio: si `addrC.word0 == -1`, pone bits
   `0x8` y `0x20`; si además `addrC.byte5 == 0`, manda `0xC0DE` por
   `SIODATA8` y arranca la transferencia (`SIOCNT|=0x80`,
   `JOYCNT=0xC0`). Después recalcula `delta` con la misma lógica del
   paso 1.
3. Con bit `0x10` puesto: limpia bits `0x10` Y `0x20`. Si bit `0x200`
   está limpio, REINICIA toda la función desde el paso 1 (otro loop
   de espera activa). Si está puesto, sigue al paso 4.
4. Llama a `FUN_0803a1a4` (sin investigar). Limpia bits `0x40` y
   `0x200`. Incrementa el contador de ciclos. Si `addrC.byte5 == 0`:
   manda `0xBEEF` por `SIODATA8` y arranca otra transferencia.
   Guarda la posición actual en `0x03002188` (nuevo checkpoint).
   Retorna `0`.

**Tres loops de espera activa dependen de que algo externo (una IRQ
del link) cambie un bit — no se pueden probar en un test aislado sin
inventar comportamiento, así que se dejaron sin probar
deliberadamente** (documentado, no forzado): paso 1 con `delta<=300`,
paso 2 con bit `0x20` limpio sin `addrC.word0==-1`, y paso 3 con bit
`0x200` limpio. Todos los caminos que SÍ terminan sin depender de una
IRQ están confirmados con test real.

**Tres gotchas de TEST reales encontrados y corregidos, los tres por
la misma causa (asumí la polaridad de un chequeo `ZR` sin verificar
el sentido exacto del salto antes de probar):**

1. El chequeo de `delta` tiene la polaridad invertida de lo que
   parece natural: `delta<=300` (cerca) es el que ENTRA al loop de
   espera; `delta>300` (lejos) es el que retorna de inmediato con
   bit `0x8000`. El primer intento de probar esto con `delta=0`
   **colgó el proceso de prueba** (loop infinito real) — se detectó
   con un arnés que usaba `timeout` antes de asumir que era un bug
   de verdad, y se corrigió la hipótesis (no el código).
2. El chequeo de `addrC.byte5` para disparar el envío de
   `0xC0DE`/`0xBEEF` también está invertido: `byte5==0` es el que SÍ
   manda el handshake, no `byte5!=0`.
3. El chequeo de bit `0x20` para entrar al bloque de envío de
   `0xC0DE` también está invertido: bit `0x20` PUESTO es el que
   SALTEA el bloque (ya se mandó, no reenviar); bit `0x20` LIMPIO es
   el que entra.

Los tres se encontraron ejecutando el código real con un arnés
descartable (con `timeout` para detectar cuelgues sin bloquear la
sesión) **antes** de escribir las aserciones del test real — nunca
se tocó el código generado, siempre se corrigió la hipótesis
repitiendo la prueba con la polaridad correcta.

### `FUN_08027ab4` — CONFIRMADO: es un `memcpy` real, optimizado

Hasta ahora varios tests de esta sesión (`FUN_08046eb0`,
`FUN_0803a41c`) habían *asumido* que esta función de 104 bytes es un
`memcpy(dest, src, cantidad)` por el patrón de sus argumentos, sin
leer nunca su cuerpo. Investigada ahora de punta a punta con test
real: **confirma la hipótesis exactamente, y es 100% auto-contenida
(sin llamadas a otras funciones).** Implementación clásica optimizada:

- Si `dest` (`r0`) Y `src` (`r1`) están AMBOS alineados a 4 bytes:
  copia `cantidad/4` words completas con acceso de 32 bits, y después
  los `cantidad%4` bytes sueltos uno por uno.
- Si CUALQUIERA de los dos no está alineado a 4 (no alcanza con que
  uno solo lo esté): copia los `cantidad` bytes uno por uno, sin usar
  nunca un acceso de 32 bits (evita un acceso desalineado real del
  hardware ARM).
- `cantidad == 0`: no copia nada.

Probados los tres casos (alineado con cola de bytes, desalineado
completo, cantidad cero) con guardas de memoria antes/después del
destino para confirmar que copia EXACTO la cantidad pedida, ni un
byte más. Pasó en el primer intento.

### `FUN_08027a48` — CONFIRMADO: es un `memset` real, optimizado (con una restricción real)

Misma situación que `FUN_08027ab4`: varios tests de esta sesión
(`FUN_0801adf8`, `FUN_0803a41c`) habían asumido que esta función de
106 bytes es un `memset(dest, valor, cantidad)`, sin leer su cuerpo.
Confirmado con test real, 100% auto-contenida:

- Si `dest` no está alineado a 4: escribe primero un "prefijo" de
  `min(4-(dest&3), cantidad)` bytes uno por uno hasta alinear (o hasta
  agotar `cantidad`, lo que pase primero).
- Con el resto ya alineado: escribe `resto/4` words completas de 32
  bits de una, y los `resto%4` bytes finales sueltos.
- Devuelve `dest` original en `r0` (convención real de `memset`).

**Restricción real importante, encontrada como bug de TEST (no de
código) al escribir el test:** el truco de ARM para armar la palabra
de relleno de 32 bits a partir del byte (`r6<<8|r6`, después
`<<16|r1`) **solo da el byte repetido correctamente si los bytes
ALTOS de `valor` (`r1`) ya vienen en cero** — a diferencia del
`memset` de C, que por estándar ignora los bytes altos de su
argumento `int`. El primer intento de este test pasó `valor=0x1234AB`
(con bytes altos "basura") y el resultado dio `0xBFBFBFAB` en vez de
`0xABABABAB` en las words. **Los dos callers reales conocidos
(`FUN_0801adf8`, `FUN_0803a41c`) siempre pasan `r1=0`** — con ese
valor la restricción nunca se manifiesta, así que esta función SÍ
funciona como un memset normal en todo uso real de la ROM; solo deja
de comportarse como tal si alguien la llamara con un byte distinto de
cero sin zero-extender el registro completo (no pasa en este juego).
Se corrigió el test (valores zero-extendidos), no el código generado.

**`FUN_08027d54` (una de las 29 funciones de `main`, confirmada con
test funcional): siembra los tres buffers de 24 bytes antes de que
`FUN_08027cac` los empiece a rotar.** Toca las MISMAS tres direcciones
(`0x03004350`, `0x03004390`, `0x03004370`) — limpia el primer word de
`0x03004350`, y copia esos 24 bytes (con el word0 ya en 0) a **los
otros DOS slots** (`0x03004390` y `0x03004370` terminan con contenido
IDÉNTICO). Esto explica por qué el "rotador" de `FUN_08027cac` tiene
sentido desde el primer frame: los tres buffers arrancan sincronizados.
También llama a `FUN_08026908` (sin investigar) y, según un byte de
flags en `*(0x03005D90+0xB)`, a `FUN_08027dc0` con argumento `0xC`
(byte en 0) o `3` (byte distinto de 0) — ninguna de las tres se
investigó todavía.

## Identificación de subsistemas por registro de I/O tocado

**Herramienta nueva:** `tools/analysis/scan_io_register_hits.py`. El
codegen del lifter traduce `ldr rX, [pc, #imm]` (casi cualquier
dirección de I/O, que no entra como inmediato Thumb/ARM) como
`mem_read32(UINT32_C(<dirección ROM del literal pool>))` — la dirección
de ROM queda como texto en el `.c` generado, pero el VALOR que hay ahí
(ej. `0x04000204` para `REG_WAITCNT`) **no aparece como texto**, hay que
leerlo de la ROM real. El script hace eso para cualquier función ya
lifteada y cruza el resultado contra una tabla de registros conocidos de
GBATEK — una forma rápida de ir detectando a qué subsistema pertenece
una función sin decompilarla a mano. Se corrió sobre las 384 funciones
que ya compilan (`--all`).

**Confirma lo ya conocido** (buena señal de que la herramienta funciona
bien): `FUN_0801f680` (el handler de VBlank, ya identificado en Fase 1)
toca `DMA0SAD`/`IF`/`IME`; `FUN_0801fa28` (el handler de VCount, ya
lifteado y probado) toca `IE`/`DISPSTAT`.

**Hipótesis nuevas con evidencia concreta (direcciones SIN confirmar con
un test — son candidatos fuertes, no hechos verificados):**

| Función(es) | Registros tocados | Hipótesis |
|---|---|---|
| `FUN_0801f8a8` (llamada por `main`) | `IME`, `DISPSTAT` | **CONFIRMADO con test funcional** (`tests/runtime/test_func_0801f8a8.c`): pone `IME=1` PRIMERO, después habilita `VBlank`+`Timer1` en `IE` (`0x11`) y el bit de IRQ en `DISPSTAT` (`0x08`) — orden inverso al "canónico" del AGB SDK (normalmente `DISPSTAT`/`IE` antes de `IME`, para no activar interrupciones a medio configurar); fidelidad al p-code real, no se "corrigió" el orden |
| `FUN_0801f168` (llamada cada vuelta por `FUN_08027cac`) | `KEYINPUT` (dos veces) | **CONFIRMADO con test funcional, los 3 caminos: deshabilitado, simple y multi-pad** (ver detalle abajo) |
| `FUN_080393d4` | `BLDCNT`, `BLDY` | **CONFIRMADO con test funcional:** `SetFade(bldcnt_bits, bldy_value)` — `BLDCNT=(r0&0xFFFF)\|0x80`, `BLDY=r1&0xFFFF` clampeado a máximo 16 |
| `FUN_08039e78` | (instala punteros, no toca I/O directo) | **CONFIRMADO con test funcional, actualizado en Fase 4** (ver "HLE de BIOS" más abajo): instala dos punteros (mismo patrón que `FUN_0802ce7c`/`FUN_08016a48`) Y dispara 2 `CpuSet` reales vía `FUN_0804c8c4` (336 + 228 bytes de ROM a IWRAM) — **NO es un cómputo muerto**: `FUN_0804c8c4` parecía un no-op bajo el lifter viejo (que ignoraba la SWI), pero hace una copia de memoria real. El hit de I/O (`BLDY`-numérico) sigue siendo una coincidencia de bits del control word de `CpuSet`, no una escritura real a ese registro. |
| `FUN_08039588` (sin probar todavía, mismo patrón que `FUN_080393d4`) | `BLDCNT`, `BLDY` | Candidato fuerte a ser otro `SetFade`, sin confirmar |
| `FUN_0800109c`, `FUN_08016a48` (llamadas por `main`), `FUN_08049718` | `FIFO_A`/`FIFO_B`, `SOUNDCNT_*`, `DMA1SAD`, `DMA2CNT_H`, `TM1CNT_L`, `DMA3SAD` | Driver de Direct Sound / DMA Sound (mismo mecanismo Timer1+DMA1/DMA2 ya confirmado en Fase 1 — esto parece ser el código de **inicialización**, no el retrigger en IRQ que ya conocíamos en `0x03000004`). **`FUN_08016a48` actualizado en Fase 4:** igual que `FUN_08039e78`, instala punteros Y dispara 2 `CpuSet` reales (528 + 848 bytes) vía `FUN_0804c8c4` — el hit de `SOUNDCNT_X`/`DMA3SAD` también es coincidencia numérica del control word, no escritura real. |
| `FUN_0803d45c`, `FUN_0803d850`, `FUN_0803e3a8` | `SIOCNT`, `SIODATA8`, `RCNT`, `IE`, `TM3CNT_H` | Comunicación serie / link cable — coincide con la opción **"GCN Link"** del menú principal (ver traza de Fase 2, `tools/trace/inputs/to_main_menu.csv`). `FUN_0803d6c0` (llamada SIN condición al principio de `FUN_08027cac`, cada vuelta "pesada") **ya CONFIRMADA con test funcional** — ver sección dedicada más arriba. |
| `FUN_08049870` | `IE`, `TM0CNT_H` | **CONFIRMADO con test funcional real** (Fase 4, "Motor de timers" más abajo): arranca `TM0` (`TM0CNT_H=0x80`, enable+prescaler `/1`) pero habilita en `IE` el bit de **Timer1** (`0x10`), no el de Timer0 — patrón real de cascada TM0→TM1 para un tick de baja frecuencia útil para el secuenciador de música. |
| `FUN_0800d3b0` (llamada por `main`) | `BG0CNT`, `BG0HOFS`, `BG0VOFS`, `BG2PA`, `BG3PA` | Inicialización de fondos (scroll + parámetros afines de BG2/BG3) |
| `FUN_080486b8` | `WIN0H`, `WIN0V` | Configuración de ventanas de recorte (windowing) |
| `FUN_0801f9f0`, `FUN_0801fa60`, `FUN_0801fa88` | `IE`/`IF` (mismo patrón que `FUN_0801fa28`, la VCount confirmada) | **CONFIRMADO** (re-volcando la tabla real + el bit de IE/IF que cada uno escribe — ver "Código copiado a IWRAM" arriba): `HBlank`, `Timer0` y `Timer3\|Serial` respectivamente. Ya no es hipótesis. |
| `FUN_0801f998` | `IE`, `DISPSTAT` | Mismo patrón de registros que los handlers de IRQ, pero **NO aparece en la tabla real de `0x03004290`** al re-volcarla — hipótesis descartada como sub-handler de esta tabla. Sigue sin explicación (¿toggle de IE puntual en otro lado del código?). |

**Importante:** esto es triage, no verificación — ningún nombre de esta
tabla se escribió en `symbols/functions.csv` (sigue con `FUN_<dirección>`
hasta que un test funcional real confirme el comportamiento, CLAUDE.md
principio 1). Sirve para priorizar qué función liftear/probar después.

**`FUN_0801f168` (lectura de pad, 342 bytes) — CONFIRMADO con test
funcional para 2 de sus 3 caminos** (`tests/runtime/
test_func_0801f168.c`). Estructura completa, leyendo el p-code
instrucción por instrucción:

1. Si un flag de 16 bits en `*(0x03004258)` es distinto de cero, la
   función solo llama a `FUN_0801f0e4` (sin investigar, se stubea) y
   retorna — probablemente "pad deshabilitado" (cutscene, menú
   bloqueado, etc.). **Probado.**
2. Si el flag es cero, lee el byte en `*(0x03004110)` (`0x030040E0+0x30`
   — direcciones calculadas con aritmética de constantes, no doble
   dereferencia) y bifurca:
   - Si es `>= 2`: camino **multi-pad, NO probado**. Carga 7
     direcciones distintas (vía `r10/r9/r8/r12/r7/r5/r4`,
     `0x03004220..0x03004270` — las MISMAS direcciones que el camino
     simple usa para sus propios cálculos, ver abajo) y entra a un
     loop considerablemente más complejo — tiene toda la forma de
     procesar hasta 3 "fuentes" de pad (jugador local + 2 del link de
     GameCube, coincide con el cluster de comunicación serie ya
     identificado más arriba). Queda pendiente para una sesión
     dedicada.
   - Si es `<= 1` (probado con `0`): **camino simple, CONFIRMADO
     completo:**
     1. `*(0x03004270) = *(0x03004220)` — guarda el "down" del slot A
        del frame anterior.
     2. `*(0x03004220) = REG_KEYINPUT ^ 0x3FF` — invierte activo-bajo a
        activo-alto; esto es el "down" actual, slot A.
     3. `*(0x03004228) = down_actual & (down_actual ^ down_anterior_A)`
        — "recién presionado" relativo a A (idiom clásico
        `pressed = cur & (cur^prev)`).
     4. `*(0x03004230) = down_anterior_A & (down_actual ^ down_anterior_A)`
        — "recién soltado" relativo a A.
     5. `*(0x03004248) = *(0x03004238)` — guarda el valor anterior del
        slot **C** (independiente de A).
     6. `*(0x03004238) = down_actual` — el slot C se sincroniza con el
        mismo "down actual" de A (duplicado, no un cálculo distinto).
     7. `*(0x03004250) = down_actual & (down_actual ^ down_anterior_C)`
        — "recién presionado" relativo a C — **independiente del
        cálculo relativo a A**, puede divergir si algo más escribe C.
     8. `*(0x03004218) = down_anterior_C & (down_actual ^ down_anterior_C)`
        — "recién soltado" relativo a C.
     9. Lee el byte en `*(0x03004111)` (`0x030040E0+0x31`) como índice
        (`0` o `1`) hacia `*(0x03004220 + índice*2)` (releyendo el
        propio "down actual" recién escrito en el paso 2, si índice=0
        — esto sugiere que `0x03004220` podría ser en realidad un
        array de 2 entradas de 16 bits, una por jugador en un modo
        hotseat sin link, aunque no se confirmó un segundo escritor).
        Si el resultado enmascarado con `0x3FF` es distinto de cero
        (algún botón activo), resetea un contador de inactividad en
        `*(0x03004240)` a `0`; si es cero, lo incrementa en 1 —
        clásico contador de "frames sin input" (auto-scroll de menú,
        animación idle, etc.).

**ACTUALIZACIÓN: camino multi-pad (`>= 2`) — CONFIRMADO con test
funcional real.** Resuelve de paso la duda anterior sobre si
`0x03004220` era un array: **SÍ lo es, de 4 entradas de 16 bits —
y lo mismo pasa con `0x03004238`/`0x03004248`/`0x03004250`/
`0x03004218`** (los slots A y C son arrays de 4, no valores únicos;
el camino "simple" de arriba solo toca la entrada `0`, por eso
parecían valores sueltos).

- **Array A** (actual `0x03004220`, anterior `0x03004270`, pressed
  `0x03004228`, released `0x03004230`): un loop de **4 vueltas**
  (mismo gotcha "LS" de ARM) procesa las 4 entradas SIEMPRE, sin
  importar el selector. El "down" de cada entrada viene de un array
  NUEVO, crudo, en `0x03004268` — sin XOR ni transformación (se
  asume ya activo-alto; qué lo puebla sigue sin investigarse,
  probablemente el receptor del link de GameCube). Misma fórmula
  clásica `pressed=D&(D^prev)` / `released=prev&(D^prev)` por
  entrada.
- **Array C** (actual `0x03004238`, anterior `0x03004248`, pressed
  `0x03004250`, released `0x03004218`): el "down" viene de
  `REG_KEYINPUT ^ 0x3FF` (igual que el camino simple), pero **solo
  se actualiza la entrada en el índice que indica el byte selector**
  (`*(0x03004111)`) — las otras 3 entradas quedan intactas ese
  frame. Esto resuelve la duda anterior: NO es que A y C puedan
  "divergir" de forma rara — C es un array selector-indexado por
  diseño, mientras A se actualiza completo cada frame.
- **Contador de inactividad** (`0x03004240`): depende
  EXCLUSIVAMENTE de `A[selector] & 0x3FF` — confirmado que mover
  botones de `REG_KEYINPUT` (que solo afecta C) NO cambia el
  contador, solo lo hace actividad en la fuente seleccionada del
  array A.

**CERRADO el dead-end "voz 8" de Fase 5 exactamente acá (2026-10-22,
ver `docs/DECISIONS.md` misma fecha).** `*(0x03004250)` (array C,
entrada 0, "recién presionado") es EXACTAMENTE el `table[M]` que
`func_0802401c` lee para decidir qué acción de juego tomar según qué
botón se acaba de presionar — no es una tabla de "modos" ni nada
relacionado con audio, es el bitmask de botones de este frame. El bug
real NO estaba en esta función (ya completamente documentada y
verificada arriba) ni en el mixer de audio — estaba en que
`bus_init()` (`src/runtime/bus.c`) nunca inicializaba `REG_KEYINPUT`
antes de arrancar, dejándolo en `0x0000` (el `memset` genérico de
`g_io`) en vez del valor de reposo real `0xFFFF` (ninguna tecla
presionada) — con las 10 teclas falsamente "presionadas" a la vez,
`REG_KEYINPUT^0x3FF` daba `0x3FF` en vez de `0`, y toda la cadena de
decisiones de juego que dependía de ese bitmask (incluida la rama
hardcodeada de voz=8 del alocador de canales de audio, varios niveles
río abajo) tomaba un camino que el juego real, sin ningún botón
tocado, nunca toma. Corregido con `mem_write16(0x04000130, 0xFFFF)` en
`bus_init()`.

Confirmado EJECUTANDO el código real con un arnés descartable a lo
largo de varias llamadas consecutivas (no hay fórmula de referencia
externa contra la cual verificar esta lógica de combinación de
fuentes de pad — es puramente específica del juego). **Primer
intento del arnés llevó a una contradicción** (asumí que el array C
era un solo valor compartido, como parecía en el camino simple) —
se resolvió releyendo el p-code con cuidado y confirmando que C
también es un array de 4, indexado por el selector.

**Sigue sin investigar:** qué popula el array crudo `0x03004268` y
qué escribe `0x03004110`/`0x03004111` para activar este camino
(candidatos: el cluster de comunicación serie / GCN Link ya
identificado en la tabla de arriba).

### `FUN_0801f0e4` — CONFIRMADO: limpia TODO el bloque de estado del pad

La dependencia del camino "deshabilitado" de `FUN_0801f168` (arriba),
investigada ahora de punta a punta. No recibe ningún argumento (100%
auto-contenida) y limpia (escribe `0`) **8 buffers de 4 words de 16
bits (8 bytes) cada uno**, en las direcciones:
`0x03004218`, `0x03004220`, `0x03004228`, `0x03004230`, `0x03004238`,
`0x03004248`, `0x03004250`, `0x03004270`.

**Son EXACTAMENTE las mismas 8 direcciones que el camino "simple" de
`FUN_0801f168` lee/escribe cada frame** (down-actual y pressed/
released de los slots A y C, más el down-anterior de A) — confirma
que es el mismo bloque de estado, no una coincidencia de direcciones.
Cuando el pad está deshabilitado, esta función resetea TODO ese
estado de una sola vez.

**Detalle sin explicar todavía:** `FUN_0801f168` escribe solo 1 word
(2 bytes) por campo cada frame, pero esta función limpia 4 words (8
bytes) por campo — o cada campo es en realidad un array de 4 entradas
(uso no confirmado por `FUN_0801f168`), o limpia memoria de más por
seguridad/alineación. Se documenta sin forzar una explicación.

**Gotcha real de TEST (no de código), mismo error "LS" de ARM ya
documentado varias veces en esta sesión:** el primer intento asumió 3
words por buffer (el límite literal del loop es `3`), pero la
condición de corte es "menor-o-igual" → corre con índices `0,1,2,3`,
CUATRO words. El primer test (con guardas a ±2 de cada buffer) falló
porque, al estar la mayoría de los buffers espalda con espalda, la
"guarda" de uno coincidía con el primer word real del siguiente — no
era un error, el siguiente buffer también se limpia de verdad. Se
reescribió rellenando TODO el rango (8 buffers + los 2 huecos reales
entre ellos) con un centinela y verificando que solo las 32 words de
los 8 buffers queden en 0, con los huecos intactos.

## Dependencias chicas confirmadas — barrido de "todo lo que falte"

Tras cerrar las últimas funciones grandes de Fase 3, el usuario pidió
explícitamente cerrar TODO lo pendiente del proyecto ("termina con
todo lo que falte entonces" → "Todo, incluidos los pendientes
permanentes"). Esta sección documenta los hallazgos de direcciones e
idioms de las dependencias chicas confirmadas en ese barrido (ver
`docs/PROGRESS.md` para la narrativa completa y los bugs de test).

**Primer lote (18 funciones, 87/87 tests):**
- `FUN_0803c58c` (8B): limpia `*(0x03002170)`.
- `FUN_08027dd0`/`FUN_08027dc0`: init de un slot rotativo en
  `0x03004390` — `word0=0x80|r0`, `word1=r1`, `word2=r2`, resto 0.
- `FUN_0801178c`/`FUN_08011bf8`: memset de 8/0x14 bytes vía la
  `FUN_08027a48` real (memset confirmada).
- `FUN_08011a20` (limpia `0x03003164` + 12 vueltas sobre
  `0x030032F0`, stride 8, llamando a `FUN_0801178c`) /
  `FUN_08011bd0` (limpia `0x03003350` + 12 vueltas sobre
  `0x03003170`, stride 0x14, llamando a `FUN_08011bf8`) /
  `FUN_080117bc` (trampolín de ambas + limpia `0x03003160`).
- `FUN_0801f314`: limpia 4 words desde `0x03004258`.
- `FUN_08037c74`: memset de 2040 bytes en `*(0x03005D90)+0x10` vía
  `FUN_08027a48` real.
- `FUN_0801f998`: **`SetVCountIRQ(line)`** real del AGB SDK
  (`REG_IE|=4`, `REG_DISPSTAT=(prev|0x20)|(line<<8)`). `FUN_08046fb0`
  es su llamador (limpia `0x03007388` primero).
- `FUN_0801f944`: **`SetCallback2(puntero)`**, idéntica idiom a
  `FUN_0801f8ec` ya confirmada, sobre `struct+0x08` de
  `*(0x03004280)`: puntero no-nulo se instala tal cual, cero instala
  el default `FUN_0801fab0` (`0x0801FAB1`).
- `FUN_0802d130`: limpia 1 byte + un array de 32 bytes.
- `FUN_0803513c`/`FUN_08035164`/`FUN_08035188`: el **`ClearGpuMemory`**
  real del arranque del AGB SDK — 3 DMA3 de fuente fija que limpian
  VRAM (`0x06000000`), OAM (`0x07000000`) y Palette RAM (`0x05000000`)
  respectivamente, con `DMA3SAD/DAD/CNT` verificados exactos
  (`0x8100C000`/`0x85000100`/`0x81000200`). `FUN_08035128` las
  encadena — cierra la última dependencia stubeada de `FUN_080350a4`
  (una de las 29 funciones de `main`).

**Segundo lote (11 funciones, 98/98 tests):**
- `FUN_0801f004` (22B): **"BeginRead(buffer)"** — dado un puntero a un
  buffer con prefijo de longitud (patrón de streams del AGB SDK), arma
  un iterador de 3 punteros en `0x03001b94` (actual=buffer),
  `0x03001b9c` (siguiente=buffer+4, salta el prefijo) y `0x03001b98`
  (fin=buffer+`*buffer`). Retorna 0.
- `FUN_0803807c` (10B): copia 16 bits de `0x03005d80` a
  `REG_DISPSTAT` (`0x04000004`) — un "ApplySavedDispstat".
- `FUN_080458d0` (40B): inicializa la entrada `índice` (stride 16
  bytes) del array en `0x03002200`: `word0=índice`, `word1=0`, byte en
  offset+8 con bit0x1 limpio (preserva el resto), `word3(+0xC)=0`.
- `FUN_0804ccf0` (2B): el trampolín genérico `bx r0` /
  `dispatch_call()` — ya aparecía como dependencia de varios handlers
  (VCount, HBlank); ahora tiene su propio test dedicado.
- `FUN_0800dda4` (34B): llama 4 veces (gotcha "LS", límite 3→4) a
  `FUN_0800ddcc` (56B, sin investigar) ignorando su propio parámetro, y
  después inicializa una cabecera de struct en `0x03002ef0`:
  `word0=2`, halfword en `+4=0`.
- `FUN_0800d600` (36B): trunca su parámetro a 16 bits (idiom
  LSL#16+LSR#16), llama a la `FUN_0800dda4` real, y completa la MISMA
  cabecera `0x03002ef0` con OR (`word0|=2`, halfword en
  `+4|=(param&0xFFFF)|0x40`) — confirma que ambas funciones comparten
  la misma estructura de cabecera.
- `FUN_08011a48` (38B): recorre las 12 entradas (gotcha "LS", límite
  `0xb`→12) del array `0x030032F0` — EL MISMO array que usa
  `FUN_08011a20` — y llama a `FUN_08011a74` (114B, sin investigar)
  para cada entrada con bit0x1 puesto en su byte0.
- `FUN_08044fc0` (42B): guarda un "modo" byte en `0x030021f8`, hace
  lookup en una tabla REAL de punteros de la ROM en `0x08D7419C`
  (`tabla[modo]`), llama a la `FUN_0801f004` real sobre el puntero
  encontrado (BeginRead), y fija `0x030021f9` en `0x20` si modo==2 o
  `0x2c` si no.
- `FUN_0802ead8` (42B): combina los retornos de dos dependencias sin
  investigar (`FUN_080278e4` 154B con r0=0x8000; `FUN_08024d18` 56B
  con r1=0x80, r2=0x100 — r0 queda con basura de la llamada anterior,
  NO es un argumento real) guardándolos en `0x03001e30`/`0x03001e34`
  respectivamente, y limpia 8 bytes en `0x03005868`.
- `FUN_08046ef0` (44B): escribe un contador en `0x03002250+0x2`,
  **espera activa** mientras `*(0x03002250)!=0` (el loop lee el valor
  UNA sola vez antes de entrar — depende de que una IRQ externa lo
  limpie, igual que los loops de `FUN_0803d850`), llama a
  `FUN_08047084` (50B, sin investigar), hace un `memcpy` real
  (`FUN_08027ab4` ya confirmada) de `count*16` bytes a `0x03002304`, y
  **vuelve a poner el mismo flag de espera en 1**
  (`0x03002304 - 0xB4 == 0x03002250` — confirma que ambos literales
  apuntan a la misma cabecera de struct: offset 0 = flag
  ocupado/listo, offset 2 = contador).
- `FUN_0803801c` (46B): llama a `FUN_0803804c` (32B, sin investigar)
  una vez con `(r0,r1,r2)`; si `count(r1)>0`, itera `count` veces
  llamando a `FUN_0804ccb0` (62B, sin investigar) con `((uint16_t)r0_i,
  r2_i)` incrementando `r0` de 1 en 1 y `r2` de 8 en 8; siempre cierra
  llamando a la `FUN_0803807c` real.

**Dependencias transitivas descubiertas en este barrido, todavía sin
investigar (stubeadas con doble de prueba que solo registra
llamada+argumentos):** `FUN_0800ddcc` (56B), `FUN_08011a74` (114B),
`FUN_080278e4` (154B), `FUN_08024d18` (56B), `FUN_08047084` (50B),
`FUN_0803804c` (32B), `FUN_0804ccb0` (62B).

**`FUN_080272ec` (22B):** división Q8 con signo — `((int16_t)r0 * 256)
/ (int16_t)r1`, usando la `FUN_0804cd2c` real ya confirmada (división
entera truncada hacia cero), complemento de la multiplicación Q8 ya
confirmada en `FUN_080272d0`.

**`FUN_0801155c` (208B, ~940 líneas generadas) — la función más
compleja investigada en la sesión, resuelta 100% empíricamente con un
arnés C instrumentado (printf temporales, nunca commiteado) porque el
trazado a mano de los shifts `<<16/>>N` ya había producido un error
real (en `FUN_080272ec`) antes de llegar acá.** Construye una tabla de
32 bytes de aceleración (ease-in/ease-out) en dos tramos lineales sobre
`0x03001930` (`ARRAY_BASE+8` hasta `+0x27`), usando `FUN_080272d0`
(multiplicación Q8) y `FUN_080272ec` (división Q8) reales para calcular
el paso de cada tramo, y actualiza `*(0x030018e0)` con un valor
clampeado a máximo 512 (nunca clampea negativos; si el parámetro ya es
igual al valor actual, no hace nada). **Hallazgo real:** cada entrada
de la tabla usa un **shift aritmético de 8 bits** (floor hacia
-infinito), NO división truncada hacia cero — solo se nota con valores
negativos. Y con parámetros muy negativos, el primer tramo puede
superar las 31 entradas nominales y escribir más allá del tamaño real
de la tabla: un **overflow genuino del hardware original**, reproducido
fielmente (confirmado escribiendo 67 bytes en vez de 32 en un caso de
prueba real, nunca "corregido" — CLAUDE.md principio 2).

## `FUN_08000618` — el orquestador más grande de toda la Fase 3

562 bytes, ~1427 líneas generadas, el último pendiente grande del
barrido de "todo lo que falte". Resuelta con el mismo arnés
instrumentado más sondeo empírico directo del binario real compilado
para cada condición de activación — no es una fórmula matemática única
sino control de flujo con ~20 condiciones independientes, orquestando 9
subsistemas sin investigar (algunos de 1200+ bytes: `FUN_080023e8`
1292B, `FUN_08002c98` 1276B) y 2 trampolines "bx r9"/"bx r10" ya
confirmados como reales (`FUN_0804cd14`/`FUN_0804cd18`, mismo patrón
que `FUN_0804ccf0`).

**Estructura confirmada, dado `(r0=puntero_header, r1=modo)`:**
- Un flag compartido en `0x03004310` (el MISMO struct global de
  `FUN_08027cac`/`FUN_0803d6c0`/`FUN_0803a41c`) selecciona, vía
  `*(0x03004310) & 0x10008`, cuál de 2 listas enlazadas recorrer:
  `==8` → lista en `header+0x0` (siguiente en nodo+0x0); `!=8` → lista
  en `header+0x4` (siguiente en nodo+0x4). Por cada nodo: llama a
  `FUN_08001ccc(nodo, modo)` (sin investigar — confirmado que es un
  dispatcher de 242 bytes/685 líneas que enruta por tipo de nodo a ~10
  sub-handlers propios, el nivel de anidamiento donde este barrido se
  detiene).
- Después, SIEMPRE recorre de nuevo `header+0x0` (una lista separada de
  "objetos a actualizar"), por nodo: si `nodo+0x94 != 0` llama a
  `FUN_080031e4(nodo)`; siempre copia `nodo+0x20/+0x24` a
  `nodo+0x18/+0x1c` y llama a `FUN_080034d8(nodo)`.
- La recorre una TERCERA vez: si `(*(nodo+0xc) & 0x1003) == 0x1001`,
  llama a `FUN_08003248(nodo)`.
- Siempre llama a `FUN_080305e4()` (sin argumentos relevantes).
- Si `modo == 1`: recorre el arreglo global en `0x03002700` (cantidad
  en `0x030015b8`) llamando a `FUN_08031164(índice)` por cada entrada
  con bit `0x40000000` de `*(entrada+0xc)` puesto; después un loop FIJO
  de 3 vueltas llama a `FUN_08031164(índice)` sin condición.
  `FUN_0802d010()` se llama cuando el bit `0x100` de `*(entrada+0xc)`
  está puesto.

**Hallazgo real importante: dos contadores globales compartidos,
`*(0x03002ca8)` y `*(0x030024f8)`, se ponen en 0 por esta misma función
al arrancar (housekeeping), y gatean 4 llamadas más** (`FUN_08002c98`,
las 3 llamadas a `FUN_080023e8`, y la condición de `FUN_0804cd18`
dependiente de `0x03002ca8 > 0`). Confirmado — leyendo las 685 líneas
completas de `FUN_08001ccc` (la única dependencia llamada ANTES de esos
chequeos) — que NINGUNA escritura a esas direcciones ocurre ahí
tampoco; el valor real se puebla dentro de uno de sus ~10 sub-handlers
sin investigar, otro nivel de anidamiento fuera de alcance razonable
para esta función. Esas 4 llamadas quedan documentadas como no
activables sin inventar un efecto secundario no verificado de una
dependencia sin investigar (CLAUDE.md principio 2).

## `FUN_08027864`/`FUN_080278e4` — el allocador dinámico real (malloc/calloc)

Hallazgo real importante que cierra una duda abierta desde Fase 1:
`FUN_08027830` ya conectaba la copia ROM→EWRAM del arranque con un
`InitHeap`-like, pero el allocador propiamente dicho no estaba
identificado. Son esta pareja, construida sobre el mismo sub-pool ya
confirmado de `FUN_08027b20` (arreglo de categorías en `0x03001dc0`,
contador de categorías inicializadas en `0x03001dd0`).

**`FUN_08027864` (120B) = malloc(tamaño):**
1. Redondea `tamaño` hacia arriba a múltiplo de 16.
2. Recorre las categorías `0..contador-1`: el puntero libre actual de
   cada una es `*(0x03001dc0 + 4 + índice*16)` (`entry[índice].word1`).
   Si es 0, pasa a la siguiente categoría.
3. Dentro de una categoría, recorre la cadena de chunks libres vía
   `*(chunk+8)` (siguiente), preguntando a `FUN_08027b68(chunk, índice)`
   (sin investigar) cuánto espacio libre queda desde ese chunk, hasta
   encontrar uno suficiente.
4. Si encuentra uno y sobra espacio (`tamaño < disponible`, split): arma
   un "resto" en `chunk + tamaño + 0x10` y lo empalma en las 2 listas
   enlazadas dobles intrusivas del nodo (`FUN_08027b88`/`FUN_08027b9c`,
   offsets `+0x0/+0x4` y `+0x8/+0xc` del mismo nodo — dos cadenas
   independientes, sin investigar su propósito exacto de cada una).
5. En ambos casos (con o sin split): desempalma el chunk de la cadena
   de su categoría (`FUN_08027c00`, sin investigar), marca
   `chunk+0x8 = índice`, `chunk+0xc = -1` (sentinela "en uso"), y
   retorna `chunk + 0x10` (el puntero útil, después del header de 16
   bytes).
6. Si ninguna categoría tiene espacio: retorna 0.

**`FUN_080278e4` (154B) = calloc(tamaño):** idéntica lógica sobre el
MISMO arreglo/contador, pero si la asignación tuvo éxito limpia a cero
el bloque entero vía la `FUN_08027a48` real ya confirmada
(`memset(puntero, 0, tamaño_redondeado)`).

**3 wrappers triviales, antes deferidos, ahora confirmados:**
`FUN_080119b0`/`FUN_08026908` (`calloc(512)` cada uno, guardando el
puntero + un dato extra en un struct/global) y `FUN_0802c6b0`
(`malloc(440)`, sin limpiar — la única de las 3 que usa `FUN_08027864`
en vez de la variante calloc).

Las 4 dependencias chicas de manejo de listas (20–42 bytes) quedan
stubeadas — se confirmó la orquestación del allocador (búsqueda, split,
retorno), no la mecánica interna exacta de cada lista.

## `FUN_0800d17c` — update de hasta 4 "sims"

**CONFIRMADO con test funcional parcial** (`tests/runtime/
test_func_0800d17c.c`), 558 bytes (~1670 líneas de C generado, la
función más grande de toda la Fase 3). Es uno de los 7+1 subsistemas
sin nombrar que llama `FUN_08027cac` cada frame.

**Estructura general:** recorre un array de **4 entradas de 108 bytes
(`0x6C`) cada una**, base real en ROM `0x03002EF8` — mismo gotcha "LS"
de ARM visto repetidamente en esta sesión (el límite de comparación es
`3`, pero el loop procesa índices `0..3`, 4 vueltas). El tamaño del
array (4) sugiere que cada entrada representa un "sim"/personaje
activo — coherente con el nombre del juego.

Cada entrada tiene un campo `flags` en `+0x18`:
- Si `flags & 0xF == 0`: la entrada está inactiva (vacía), se salta
  entera sin tocar ningún otro campo. **Confirmado con test** para 3 de
  las 4 entradas.
- Si `flags & 0xF != 0`: la entrada está activa, y según otros bits de
  `flags` (al menos bit0=`0x1`, bit1=`0x2`, bit2=`0x4`, bit3=`0x8`)
  entra a distintas sub-ramas.

**Sub-rama con bit0 puesto, CONFIRMADA con test completo: un mecanismo
de "tween" (interpolación hacia un objetivo en N frames).** Campos de
la entrada: posición actual X/Y en `+0x24`/`+0x28`, objetivo X/Y en
`+0x34`/`+0x38`, contador de frames restantes (16 bits) en `+0x3c`.
Por cada eje: `delta = objetivo - actual`; llama a `FUN_0804cd2c(delta,
contador)` que devuelve un "paso"; suma el paso a la posición actual;
decrementa el contador en 1. **`FUN_0804cd2c` CONFIRMADA por
separado** (ver sección dedicada más abajo): es la rutina de
**división entera con signo** del runtime del compilador — el "paso"
es literalmente `delta / contador` (distancia restante repartida en
los frames que quedan), truncado hacia cero. Después copia
la posición actual recién actualizada a `+0x1c`/`+0x20` (probablemente
la posición "visible"/renderizada, separada de la posición "lógica" en
`+0x24`/`+0x28` — permitiría que el renderizado interpole
suavemente), y fija el bit `0x40` de `flags`.

**Hallazgo real de polaridad, encontrado y corregido durante el test:**
ese mismo bit `0x40` recién fijado es lo que **DISPARA** (no lo que
salta) una llamada inmediata a `FUN_0800d4f0(índice)` — la primera
versión del test asumió la polaridad inversa (que bit `0x40` set
significaba "ya hecho, saltar"), falló, y se corrigió la aserción
después de releer el p-code con cuidado. El código generado estaba
bien desde el principio.

**`FUN_0800d4f0` CONFIRMADA por separado (ver sección dedicada más
abajo): NO es parte del tween.** Es un mecanismo DISTINTO de
movimiento a velocidad constante por eje (acumulador de fase de punto
fijo), sobre el MISMO array/entrada — que el tween dispara al
terminar, probablemente para encadenar una animación secundaria
(órbita/wobble) una vez que el "sim" llega a su destino.

**ACTUALIZACIÓN: bits 1, 2 y 3 de `flags` — CONFIRMADOS con test
funcional real (ver detalle completo más abajo).** El `flags` de
cada entrada NO es un selector mutuamente excluyente — los 4 bits
son chequeos INDEPENDIENTES en secuencia dentro de la misma llamada,
y bit1 dispara bit3 en el mismo frame en que se activa (igual que el
tween, bit0, dispara `FUN_0800d4f0` vía bit `0x40`).

- **bit1 (`0x2`) + bit3 (`0x8`): implementan `ObjAffineSet`, el
  algoritmo clásico del SDK de GBA para la matriz de rotación 2x2 de
  un sprite afín.** bit1 solo acumula una fase (`entry+0x46 +=
  entry+0x48`) y dispara bit3 con un `OR` (sin `goto`, sigue
  ejecutando en la misma llamada). bit3 extrae el ángulo del byte
  alto de esa fase, calcula seno/coseno Q8 vía el kit de trig ya
  confirmado (`FUN_080272a8`/`FUN_080272bc`/`FUN_080272d0`), escribe
  la matriz `PA/PB/PC/PD = (cos·r, sen·r, -sen·r, cos·r)` en
  `entry+0x4e/0x50/0x52/0x54`, y calcula el centro de rotación
  compensado con la fórmula estándar de pantalla GBA — las
  constantes `0xF0<<7` (=240, ancho real de pantalla) y `0xA0<<7`
  (=160, alto real) aparecen EXACTAS en el p-code, confirmando que
  esto es matemática de posicionamiento de sprite en pantalla, no
  una coincidencia numérica — escrito en `entry+0x58/0x5c`. Al
  terminar, `flags` pierde el bit3 y gana el bit `0x10` (fuera del
  rango `&0xF` que decide si la entrada sigue "activa" — no
  investigado qué lee ese bit después). `FUN_080273a0` (suma de
  vectores) resultó ser del camino del TWEEN (bit0), no de bit1/3.
  Fórmula completa derivada leyendo cada instrucción (no empírica).
- **bit2 (`0x4`): acumulador de 16 bits con clamp entre dos límites
  según el signo del paso.** `entry+0x3e += entry+0x40` (el "paso",
  con signo); si el paso es positivo y el resultado supera el techo
  `entry+0x44`, se ajusta exacto al techo; si el paso es negativo y
  el resultado cae bajo el piso `entry+0x42`, se ajusta exacto al
  piso. Confirmado EMPÍRICAMENTE (se corrió el código real con un
  arnés descartable variando los valores de entrada, en vez de
  derivar cada comparación a mano — no hay fórmula textbook contra
  la cual verificar un clamp así, así que ejecutar el código real es
  la fuente de verdad legítima aquí). **Sin verificar:** el código
  usa también `entry+0x46`/`entry+0x48`, probablemente para el caso
  de un paso tan grande que cruce más de un límite en una sola
  llamada — no se probó (los pasos usados en el test cruzan como
  mucho un límite).
- **`FUN_0800d4f0` NO se llama en ninguno de los 3 caminos de bit1/2/3**
  probados (se confirmó linkeando un stub con contador que revelaría
  una llamada inesperada) — queda confirmado que solo lo dispara el
  tween (bit0) vía el bit `0x40`, ya documentado arriba.
- **Pendiente real (menor):** el campo que funciona como índice hacia
  una tabla combinada con máscaras `0xF0`/`0x7`/shifts, mencionado en
  una lectura anterior incompleta, resultó ser simplemente el cálculo
  del centro de rotación arriba (constantes de pantalla, no un índice
  de sprite/tile como se especuló inicialmente) — pendiente cerrado.

### `FUN_0804cd2c` — CONFIRMADA: es la rutina de división entera con signo del runtime

Hasta ahora solo estaba stubeada como "paso del tween" para probar
`FUN_0800d17c`, sin leer su cuerpo. Investigada por separado: **es la
rutina de división entera CON SIGNO del runtime del compilador**
(`r0=dividendo`, `r1=divisor`, retorna el cociente) — el ARM7TDMI de
la GBA no tiene instrucción de división en hardware, así que el
compilador linkea esta rutina de software. Implementación clásica de
"división binaria larga": alinea el divisor desplazándolo a la
izquierda hasta acercarlo a la magnitud del dividendo, resta-y-
desplaza acumulando el cociente bit a bit, con el signo del resultado
calculado por XOR de los signos originales ANTES de tomar valores
absolutos (truncamiento hacia CERO, no hacia `-infinito` — igual que
la división con signo de C).

- Si `divisor == 0`: llama a `FUN_0804cdc0` — que SÍ es un no-op
  genuino de 2 bytes (`mov pc,lr`, sin SWI ni ningún acceso a memoria)
  — y retorna `0` (sin crash ni trap real en este build). **Corrección
  de una afirmación anterior (Fase 4, docs/DECISIONS.md 2026-10-19):**
  esta función NO es del mismo tipo que `FUN_0804c8c4`/`FUN_0804c8ec`
  — esas dos SÍ llaman a SWI reales de la BIOS (CpuSet y
  VBlankIntrWait respectivamente), solo parecían no-ops porque el
  lifter viejo ignoraba todos los `CALLOTHER` sin distinguirlos.

Confirma que el "paso del tween" de `FUN_0800d17c` es literalmente
`distancia_restante / frames_restantes` — un uso típico de división
entera, no un cálculo especial. Probados 12 casos (positivo/positivo,
negativo/positivo y combinaciones, división exacta, divisor mayor que
el dividendo, números grandes, y división por cero). **Bug real de
TEST (error aritmético mío, no de código):** calculé a mano
`123456/17 = 7261`, pero el resultado correcto es `7262` (verificado:
`17*7262=123454`, resto `2`) — corregido el valor esperado tras
revisar la cuenta, no el código generado.

### Kit de trigonometría/vectores en punto fijo — CONFIRMADO, usado por las sub-ramas de `FUN_0800d17c`

Las 3 sub-ramas sin probar de `FUN_0800d17c` (bits 1/2/3 de `flags`,
ver sección dedicada más abajo) dependen de 6 funciones chicas que
forman un kit de trigonometría/vectores en punto fijo, todas
confirmadas con test real:

- **`FUN_08027218` (60 bytes): tabla de SENO Q16.** Recibe un ángulo
  como byte con signo (-128..127 = círculo completo en 256 pasos,
  convención clásica de GBA) y retorna
  `trunc(sin(ángulo·2π/256)·65536)` — truncado hacia CERO, no floor.
  Internamente usa una tabla real en ROM (`0x8057860`) con plegado de
  cuadrante. Confirmado empíricamente contra la fórmula de referencia
  para 26 ángulos (los 4 cuadrantes + negativos) — coincidencia
  exacta en los 26 casos.
- **`FUN_0802725c` (68 bytes): tabla de COSENO Q16**, misma
  convención de ángulo, misma fórmula con `cos()`, mismo truncamiento
  hacia cero. Confirmado igual.
- **`FUN_080272a8` (89 bytes): `FUN_08027218` reducido a Q8`** —
  llama al seno Q16 y hace `>>8` ARITMÉTICO (floor, no trunc —
  distinto del truncamiento de la tabla misma) sobre el resultado.
- **`FUN_080272bc` (89 bytes): análoga a `FUN_080272a8` pero con
  `FUN_0802725c` (coseno Q8)**.
- **`FUN_080272d0` (148 bytes): multiplicación Q8 con signo.** Recibe
  dos valores de 16 bits con signo, multiplica (producto de 32 bits)
  y divide por 256 con TRUNCAMIENTO hacia cero (usa el truco de sumar
  `0xFF` antes del shift aritmético solo si el producto es negativo,
  convirtiendo floor en truncamiento). Confirmado: `-100*100/256`
  trunca a `-39`, no `-40` (que daría floor).
- **`FUN_080273a0` (59 bytes): suma de vectores 2D de 32 bits.**
  Recibe 3 punteros (A, B, dest) a pares de words, escribe
  `dest = A + B` componente a componente. 100% auto-contenida.

Este kit confirma que las sub-ramas de `FUN_0800d17c` implementan
algún tipo de movimiento orbital/circular en punto fijo (posición +
`radio · (sin/cos del ángulo)`, con velocidad angular acumulada —
patrón ya visto en `FUN_0800d4f0` pero aplicado con un vector de
dirección rotante en vez de uno fijo).

### `FUN_0800d4f0` — CONFIRMADO: movimiento a velocidad constante por eje (NO es el tween)

Es la función que `FUN_0800d17c` dispara cuando el bit `0x40` de
`flags` se fija al terminar un "tween" (ver sección de arriba). Hasta
ahora solo estaba stubeada. Investigada de punta a punta: **opera
sobre el MISMO array de 108 bytes/entrada en `0x03002EF8`** (mismo
`r0=índice` que recibe `FUN_0800d17c`, offset `índice*0x6c` —
confirmado leyendo el literal pool real con Python), pero toca campos
DISTINTOS a los del tween — es un mecanismo separado de movimiento a
velocidad constante, con acumulador de fase de punto fijo clásico,
simétrico por eje:

| Eje | Velocidad (16b) | Acumulador de fase (16b) | Dirección con signo (16b) | Posición (32b) | Dependencia |
|---|---|---|---|---|---|
| X | `+0x64` | `+0x60` | `+0x68` | `+0x1c` | `FUN_0802725c` |
| Y | `+0x66` | `+0x62` | `+0x6a` | `+0x20` | `FUN_08027218` |

Para cada eje, si el campo de velocidad es `0`, no hace nada. Si no:

1. `fase += velocidad` (16 bits, el resultado se guarda truncado a 16
   bits de vuelta en el acumulador — overflow real de hardware, se
   confirmó con test que el truncamiento ocurre ANTES de extraer el
   paso, no después).
2. `paso = (fase_truncada >> 8) & 0xFF` — el BYTE ALTO del
   acumulador, SIN signo (0-255) — la cantidad de "pasos enteros"
   acumulados desde la última vez (permite velocidades fraccionarias
   de menos de 1 unidad por frame, típico de animación de punto fijo
   8.8).
3. Llama a `FUN_0802725c`/`FUN_08027218` (sin investigar) con
   `r0=paso` — el caller asume que el registro `r0` sobrevive intacto
   a la llamada (nunca vuelve a leer `paso` de memoria), así que
   cualquier investigación futura de esas dos funciones debe
   confirmar que no clobberean `r0`.
4. `posición += paso * dirección` — la dirección (con signo) es lo
   que le da sentido/magnitud al movimiento; el `paso` extraído en el
   punto 2 es siempre positivo o cero.

Ambos ejes son completamente independientes entre sí (probado con los
4 combos: ninguno activo, solo X, solo Y, ambos a la vez) y
comparten los mismos campos de posición (`+0x1c`/`+0x20`) que ya usa
el tween — compatible con una animación secundaria (órbita/wobble)
que arranca justo cuando el tween llega a destino.

## Las 6 funciones mal delimitadas — bitstream reader multi-entrada (RESUELTO)

`symbols/lift_status.csv` marcaba 6 direcciones como `limites_mal_puestos`:
`0x08000334`/`0x080003ac`/`0x080003c8` en ROM y sus 3 copias idénticas en
IWRAM (`0x030033b8`/`0x03003430`/`0x0300344c` — mismo offset relativo entre
sí, confirma que es una copia directa, consistente con "código copiado a
IWRAM en runtime"). Investigado a fondo con
`tools/analysis/ghidra_scripts/ExportRawRange.java` (desensamblado crudo por
rango de direcciones).

**Es una rutina de lectura de bitstream MSB-primero con múltiples puntos de
entrada y una "cola" compartida** — el patrón clásico de un decodificador
hecho a mano en ensamblador para ahorrar tamaño: extrae bits de a uno con el
truco `adds r8,r8,r8` / `ldreq r8,[r0],#4` / `adceqs r8,r8,r8` (desplaza; si
el registro llega a cero recarga 32 bits nuevos desde `[r0]` con
auto-incremento; sigue desplazando con acarreo — el acarreo final es el bit
extraído), y salta condicionalmente hacia código que pertenece a otras 2
funciones YA bien delimitadas (`FUN_080003e0`, 32 bytes; `FUN_080003a0`, 12
bytes) — es decir, los cuerpos reales de `FUN_08000334`/`FUN_080003ac`/
`FUN_080003c8` se SOLAPAN con `FUN_080003e0`.

**Decodificado por completo, instrucción por instrucción (confirmado con
tests reales, no solo leído):** es un decodificador de prefijo tipo
Elias-gamma. `FUN_08000334` (entrada principal) lee hasta 7 bits de un
prefijo unario (cuenta "1"s seguidos antes de un "0"); si encuentra el "0"
en el bit `j+1` (`j`=0..6), salta a la cola compartida (dentro del cuerpo de
`FUN_080003e0`) que lee `j` bits más, uno por uno, acumulándolos en `r5` con
`adc r5,r5,r5` — el valor final es `(1<<j)|bits_extra`, el patrón
Elias-gamma clásico. Si los 7 bits son todos "1" (nunca aparece el "0"),
salta en cambio a `FUN_080003ac`, que lee los 7 bits restantes DE GOLPE
directo del buffer (sin bit a bit) y los combina con `or r5,r3,r5,lsl r9`.
`FUN_080003c8` es casi idéntica a `FUN_080003ac` pero SOBREESCRIBE `r5` en
vez de combinarlo con OR (variante de "lectura cruda" sin acumular sobre un
valor previo). Ambas tienen además un camino de "fallback" real (`beq` hacia
la cola compartida) para cuando el buffer no alcanza para los bits pedidos
de una sola vez — ese camino SÍ puede disparar una recarga real de memoria,
probado explícitamente en los tests.

**Confirmado que ninguna de las 384 funciones "normales" lifteadas llama a
ninguna de estas 6 direcciones** — código de biblioteca (probablemente
descompresión del AGB SDK) enlazado pero no referenciado por el grafo de
llamadas conocido hasta ahora.

**El fix real: P-code por RANGO de direcciones en vez de por `Function` de
Ghidra.** Se probó empíricamente extender el cuerpo de la función en Ghidra
para cubrir el rango compartido — Ghidra lo rechaza con
`OverlappingFunctionException` (confirmado con un script de un solo uso).
Eso descartó un simple cambio de tamaño en `symbols/functions.csv` (el
exportador de P-code pedía `Function.getBody()`, que no puede solaparse con
otra función). Implementado:
`tools/lifter/ghidra_scripts/ExportPcodeRange.java` (mismo formato de salida
que `ExportPcode.java`, pero pide instrucciones por `AddressSet` en vez de
por `Function` — nunca crea ni modifica ningún objeto `Function`, así que
el solape deja de ser un problema). `tools/lifter/lift.py` ahora acepta
`--range-end <dirección>` para liftear así cualquier función puntual, y
`tools/lifter/lift_all.py` tiene una tabla `RANGE_OVERRIDES` con las 6
direcciones (y su rango real, calculado leyendo el desensamblado exacto:
las 3 de ROM terminan en `0x080003fc` — el `bx lr` real de `FUN_080003e0`,
NO `0x08000400`, que ya es el principio de OTRA rutina sin catalogar
todavía; las 3 de IWRAM en `0x03003480`, el mismo offset relativo) para que
el barrido masivo también las resuelva así. `symbols/functions.csv` NO se
tocó — los overrides de rango son un detalle del lifter, no de Ghidra.

**390/390 funciones (100%) traducen a C sin error — cumple el criterio de
salida de la Fase 3 del CLAUDE.md.** 6 tests reales nuevos (uno por
dirección) verifican las 3 funciones de ROM en sus caminos reales (prefijo
vacío, prefijo con bits extra, prefijo saturado + lectura de golpe, y el
fallback con recarga real de memoria) y confirman que las 3 copias de IWRAM
se comportan idéntico. Detalle completo del fix en `docs/DECISIONS.md`
(2026-10-19, actualizado).

## Pendiente para Fase 1

- ~~Motor de sonido: marca exacta~~ **RESUELTO — Sappy/M4A (MP2K)**, ver
  "Marca del motor" arriba.
- ~~Compilador original~~ **RESUELTO — GCC/devkitARM para el código del
  juego, ARM-ADS/RVCT para la librería Sappy/M4A enlazada**, ver
  "Compilador original" arriba.
- ~~Handlers de `Timer0`, `Timer3|Serial`, `VCount` y `HBlank` de la tabla
  de interrupciones~~ **RESUELTO.** Los 13 slots de `0x03004290` se
  re-volcaron de una traza fresca y se cruzaron contra el bit de IE/IF
  que cada handler candidato escribe (doble evidencia, ver "Código
  copiado a IWRAM" arriba): `VBlank`=`FUN_0801f680`,
  `VCount`=`FUN_0801fa28` (ya probada), `Timer1`=`FUN_03000004`,
  `HBlank`=`FUN_0801f9f0`, `Timer0`=`FUN_0801fa60`,
  `Timer3|Serial`=`FUN_0801fa88`, y los 7 slots restantes
  (`Timer2`/`DMA0-3`/`Keypad`+1) comparten un handler genérico de 2 bytes
  (`FUN_0801fab0`, literalmente `bx lr`) para tipos de IRQ sin uso en
  este juego.
- Seguir ampliando `symbols/functions.csv` con más capturas de memoria en
  otros puntos del juego (Create-a-Sim, Load-a-Sim).

# Fase 4 — Runtime

## Bus de memoria (primer subsistema)

Implementado en `src/runtime/bus.c` (`bus_init`/`bus_shutdown` nuevos en
`bus.h`). Mapa de direcciones y espejados según GBATEK ("Memory Map" /
"Memory Mirrors"), ya resumido en el CLAUDE.md:

| Región | Base | Tamaño real | Espejado |
|---|---|---|---|
| BIOS | `0x00000000` | 16 KB | — (en cero, solo lectura, dump real no se commitea) |
| EWRAM | `0x02000000` | 256 KB | cada 256 KB hasta `0x02FFFFFF` |
| IWRAM | `0x03000000` | 32 KB | cada 32 KB hasta `0x03FFFFFF` |
| I/O | `0x04000000` | 1 KB (`0x400`) | sin espejado; `0x04000400+` no mapeado |
| Paleta BG/OBJ | `0x05000000` | 1 KB | cada 1 KB hasta `0x05FFFFFF` |
| VRAM | `0x06000000` | 96 KB | cada 128 KB, con pliegue (ver abajo) |
| OAM | `0x07000000` | 1 KB | cada 1 KB hasta `0x07FFFFFF` |
| ROM | `0x08000000`/`0x0A000000`/`0x0C000000` | hasta 32 MB por ventana | las 3 ventanas de wait-state apuntan al mismo contenido real |
| SRAM/guardado | `0x0E000000` | hasta 64 KB | — (reservado, sin comportamiento real todavía) |

**Pliegue de VRAM:** 96 KB no es potencia de 2, así que dentro de cada
espejo de 128 KB los últimos 32 KB (`offset 0x18000-0x1FFFF`) no siguen
creciendo — repiten los últimos 32 KB REALES (`offset 0x10000-0x17FFF`).
Confirmado con test (`tests/runtime/test_bus.c`).

**3 cosas deferidas a propósito** (cada una con su paso correspondiente
más adelante en el orden de la Fase 4, ver `docs/DECISIONS.md`
2026-10-19 para el detalle completo):

1. **BIOS**: en cero, de solo lectura. Las SWI se resuelven con HLE
   cuando llegue el paso "BIOS (SWI)".
2. **SRAM/EEPROM**: este juego usa EEPROM (confirmado en Fase 0/1), no
   SRAM plana — protocolo serie real pendiente del paso "guardado". Por
   ahora lee 0 e ignora escrituras.
3. **Rotación de lecturas no alineadas** (quirk real del ARM7TDMI): no
   implementada — ninguna de las ~390 funciones lifteadas depende de
   esto todavía.

`tests/runtime/mem_test_double.c` (el doble simplificado que usan los
~120 tests de funciones lifteadas de la Fase 3) NO se tocó ni se
reemplazó por el bus real — son cosas deliberadamente distintas (el
doble aborta ante direcciones no soportadas, para encontrar bugs de
direccionamiento rápido en esos tests; el bus real nunca aborta, un
juego recompilado tiene que poder seguir corriendo). Migrarlos es una
tarea aparte, no decidida todavía.

## Controlador de IRQ (segundo subsistema)

Implementado en `src/runtime/irq.c`/`irq.h`. Registros reales (GBATEK
"Interrupt Control"): `IE` (`0x04000200`, habilitador por tipo), `IF`
(`0x04000202`, pendientes — **escribir un 1 en un bit lo LIMPIA**, no lo
pone en 1, implementado en `src/runtime/bus.c`), `IME` (`0x04000208`,
habilitador maestro). Bits de IE/IF en el mismo orden que la tabla de 13
sub-handlers ya identificada en Fase 1/3.

**API:**
- `irq_raise(mask)`: marca bits de IF como pendientes. Usa
  `bus_raise_if()` (función nueva en el bus, NO `mem_write16`) porque un
  periférico levantando su propio bit es un mecanismo distinto de una
  escritura de la CPU — ver `docs/DECISIONS.md` (2026-10-19) para el bug
  real que esto evitó.
- `irq_pending()`: `IME && (IE & IF) != 0`.
- `irq_service(cpu)`: si hay algo pendiente, llama directo a
  `func_03001ba0` (`_user_irq_handler`, ya lifteada y probada en Fase 3)
  — ESA función ya decide la prioridad entre los 13 tipos, indexa la
  tabla real de sub-handlers, y hace el ack de IF; no se reimplementa
  nada de esa lógica en `irq.c`.

**Hallazgo real confirmado en Fase 5 (2026-10-20), leyendo los bytes
reales de la ROM — no es un bug de este runtime:** `_user_irq_handler`
tiene un literal pool propio en IWRAM `0x03001ce0` (dentro del blob que
la copia DMA3 real puebla, ver "Código copiado a IWRAM" más abajo) que
vale **`0x20F4`** — una máscara que el handler usa, DESPUÉS de servir
CUALQUIER tipo de interrupción, para reescribir `IE` como
`mascara & (IE_original & ~bit_recien_servido)`. `0x20F4` solo cubre
`VCount`/`Timer1`/`Timer2`/`Timer3`/`Serial`/`GamePak` — **no incluye
`VBlank`, `HBlank`, `Timer0` ni `DMA0-3`/`Keypad`**. Efecto real: apenas
se sirve, por ejemplo, un `VBlank` real, `IE` queda en `0` para ese bit
(y para cualquier otro que no esté en la máscara), no solo acked en
`IF`. Un juego real que dependa de que `VBlank` siga disparando IRQ
frame tras frame necesariamente tiene que volver a escribir `IE` en
algún punto de su propio código entre un frame y el siguiente (no se
investigó todavía DÓNDE — candidato para cuando se investigue
`FUN_0801f680`, el handler real de VBlank, hoy deferido). Confirmado
desde `tests/runtime/test_bios.c` (la escena de `VBlankIntrWait`, ver
"Scheduler" más abajo): una segunda llamada sin re-armar `IE` a mano
simplemente no vuelve a despachar nada — comportamiento real, no un
timeout ni un error.

**No hace falta simular el banco de registros IRQ del ARM7TDMI** (modo de
CPU, `spsr_irq`, etc.): en hardware real, la BIOS (HLE pendiente, no
shippeada) hace ese trabajo en su propio vector de excepción y después
llama a `_user_irq_handler` como una subrutina NORMAL (`mov lr,pc; bx r0`
desde modo System, convención estándar del AGB SDK) — por eso
`_user_irq_handler` termina con un `bx lr` común, no con una instrucción
de retorno de excepción. `irq_service()` llamándola directo con el `cpu`
actual es fiel a esa convención.

**Test real** (`tests/runtime/test_irq.c`): ejercita la cadena COMPLETA
por el bus real — `irq_raise(VCOUNT)` → `irq_pending()` → `irq_service()`
→ `func_03001ba0` → `dispatch_call()` real → `func_0801fa28` (VCount, ya
confirmada) → ack real de IF. Mismo escenario que
`tests/runtime/test_func_03001ba0.c` (Fase 3), pero ahora de punta a
punta con el bus real, no el doble de prueba.

**`FUN_0801f680` (el handler REAL de VBlank, 454 bytes — corregido
2026-10-21, ver más abajo; antes registrada con 342): investigado
pero DEFERIDO — resultó mucho más grande y complejo de lo esperado.**
No es un simple handler de hardware: gestiona contadores/timers de hasta
2 "sims" (offsets `+0x1c`/`+0x2c` de un struct, comparados contra el
límite `0x3b`), un flag de efectos (`OR 0x40` sobre un byte en `+6`),
llama a **8 subsistemas sin investigar** (`FUN_0800a788`, `FUN_0800d3b0`,
`FUN_080117e4`, `FUN_08011834`, `FUN_08046f84`, `FUN_080486b8`,
`FUN_0804c874`, más el trampolín `FUN_0804ccf0`), y termina escribiendo
un par de registros de 16 bits cuyo significado depende de constantes de
ROM sin decodificar todavía. Es claramente lógica de **juego** (gestión
de simulación), no infraestructura de **hardware** — encaja mejor como
tarea futura (posiblemente junto al paso "PPU", ya que varias de sus
dependencias tocan registros de video) que como parte del controlador de
IRQ en sí. El camino de prueba de este subsistema usa VCount (ya
confirmada de punta a punta) como vehículo — mismo criterio que otras
funciones grandes deferidas en Fase 3 (`FUN_0801f168`, `FUN_0800d17c`):
no se fuerza un test de menor confianza, se documenta el hallazgo y se
sigue.

**Bug real de límite de función encontrado y corregido (2026-10-21,
Fase 5, ver docs/DECISIONS.md para el detalle completo de la
investigación):** el tamaño registrado desde esta misma entrada (342
bytes) estaba MAL — la función real termina 112 bytes más adelante
(454 bytes totales, `0x0801f680`-`0x0801f846`, epílogo real `pop {r4};
pop {r0}; bx r0`). Los 112 bytes faltantes habían quedado identificados
erróneamente como DOS funciones espurias separadas
(`FUN_0801f7d6`/82 bytes, `FUN_0801f828`/30 bytes) desde el análisis
automático original — nunca llamadas por ningún otro código real (no
son más que la cola de ESTA MISMA función), eliminadas de
`symbols/functions.csv` y absorbidas en los 454 bytes reales de
`FUN_0801f680`. **Esto causaba un bug real en el runtime:** el C
generado para la función (cortado a los 342 bytes viejos) terminaba a
mitad de camino, SIN epílogo — nunca restauraba `sp`/`r4` ni hacía el
`bx r0` final — dejando `cpu->sp` con una deuda real de 8 bytes al
volver a `_user_irq_handler`, que corrompía silenciosamente el valor
"guardado" de `IE` que esa función restaura al final de su propio
despacho. Esto explicaba el cuelgue real de `test_boot` encontrado al
modelar ciclos de CPU esa misma sesión (ver docs/DECISIONS.md): no era
el modelo de ciclos, era este límite de función mal puesto, presente
desde mucho antes pero nunca ejercitado por ningún test hasta que
`test_boot` llegó por primera vez tan profundo en la cadena real de
`_user_irq_handler` → `FUN_0801f680`.

**Deferido a propósito, con su paso correspondiente más adelante:**
- Disparo automático y periódico de VBlank/HBlank/VCount-match atado al
  timing real de scanline (~59.73 fps) — no existe ningún contador de
  ciclos/scanlines todavía; es trabajo del paso "PPU" (el que realmente
  necesita ese contador para dibujar). `irq_raise()` es la primitiva que
  ese contador va a llamar cuando exista.
- `DISPSTAT` (`0x04000004`, banderas de VBlank/HBlank/VCount-match +
  habilitadores de IRQ por tipo) — sus banderas de estado dependen del
  mismo contador de scanline inexistente; se implementa junto con el PPU.

## Motor de DMA (tercer subsistema)

Implementado en `src/runtime/dma.c`/`dma.h`. 4 canales, direcciones
reales (GBATEK "DMA Transfer Channels"), **anclado contra datos reales
del juego ya confirmados en Fase 3** (`FUN_0803513c`/`08035164`/
`08035188`, "ClearGpuMemory" — ver "Dependencias chicas confirmadas"
más arriba): se decodificaron a mano los 3 valores de `CNT` reales
(`0x8100C000`/`0x85000100`/`0x81000200`) y los 3 dieron exactamente el
tamaño real de VRAM/OAM/Paleta (96 KB/1 KB/1 KB) con los bits de control
de fuente fija/incremento y tamaño de 16/32 bits coincidiendo con lo
documentado — triple verificación antes de escribir una sola línea del
motor.

**`bus.c` dispara el motor:** `mem_write16`/`mem_write32` llaman a
`dma_notify_cnt_write(addr)` al final de cada escritura (sin importar la
dirección — `dma.c` decide si le corresponde). Si la escritura completó
el registro `CNT` de un canal (`CNT_H` de 16 bits, o `CNT_L`+`CNT_H`
combinados de 32 bits — ambas formas existen en código real ya
confirmado: la primera en el retrigger de DMA Sound de `FUN_03000004`,
la segunda en `ClearGpuMemory`) **y** quedó habilitado **y** el modo de
inicio es **inmediato** (`00`), ejecuta la transferencia ahí mismo:
mueve `count` unidades de 16 o 32 bits de `SAD` a `DAD`, aplicando
control de dirección (incrementar/decrementar/fijo) a cada extremo por
separado, y al terminar: si el bit de *repeat* está apagado, apaga el
bit de enable (auto-clear real de hardware); si el bit de IRQ está
prendido, levanta el IRQ del canal correspondiente (`irq_raise()`).

**Quirk real implementado:** el campo de cantidad de palabras es de 14
bits para DMA0-2 (máximo `0x3FFF`, se interpreta como `0x4000` si lee
0) y de 16 bits completos para DMA3 (`0xFFFF`, `0x10000` si lee 0) —
documentado en GBATEK, no verificado de forma independiente contra este
juego para los canales 0-2 (no hay un caso confirmado todavía que use
`count=0`), pero es un hecho de hardware muy bien establecido.

**Deferido a propósito:**
- **Modos de inicio no inmediatos** (VBlank/HBlank/Especial): el canal
  queda "armado" (bit de enable prendido en el registro) pero
  `dma_notify_cnt_write()` no ejecuta nada — no existe todavía ningún
  driver de timing real (contador de scanline para VBlank/HBlank, FIFO
  de audio para Especial) que los dispare. Se agrega cuando le toque el
  turno a esos subsistemas (PPU / audio).
- **Game Pak DRQ** (bit 11, solo DMA3): no usado por este juego hasta
  donde se investigó, sin implementar.
- **"Incrementar y recargar"** (valor 3 del control de dirección de
  destino, solo tiene sentido real en modo *repeat*): tratado igual que
  incrementar simple — no hay todavía un caso de *repeat* real
  confirmado para verificar el comportamiento exacto de recarga.

**Bug de diseño evitado durante la implementación (no por un test que
fallara, por inspección antes de confiar en el código):** el auto-clear
del bit de enable al terminar una transferencia sin *repeat* NO puede
hacerse con `mem_write16`/`mem_write32` (esas funciones vuelven a llamar
a `dma_notify_cnt_write()` — habría re-entrado en la transferencia, un
bucle infinito real si el canal además tuviera, por error de
configuración, modo inmediato con *repeat* activado). Se escribe
directo el byte alto de `CNT_H` con `mem_write8` (que el bus NO conecta
al motor de DMA). Ver `docs/DECISIONS.md` (2026-10-19) para el detalle
completo, incluida la separación de `irq_service()` en un archivo aparte
que esto mismo forzó (para no arrastrar `_user_irq_handler` a cualquier
ejecutable que solo necesite el bus).

**Test real** (`tests/runtime/test_dma.c`): escenario sintético (4 words
de 32 bits, incremento en ambos extremos, con IRQ) + fuente fija (3
halfwords desde la misma dirección) + **`FUN_0803513c` real**
(`ClearGpuMemory` de VRAM) ejecutándose por el bus real y dejando los
96 KB de VRAM genuinamente en cero — la primera vez que una función
lifteada que dispara una transferencia real de hardware tiene un efecto
observable más allá de sus propios registros de CPU.

## Motor de timers (cuarto subsistema)

Implementado en `src/runtime/timer.c`/`timer.h`. 4 canales, direcciones
reales (GBATEK "Timer Registers") — `TM0CNT_H = 0x04000102` confirmado
contra datos reales del juego (`FUN_08049870`, 26 bytes, ver abajo).

**Hallazgo real al decodificar `FUN_08049870` (antes documentada de
forma genérica como "Configuración de Timer0"):** escribe `TM0CNT_H =
0x80` (enable + prescaler `/1`) — eso sí es configuración de TM0 — pero
el bit de IRQ que habilita en `IE` es **`0x10` (bit4 = Timer1), NO
`0x08` (bit3 = Timer0)**. Esto no es un error de la función ni del
análisis: es el patrón real de "timer de alta precisión por cascada"
usado en audio GBA — TM0 corre rápido (prescaler `/1`) como contador de
bajo orden, y cuando TM1 está en modo *count-up* (cascada), TM1 solo
se incrementa cada vez que TM0 desborda, actuando como el orden alto de
un contador de 32 bits efectivo — y es TM1 (no TM0) el que dispara el
IRQ cuando ÉL desborda, dando un tick mucho menos frecuente y útil para
el secuenciador de música. (No se investigó todavía si TM1 realmente
queda en modo cascada en otro lugar del código — ese detalle completo
del driver de audio queda para cuando le toque el turno a ese
subsistema; lo que importa para ESTA tarea es que el layout de bits de
`IE`/`TM0CNT_H` que ya se usaba en `irq.h` es correcto, confirmado
contra datos reales.)

**Modelo del motor** (estado interno en `timer.c`, no solo registros):
cada canal mantiene `reload` (el valor "latcheado" al escribir
`CNT_L`), `counter` (el valor en vivo, reflejado en el registro visible
vía `mem_write8` directo — nunca vía `mem_write16`/`32`, mismo motivo
que el auto-clear de DMA: evitar re-entrar al motor) y `subticks` (el
acumulador fraccionario del prescaler, para que llamadas sucesivas con
cantidades de ciclos que no son múltiplos exactos del prescaler no
pierdan ni inventen ticks).

- **Escribir `CNT_L`:** siempre actualiza `reload`. Si el canal NO está
  corriendo, también refleja el valor en el contador visible (así se ve
  en hardware real antes de arrancar); si YA está corriendo, la
  escritura no toca el contador en vivo — documentado en GBATEK.
- **Escribir `CNT_H` con transición 0→1 del bit de enable:** recarga el
  contador desde `reload` y reinicia el acumulador de prescaler —
  arranque real de hardware.
- **`timer_step(cycles)`:** avanza los canales habilitados que NO están
  en modo cascada consumiendo `cycles` a través de su propio prescaler
  (`/1`, `/64`, `/256`, `/1024`); los canales 1-3 en modo cascada
  (*count-up*, bit2 de `CNT_H`) NO consumen ciclos propios — solo
  avanzan cuando el canal anterior desborda (recursivo: un desborde
  puede encadenar varios canales si todos tienen cascada activa).
- **Desborde:** recarga desde `reload`, levanta IRQ si el bit
  correspondiente está prendido, y cascada al canal siguiente si
  corresponde.

**Nada dispara `timer_step()` todavía de forma automática** — no existe
ningún main loop que cuente ciclos de ejecución real (eso es trabajo de
la Fase 5). Es la primitiva que ese loop va a llamar; por ahora los
tests la ejercitan de forma sintética, igual que `irq_raise()`/
`dma_notify_cnt_write()` en los subsistemas anteriores.

**Bug real de TEST (no del motor) encontrado y corregido:** el primer
intento de `tests/runtime/test_timer.c` dejó estado (`reload`) de un
escenario filtrarse al siguiente porque el helper de reset solo apagaba
`CNT_H`, no limpiaba `CNT_L` — ver `docs/DECISIONS.md` (2026-10-19) para
el detalle completo (incluye el motivo exacto de cada uno de los 2
asserts que fallaron).

**Test real** (`tests/runtime/test_timer.c`): desborde+recarga+IRQ,
prescaler fraccionado entre llamadas, cascada TM0→TM1, y `FUN_08049870`
real arrancando TM0 por el bus real (confirmando que el motor recarga
el contador de verdad al ver la transición de enable).

## HLE de BIOS (quinto subsistema)

Implementado en `src/runtime/bios.c`/`bios.h` + soporte nuevo en el
lifter (`tools/lifter/codegen.py`) para traducir instrucciones `swi`
reales (antes se ignoraban todas, sin distinguir si eran reales o solo
el pseudo-op informativo de cambio de modo ARM/Thumb — ver más abajo).

**Primer intento de inventario, incompleto a propósito de un bug en la
herramienta misma:** `tools/analysis/ghidra_scripts/FindSwiCalls.java`
(nuevo) solo buscaba el mnemónico `swi` (como Ghidra llama a la
instrucción en modo ARM) y encontró 2 sitios, ambos `swi 0x06` (Div)
dentro del mixer Sappy/M4A `FUN_03000c48` (sin liftear, paso "audio").
**Corregido para buscar también `svc`** (como Ghidra llama a la MISMA
instrucción en modo Thumb) — el inventario real es **11 sitios**:

| Dirección | SWI | Función (GBATEK) | Función que la contiene |
|---|---|---|---|
| `0x03000d70`/`0x03000efc` | `0x06` | Div | `FUN_03000c48` (Sappy/M4A, sin liftear) |
| `0x08049afa` | `0x06` | Div | `FUN_08049adc` |
| `0x0804be06` | `0x06` | Div | *(sin catalogar todavía)* |
| `0x0804c8c0` | `0x0C` | CpuFastSet | `FUN_0804c8c0` |
| `0x0804c8c4` | `0x0B` | CpuSet | `FUN_0804c8c4` |
| `0x0804c8c8` | `0x06` | Div | `FUN_0804c8c8` |
| `0x0804c8d8` | `0x12` | LZ77UnCompVram | `FUN_0804c8d8` |
| `0x0804c8e0` | `0x0F` | ObjAffineSet | `FUN_0804c8e0` |
| `0x0804c8e4` | `0x15` | RLUnCompVram | `FUN_0804c8e4` |
| `0x0804c8ee` | `0x05` | VBlankIntrWait | `FUN_0804c8ec` (empieza en `0x0804c8ec`, 6 bytes: `mov r2,#0; svc 0x05; bx lr`) |

**Las 7 últimas forman un cluster de wrappers triviales** en
`0x0804c8c0`-`0x0804c8f0` (4-6 bytes cada uno: `svc N; bx lr`) — una
"biblioteca" de llamadas a BIOS que el compilador generó una vez y
varias partes del juego reusan.

### Hallazgo real importante: `FUN_0804c8c4`/`FUN_0804c8ec` NO eran no-ops

**Corrección de Fase 3:** `FUN_0804c8c4` y `FUN_0804c8ec` se habían
documentado como "no-ops reales" (ver `docs/DECISIONS.md` de Fase 3).
Eso era un efecto secundario de un bug del lifter (CALLOTHER se
ignoraba SIEMPRE, sin distinguir el userop) — bajo ese lifter, la
instrucción `svc` real se descartaba en silencio y la función *se
comportaba* como no-op, pero el hardware real llama de verdad a la
BIOS. `FUN_0804c8c4` es `svc 0x0B` (**CpuSet**, copia/relleno de
memoria real) y `FUN_0804c8ec` es `svc 0x05` (**VBlankIntrWait**, el
`main` real del juego lo llama sin condición en cada vuelta del bucle
principal — confirma que el juego espera al VBlank cada frame, como
cualquier juego de GBA real).

**3 tests de Fase 3 que linkeaban `FUN_0804c8c4` como implementación
real (no stubeada) tenían que corregirse** porque asumían "sin efecto":
`test_func_08047724`, `test_func_08016a48`, `test_func_08039e78`.
Decodificados los argumentos reales del literal pool, los 3 disparan
copias `CpuSet` genuinas de ROM a IWRAM (200, 528+848, y 336+228 bytes
respectivamente) — los tests ahora verifican el contenido real
copiado, no solo que no pasó nada. Ninguno de los 3 tocaba en realidad
`SOUNDCNT_X`/`DMA3SAD`/`BG3PB`/`REG_BLDY` (coincidencias numéricas del
*control word* de `CpuSet` con esas direcciones de registro, de la
época en que un script de triage por I/O las etiquetó así — ver
`docs/DECISIONS.md`).

### Bug real del lifter encontrado y corregido: ancho del campo de SWI

El campo "comentario" de la instrucción `swi`/`svc` tiene un ancho
**distinto** según el modo, confirmado con un caso real de cada uno:
- **ARM** (instrucción de 4 bytes): campo de 24 bits, el número de SWI
  vive en el byte alto (bits 16-23) — `swi 0x06` codifica como
  `CONST:0x60000` en el p-code, hace falta `>>16`.
- **Thumb** (instrucción de 2 bytes): campo de 8 bits completo, YA es
  el número directo, sin desplazar — `svc 0x0b` codifica como
  `CONST:0xb`.

El primer intento aplicó `>>16` siempre (asumiendo ARM), lo que le daba
**SWI 0 (SoftReset) en vez de 11 (CpuSet)** a todas las Thumb — se
encontró al re-liftear el barrido completo y ver `bios_swi(cpu,
(uint32_t)(UINT32_C(0xb) >> 16))` en el `.c` generado de
`FUN_0804c8c4`, ANTES de que llegara a ejecutarse mal en ningún test.
Corregido en `codegen.py` usando el largo real de la instrucción
(`insn.length`, ya disponible) para decidir si desplazar o no.

### Qué tiene HLE y qué queda deferido

**Implementadas** (`src/runtime/bios.c`), deterministas y sin
dependencia de ningún loop de ejecución real:
- `swi 0x06` **Div**: `r0=dividendo,r1=divisor` → `r0=cociente`
  (trunca hacia cero), `r1=resto`, `r3=|cociente|`. División por cero:
  la BIOS real **se cuelga** (bug documentado de hardware) — NO se
  reproduce ese cuelgue (ningún llamador real existe todavía que lo
  necesite), se devuelve un resultado seguro y definido.
- `swi 0x0B` **CpuSet** / `swi 0x0C` **CpuFastSet**: copia o relleno
  ("fuente fija") de memoria, 16 o 32 bits. `CpuFastSet` siempre 32
  bits y trunca la cantidad a múltiplo de 8 (el resto NO se copia,
  documentado en GBATEK) — mismo tipo de operación que el motor de
  DMA, pero disparada por software en vez de hardware.

**Deferidas a propósito, documentadas en `docs/DECISIONS.md`
(2026-10-19):**
- `swi 0x05` **VBlankIntrWait** (y la familia Halt/Stop/IntrWait,
  `0x02`-`0x04`): necesitan "esperar" de verdad hasta el próximo IRQ —
  no existe ningún loop de ejecución real todavía (Fase 5).
- `swi 0x0F` **ObjAffineSet**: necesita la tabla de seno real de la
  BIOS (no se shippea); una aproximación con `math.h` no sería fiel al
  hardware sin poder verificarla.
- `swi 0x12`/`0x15` **LZ77UnCompVram**/**RLUnCompVram**: algoritmos de
  descompresión reales, sin ningún llamador confirmado más allá del
  wrapper trivial.
- Cualquier otro número: `bios_swi()` aborta con un mensaje claro
  (mismo criterio que `dispatch_call()` para direcciones no resueltas).

**Test real** (`tests/runtime/test_bios.c`): Div (5 casos incluida
división por cero), CpuSet (copia 32 bits + modo fuente fija 16 bits),
CpuFastSet (incluido el truncamiento real a múltiplo de 8).

**126/126 tests en total** (incluidos los 3 de Fase 3 corregidos).

## Timing real de la PPU (sexto subsistema, primer corte)

Implementado en `src/runtime/ppu.c`/`ppu.h`. "PPU" es, de lejos, el
subsistema más grande del orden sugerido — este primer corte es SOLO
el contador real de scanline/dot (`VCOUNT`/`DISPSTAT`) y el disparo de
VBlank/HBlank/VCount-match. La renderización real de píxeles (fondos,
sprites, ventanas, blend, compositado) queda deliberadamente para
sesiones futuras — ver `docs/DECISIONS.md` (2026-10-19) para la
justificación completa del recorte.

**Timing real (GBATEK):** 4 ciclos de CPU por dot, 308 dots/línea (240
visibles + 68 de HBlank) = 1232 ciclos/línea; 228 líneas/frame (160
visibles + 68 de VBlank) = 280896 ciclos/frame ≈ 59.73 Hz. **Quirk real
implementado:** la bandera de VBlank (`DISPSTAT` bit0) está prendida en
las líneas 160-226, pero NO en la 227 (la última línea del frame no
cuenta como VBlank en hardware real) — confirmado con test, no es un
detalle inventado.

`ppu_step(cycles)` avanza el timing cruzando tantos límites de
HBlank/línea/VBlank como corresponda en un solo llamado (no asume que
`cycles` cabe en una línea) — nada la dispara todavía de forma
automática, mismo patrón que `timer_step()`: no existe ningún main loop
que cuente ciclos reales de ejecución (Fase 5).

**Cierra dos cosas que quedaron deferidas en pasos anteriores de esta
misma fase, sin trabajo extra:**
- **IRQ real de VBlank/HBlank/VCount-match**, antes solo disparable a
  mano con `irq_raise()`.
- **Modos de inicio VBlank/HBlank del motor de DMA**: `dma_trigger_timing()`
  (nueva en `dma.c`) reusa el `run_transfer()` interno que ya existía
  para el modo inmediato — un canal armado en modo VBlank/HBlank ahora
  se dispara de verdad al entrar al evento correspondiente, con *repeat*
  real (sigue disparándose cada ocurrencia hasta que se desactive a
  mano) o auto-clear si no tiene *repeat*, igual que el modo inmediato.

**Bug real de diseño encontrado por el primer test:** `advance_line()`
calculaba la línea nueva como `ppu_current_line() + 1`, pero
`ppu_step()` ya actualiza el contador interno de ciclos a la línea
siguiente ANTES de llamar a `advance_line()` — sumar 1 de más
duplicaba el avance para toda decisión de VBlank/VCount-match (quedaban
una línea adelantadas respecto de lo que `ppu_current_line()` reportaba
de verdad). Corregido eliminando el `+1`. Detalle completo, incluido
por qué el síntoma fue sutil (algunos asserts pasaban por casualidad),
en `docs/DECISIONS.md`.

**Deferido a propósito:**
- `DISPCNT` (modo de video, capas activas): no se lee ni usa todavía.
- Modo de inicio "Especial" de DMA (FIFO de audio / video capture): sin
  disparador.
- Protección de los bits de estado de `DISPSTAT` (0-2) contra una
  escritura de software que los pisara directo: sin evidencia todavía
  de que el juego lo haga mal (confirmado que `FUN_0801f8a8` hace
  read-modify-write), no se implementó.

**Test real** (`tests/runtime/test_ppu.c`): HBlank dentro de una línea,
VBlank real al entrar a la línea 160 + el quirk de la línea 227,
VCount-match, e integración real con el motor de DMA (timing HBlank con
*repeat*, disparado dos líneas seguidas).

**127/127 tests en total.**

## Renderizador de fondos en modo texto (continuación del sexto subsistema)

Implementado en `src/runtime/bg_render.c`/`bg_render.h`. **Investigar
dónde el juego configura `DISPCNT` no dio resultado concreto** (ver
`docs/DECISIONS.md` 2026-10-19 para el detalle completo de los 4
intentos: triage de literal pool, búsqueda de direcciones calculadas
por desplazamiento, escaneo de la ROM entera por el valor crudo, y
lectura parcial de `FUN_0800d3b0` — que SÍ confirma `BG0CNT`/
`BG0HOFS`/`BG0VOFS`/`BG2PA`/`BG3PA` reales pero no `DISPCNT`).
Probablemente vive en código todavía sin catalogar.

**Decisión de pivot:** implementar el renderizador como infraestructura
GENÉRICA fiel a GBATEK ("BG Control"/"BG Text Screen"), probada con
datos SINTÉTICOS — mismo criterio que `CpuSet`/`CpuFastSet` en BIOS.
Un renderizador de hardware interpreta los registros tal como estén en
el momento de dibujar, sin importar qué función los configuró.

**`bg_render_text_layer(bg_index, framebuffer)`** renderiza UNA capa de
fondo en modo texto (no afín) a un framebuffer de 240x160 en formato
nativo BGR555 — sin mezclar con otras capas/sprites, sin prioridad,
mosaico, ventanas ni blend (compositado multi-capa, tarea aparte).
Soporta:
- Los 4 tamaños reales de mapa (32x32, 64x32, 32x64, 64x64), incluida
  la selección real de bloque de pantalla por cuadrante (orden GBATEK:
  arriba-izq, arriba-der, abajo-izq, abajo-der para 64x64).
- 4bpp (16 paletas de 16 colores, banco seleccionado por la entrada del
  mapa) y 8bpp (una sola paleta de 256 colores, sin bancos).
- Flip horizontal/vertical por tile (bits 10/11 de la entrada del mapa).
- Scroll (`BGxHOFS`/`BGxVOFS`, 9 bits reales) con wraparound real
  dentro del tamaño de mapa configurado.
- Transparencia real (índice de paleta 0, en 4bpp y 8bpp) — devuelve
  `BG_PIXEL_TRANSPARENT` (`0xFFFF`), que coincide numéricamente con un
  color real válido (blanco); no es ambiguo probando una capa aislada,
  pero un futuro compositor multi-capa va a necesitar un canal de
  transparencia separado, no reusar este sentinel — limitación
  documentada a propósito.

**Deferido a propósito:** modos afines (1/2), sprites/OBJ, mosaico,
ventanas, blend, compositado de prioridad entre capas y con sprites —
cada uno es, por sí solo, un bloque de trabajo comparable al ya hecho.

**Test real** (`tests/runtime/test_bg_render.c`): tile 4bpp simple con
transparencia real, flip horizontal+vertical, tile 8bpp, scroll con
wraparound real, y los 4 tamaños de mapa con selección real de bloque
por cuadrante (incluido el 64x64 completo, los 4 bloques).

**128/128 tests en total.**

## Renderizador de sprites / OAM (continuación del sexto subsistema)

Implementado en `src/runtime/obj_render.c`/`obj_render.h`. Mismo motivo
que fondos para probar con datos sintéticos (sin llamador real
confirmado — no se encontró `DISPCNT`).

**Verificado contra documentación real antes de implementar** (no
memoria sin chequear — ver `docs/DECISIONS.md` 2026-10-19 para el
detalle de las 3 fuentes consultadas): el direccionamiento de tiles de
sprites **siempre usa "granos" de 32 bytes, incluso en 8bpp**
(`dirección = 0x06010000 + número_de_tile * 32`, nunca `*64` — al
revés que los fondos, que SÍ escalan el paso según la profundidad de
color). Un tile 8bpp (64 bytes) ocupa 2 granos, por eso el número de
tile debe ser PAR en ese modo. También se corrigió una suposición
inicial equivocada: los bits de flip horizontal/vertical de `attr1`
son **9 y 10** (no 12/13) — esos mismos 5 bits (9-13) son el índice de
grupo de parámetros afines cuando el sprite está en modo rotación/
escala. Paleta de OBJ en `0x05000200`-`0x050003FF` (mitad ALTA de
Paleta RAM), independiente de la de fondos.

**`obj_render_sprite(obj_index, framebuffer)`** renderiza UN sprite
(OAM, índice 0-127) sobre un framebuffer ya existente — los píxeles
transparentes (índice de paleta 0) NO se tocan, para poder componer
varios sprites llamando la función varias veces sin que uno le borre
lo transparente al otro. Soporta las 3 formas × 4 tamaños reales
(8x8 hasta 64x64, tabla completa de GBATEK), 4bpp/8bpp, flip H/V sobre
el sprite COMPLETO (no tile por tile), mapeo 1D y 2D de tiles
(`DISPCNT` bit6), y recorte real contra el borde de pantalla
(coordenadas X/Y de 9/8 bits con signo real, para sprites parcialmente
fuera de pantalla).

**Deferido a propósito:** sprites afines (rotación/escala), mosaico,
modo semi-transparente/ventana OBJ, compositado de prioridad entre
sprites y con fondos (mismo bloque grande que el compositado
multi-capa de fondos).

**Test real** (`tests/runtime/test_obj_render.c`): sprite simple con
transparencia real, sprite deshabilitado (no dibuja nada), flip H+V
sobre un sprite de 16x16, sprite 8bpp, recorte contra el borde con X
negativa, mapeo 1D vs 2D real (confirmando que ambos dan direcciones
DISTINTAS para el mismo tile lógico, como corresponde), y composición
de 2 sprites sin pisarse.

**129/129 tests en total.**

## Compositor multi-capa (cierra el bloque de "PPU" de esta fase)

Implementado en `src/runtime/compositor.c`/`compositor.h`. Combina los
fondos (`bg_render.c`) y los sprites (`obj_render.c`) en un único
framebuffer. **Reglas de empate verificadas contra documentación
real** (ver `docs/DECISIONS.md` 2026-10-19): a igual prioridad
numérica, **el sprite gana sobre cualquier fondo** (cita textual de
GBATEK confirmando esto, tras un primer resultado de búsqueda
ambiguo); entre fondos, **BG0 > BG1 > BG2 > BG3**; entre sprites, gana
el **índice OAM más bajo**. El color de **"backdrop"** (donde nada
cubre un píxel) es la entrada 0 de la paleta de fondos — un color real
configurable, no un valor fijo.

**Algoritmo:** de atrás (prioridad 3) hacia adelante (prioridad 0);
dentro de cada nivel, fondos en orden BG3→BG0 y después sprites en
orden de índice OAM 127→0 — un "pintor" simple de atrás hacia adelante
alcanza para cumplir las reglas de empate exactas. Reusa
`bg_render_text_layer()`/`obj_render_sprite()` SIN modificar su
comportamiento ya probado (los fondos se renderizan a un buffer
temporal y se copian al framebuffer real solo los píxeles no
transparentes; los sprites, que ya saltan los píxeles transparentes,
se llaman directo sobre el framebuffer real).

**Alcance:** modos de video 0 (BG0-3 texto) y 1 (BG0/BG1 texto, BG2
afín sin dibujar) completos. Modos 2 (ambos fondos afines) y 3-5
(bitmap) no dibujan fondo todavía — solo sprites sobre el backdrop; no
se ajustó `OBJ_VRAM_BASE` para los modos bitmap (sería `0x06014000` en
hardware real) porque esos modos tampoco tienen fondo implementado.

**Test real** (`tests/runtime/test_compositor.c`): backdrop solo,
prioridad entre 2 fondos con transparencia real dejando ver el de
atrás, empate BG vs sprite (gana el sprite), prioridad y empate entre
sprites, y BG afín (modo1) correctamente NO dibujado.

**130/130 tests en total. Con esto el bloque de "PPU" de la Fase 4
tiene sus 4 piezas centrales (timing real, fondos, sprites,
compositado) funcionando juntas** — probadas con datos sintéticos
fieles a GBATEK, sin un llamador real del juego confirmado todavía
(no se encontró dónde configura `DISPCNT`).

**Siguiente paso:** sprites afines, fondos afines (modos 1/2), modos
bitmap (3-5), mosaico, ventanas, blend — cualquiera de estos amplía el
compositor existente sin rehacerlo. Candidatas para sesión aparte, no
bloquean nada de lo de arriba: decodificar `FUN_0801f680` (el handler
real de VBlank) y sus 8 dependencias; investigar el código sin
catalogar donde probablemente vive la configuración real de `DISPCNT`
(el hueco `0x08000400`-`0x08000618`, o el SWI huérfano en
`0x0804be06`).

## Input (séptimo subsistema)

Implementado en `src/runtime/input.c`/`input.h`. Dos registros reales
(GBATEK "Keypad Input"):

- **`KEYINPUT`** (`0x04000130`, solo lectura): bit en **0 = tecla
  presionada** (al revés de lo intuitivo) — `input_set_keys()` recibe
  una máscara "humana" (bit en 1 = presionada) y la invierte antes de
  escribirla al registro, para que el resto del runtime (y cualquier
  función lifteada que lea `KEYINPUT` directo) vea el valor real de
  hardware.
- **`KEYCNT`** (`0x04000132`): selecciona qué teclas importan (bits
  0-9, mismo layout que `KEYINPUT`) y el modo de la condición de IRQ
  (bit14: 0=OR, cualquiera de las seleccionadas; 1=AND, todas a la
  vez) más el enable de IRQ (bit15). `input_check_irq()` implementa
  ambas condiciones reales y levanta `IRQ_KEYPAD` cuando corresponde.

**Deferido a propósito:** nada llama a `input_set_keys()`/
`input_check_irq()` todavía de forma automática — eso es el loop real
de lectura de input del usuario (SDL), trabajo de Fase 5.

**Test real** (`tests/runtime/test_input.c`): inversión de
`KEYINPUT`, las dos condiciones de `KEYCNT` (OR/AND), y el caso de IRQ
deshabilitado (no hace nada). **131/131 tests en total.**

## Controlador de EEPROM (octavo subsistema — "guardado")

Implementado en `src/runtime/save.c`/`save.h`. Protocolo serie real
(GBATEK "GBA Cart Backup EEPROM"), verificado contra documentación
real antes de implementar — ver `docs/DECISIONS.md` (2026-10-19) para
el detalle completo del formato bit a bit.

**Puerto real: `0x0D000000`-`0x0DFFFFFF`** (dentro de la ventana de
wait-state 2 de la ROM, que `bus.c` ya mapeaba como espejo de solo
lectura — el chequeo de EEPROM va ANTES del chequeo de ese rango en
`resolve()`). La comunicación real es serie, 1 bit por cada unidad de
16 bits transferida por DMA — nunca memoria plana.

**Corregido 2026-10-20 (Fase 5): el rango real es TODO
`0x0D000000-0x0DFFFFFF`, no solo `0x0DFFFF00-0x0DFFFFFF`.** El chip
EEPROM se conecta al bit0 del bus de datos y al bit MÁS ALTO del bus
de dirección de ROM — el decodificador no mira el resto de los bits.
GBATEK: "on carts with 16MB or smaller ROM, EEPROM can be alternately
accessed anywhere at D000000h-DFFFFFFh" (carts más grandes SÍ quedan
limitados al rango angosto `0xDFFFF00`). **Esta ROM es de exactamente
16 MB** (`rom/baserom.gba`, 16777216 bytes) — coincide exacto con el
caso documentado, y el juego usa específicamente `0x0D000000` (el
extremo angosto del rango ancho), no `0x0DFFFF00`. Encontrado durante
el primer intento real de boot: una función real (`FUN_0804ca80`,
llamada desde la cadena de inicialización de `main`) hace un sondeo
DIRECTO de "EEPROM lista" en `0x0D000000` en un loop real — con el
rango angosto viejo, ese sondeo nunca encontraba el puerto, caía al
espejo genérico de ROM, y el loop nunca terminaba (ver
`docs/DECISIONS.md` para el diagnóstico completo con `gdb`).

**Formato real de los pedidos** (confirmado contra GBATEK):
- Lectura: header `"11"` + N bits de dirección + bit de parada `"0"`
  (total 9 bits si N=6, 17 bits si N=14). La respuesta son 68 bits: 4
  de relleno + 64 de datos.
- Escritura: header `"10"` + N bits de dirección + 64 bits de datos +
  bit de parada `"0"` (total 73 bits si N=6, 81 bits si N=14).

**No se pudo confirmar si el chip real de este juego es de 512 bytes**
(direcciones de 6 bits) **o 8 KB** (14 bits) — ni por búsqueda directa
ni por el único repo de referencia encontrado (`DaBrown95/tsbodp`, un
intento de decomp asistido por IA que se auto-describe como
experimental/no confiable, así que NO se usó como fuente). **Decisión
de diseño:** el controlador es agnóstico al tamaño del chip — infiere
el ancho real de dirección (6 o 14 bits) de la cantidad real de bits
del pedido (9/17 lectura, 73/81 escritura) en vez de asumir uno de los
dos de antemano, igual que tendría que hacer hardware real/un driver
real frente a cualquiera de los dos chips.

**Test real de punta a punta** (`tests/runtime/test_save.c`, NO llama
`save_*` directo): arma el bitstream en RAM y lo manda por un canal de
DMA real apuntando al puerto fijo, dejando que `dma.c` lo detecte e
intercepte. Cubre: sondeo directo (listo=1), escritura+lectura
round-trip con direccionamiento de 6 y de 14 bits (sin pisarse entre
sí), y un pedido malformado (longitud que no coincide con ningún
tamaño de chip conocido) ignorado sin crashear. **132/132 tests en
total.**

## Motor de audio — DMA Sound (noveno y último subsistema)

Implementado en `src/runtime/audio.c`/`audio.h`. **Acotado a propósito
a los canales A y B de DMA Sound (Direct Sound)** — el pipeline real
de este juego, confirmado en Fase 1 (ver "Pipeline completo de audio
identificado" arriba: VBlank → secuenciador → mixer → Timer1 → DMA1/
DMA2 → FIFO_A/FIFO_B). Los 4 canales PSG clásicos (cuadrada×2, onda
programable, ruido) no tienen evidencia de uso en este juego —
quedan deferidos (ver `docs/DECISIONS.md`).

**Registros reales** (GBATEK "GBA Sound Channel A and B - DMA Sound"):
`SOUNDCNT_H` (`0x04000082`: volumen y selección de Timer por canal,
bits de reset de FIFO), `SOUNDCNT_X` (`0x04000084`: enable maestro,
bit7), `SOUNDBIAS` (`0x04000088`: centro de la mezcla final, reset real
= `0x200`), `FIFO_A`/`FIFO_B` (`0x040000A0`/`0x040000A4`: puertos fijos
de 4 bytes).

**FIFO circular real de 32 bytes por canal** (8 words de 32 bits,
GBATEK), consumido un byte (una "muestra actual" `int8_t`, con signo)
por desborde del Timer que `SOUNDCNT_H` tenga configurado para ese
canal (0 o 1 — nunca TM2/TM3). `timer.c` llama
`audio_on_timer_overflow()` en el desborde real de cualquiera de los 4
timers, pero el motor de audio solo actúa si `timer_index` es 0 o 1.
La mezcla final (`audio_mix_output()`) suma `SOUNDBIAS` + muestra de A
(×2 si el bit de volumen 100% está prendido, ×1 si no) + muestra de B
(mismo esquema), clampeado a 10 bits sin signo (0-0x3FF) — devuelve 0
directo si el maestro (`SOUNDCNT_X` bit7) está apagado. Mezcla mono
únicamente (ignora los bits reales de habilitar izquierda/derecha por
canal).

**Intercepción en `dma.c`**, mismo patrón que el puerto de EEPROM:
escribir al puerto fijo `FIFO_A`/`FIFO_B` nunca pasa por el bucle
genérico de copia (que pisaría el mismo destino en vez de encolar).

**Bug real de diseño encontrado y corregido ANTES de escribir el
test** (no por un test fallando, por leer GBATEK con cuidado antes de
codear): la sección "Sound DMA Transfers using Timer/FIFO" de GBATEK
dice que el pedido real de recarga (disparado cuando el FIFO queda a
la mitad o menos — `AUDIO_FIFO_REFILL_THRESHOLD`=16 bytes, exactamente
la mitad de los 32 de capacidad) **siempre mueve exactamente 4 words
(16 bytes), ignorando por completo el campo de cantidad (`CNT_L`) del
canal** — y que la **dirección fuente (`SAD`) tiene que persistir**
de un pedido de recarga al siguiente (si no, un buffer de sonido más
largo que 16 bytes nunca terminaría de reproducirse completo: cada
recarga releería siempre desde el principio). El motor genérico de
`dma.c` no persistía `SAD`/`DAD` entre disparos repetidos de ningún
canal (no hacía falta hasta ahora: los usos previos de modo repeat en
los tests de PPU usan `count=1` y el propio llamador reescribe la RAM
en el mismo lugar antes de cada disparo, nunca necesitaron que el
motor recordara nada). **Corregido, pero acotado exactamente al camino
real que lo necesita:** dentro de la intercepción de `FIFO_A`/`FIFO_B`
en `run_transfer()`, si el canal está en timing "Especial" (3, el
único usado por el disparo real de recarga vía
`dma_trigger_channel_if_matching()`), se ignora `CNT_L`, se mueven
exactamente `AUDIO_FIFO_REFILL_WORDS` (4) words, y se escribe de
vuelta en `SAD` la dirección avanzada. Fuera de timing "Especial" (ej.
un llenado inicial completo por DMA inmediata antes de arrancar el
streaming real, un patrón real de driver) se sigue respetando `CNT_L`
como cualquier transferencia normal — no se generalizó la persistencia
de `SAD`/`DAD` a TODO el motor de DMA porque no hay evidencia de que
algún otro uso real (HBlank/VBlank repeat) la necesite todavía.

**Test real de punta a punta** (`tests/runtime/test_audio.c`, nunca
llama `audio_fifo_dma_append()` directo): llena el FIFO A por DMA real
inmediato (DMA1) y lo consume byte a byte por desborde de Timer0,
verificando la mezcla final en cada paso; canal B independiente con
Timer1; el bit de reset de `SOUNDCNT_H` vacía un solo canal sin tocar
el otro; y el disparo real de recarga por Timer/FIFO con DMA1 armado
en timing "Especial" — confirma que la primera recarga trae un bloque
de 16 bytes distinto al que trae la segunda (prueba directa de que
`SAD` avanzó y no releyó el mismo bloque). **133/133 tests en total —
con esto los 9 subsistemas de la Fase 4 (Runtime) están implementados
y probados, ver `docs/PROGRESS.md`.**

**Deferido a propósito:** los 4 canales PSG clásicos; salida estéreo
real (bits de habilitar izquierda/derecha); verificación de la fórmula
exacta de mezcla contra audio real capturado (se implementó fiel a la
fórmula documentada en GBATEK, sin una referencia de audio real para
comparar todavía); qué hace hardware real si se escribe al FIFO
mientras ya está lleno (GBATEK no lo documenta — se eligió descartar
el exceso sin crashear).

## Fase 5 — Scheduler real y `VBlankIntrWait` (primera pieza)

**Decisión de arquitectura (ver `docs/DECISIONS.md` para el detalle
completo):** el código lifteado ejecuta como llamadas a C normales,
sin costo de ciclos de CPU modelado instrucción por instrucción (el
lifter nunca emitió esa información). El hardware real (PPU/timers/
DMA) solo puede avanzar en los puntos donde el juego real le cede el
control a la BIOS para esperar algo — y el ÚNICO de esos puntos con un
llamador real confirmado en esta ROM es `VBlankIntrWait` (`swi 0x05`,
único llamador real: `FUN_0804c8ec`, ver "HLE de BIOS" más arriba).
`Halt`/`Stop`/`IntrWait` genérico (`swi 0x02-0x04`) siguen sin HLE —
cero llamadores reales confirmados en toda la ROM, a diferencia de
`VBlankIntrWait`.

**`src/runtime/scheduler.c`/`scheduler.h` (nuevo):**
`scheduler_wait_vblank(cpu)` avanza `ppu_step()`+`timer_step()` una
línea (1232 ciclos) a la vez hasta el próximo cruce estructural a la
línea 160 (VBlank real), sirviendo CUALQUIER IRQ real que quede
pendiente en el camino (no solo VBlank) vía la cadena completa real
(`irq_pending()`→`irq_service()`→`_user_irq_handler`→sub-handler real).
Límite de seguridad de `PPU_LINES_PER_FRAME+16` líneas que aborta con
diagnóstico claro si nunca se alcanza (bug real del runtime, no un
timeout esperable — el cruce a línea 160 es estructural, siempre
ocurre). **A propósito NO reproduce el cuelgue real de hardware** que
pasaría si un juego llamara `VBlankIntrWait` sin haber habilitado antes
el IRQ de VBlank (`DISPSTAT` bit3 + `IE` bit0) — ese es un bug real de
juego sin llamador real en esta ROM que lo dispare, no vale la pena
reproducirlo fielmente en un recomp (ver `docs/DECISIONS.md`, mismo
criterio que la división por cero de la BIOS).

**`src/runtime/bios.c`/`bios.h`: hook registrable, no dependencia
directa.** `bios.c` NO llama a `scheduler_wait_vblank()` directo —
eso forzaría `irq_service.c` (y por lo tanto `generated/func_03001ba0.c`
+ `dispatch.c` reales) sobre los ~90 tests de funciones lifteadas que
hoy linkean `bios.c` sin necesitar nada de eso (usan
`tests/runtime/mem_test_double.c`, no el bus real). En cambio,
`bios_set_vblank_wait_hook(fn)` registra el callback; si `swi 0x05` se
ejecuta de verdad sin que nadie lo haya registrado, `bios_swi()` aborta
con un mensaje claro (mismo criterio que el resto de `bios.c`: nunca
adivinar ni fallar en silencio). Mismo patrón arquitectónico ya
establecido por la separación `irq.c`/`irq_service.c` en la Fase 4.

**Test real de punta a punta** (`tests/runtime/test_bios.c`, extendido
— ahora condicional a que existan `generated/func_03001ba0.c`/
`func_0801fa28.c`/`func_0804ccf0.c`, mismo patrón que `test_irq`): usa
el mismo truco de sustituto ya establecido en `test_irq.c` (slot de
VBlank, +0x04 en la tabla real de 13, apuntando a `FUN_0801fa28` en vez
del handler real de VBlank `FUN_0801f680`, que sigue deferido por ser
lógica de juego sin investigar). Confirma: la espera real llega a la
línea 160, el IRQ real se dispara (por `ppu.c`, no simulado a mano) y
se sirve por la cadena completa, `IF` queda ackeado de verdad, y es
repetible frame tras frame (re-armando `IE` entre llamadas — ver el
hallazgo de la máscara `0x20F4` en "Controlador de IRQ" más arriba).
También confirma el caso borde: sin el IRQ de VBlank habilitado en
`DISPSTAT`, la espera estructural llega igual a línea 160 sin colgarse,
simplemente sin servir ningún IRQ en el camino. **133/133 tests en
total** (mismo número que al cerrar la Fase 4 — este test ya existía,
se extendió en vez de agregar uno nuevo).

## Fase 5 — Tabla de dispatch autogenerada (segunda pieza)

`src/runtime/dispatch.c` (la tabla a mano de Fase 3) seguía teniendo
**una sola entrada** (`func_0801fa28`) — suficiente para los tests
puntuales de Fase 3/4, pero bloqueante para ejecutar cualquier otro
salto indirecto real. `tools/lifter/gen_dispatch_table.py` (nuevo) lee
`symbols/functions.csv`, confirma cuáles direcciones ya tienen un
`generated/func_<dirección>.c` real, y escribe
`generated/dispatch_table.c` — una implementación COMPLETA alternativa
de `dispatch_call()` (390/390 registradas en esta ROM), que CONVIVE
con `dispatch.c` sin reemplazarla (ver `docs/DECISIONS.md` para el
porqué). Nueva función `dispatch_is_registered(addr)` en la API
(`dispatch.h`) permite verificar la tabla completa sin ejecutar
ninguna de las 390 funciones con un `CpuState` arbitrario.

**Test nuevo** (`tests/runtime/test_dispatch_table.c`, condicional a
que exista `generated/dispatch_table.c`): lee `symbols/functions.csv`
en tiempo de ejecución y confirma las 390/390 direcciones registradas.
**134/134 tests en total.**

## Fase 5 — Primer intento real de boot completo (tercera pieza) —
## primer bloqueo RESUELTO

Con la tabla de dispatch completa y `VBlankIntrWait` real ya en su
lugar, `tests/runtime/test_boot.c` (nuevo, exploratorio a propósito)
intenta ejecutar `func_08000000` (entry point real) de punta a punta
con el bus/DMA/IRQ/timers/PPU/BIOS reales y las 390 funciones
lifteadas linkeadas.

**Confirma que funciona de punta a punta hasta una profundidad real
considerable** (diagnosticado con `gdb` adjunto al proceso, no un
debugger paso a paso): `func_08000000` → `func_080000c0` →
`func_080000ec` (el memcpy real ROM→IWRAM/EWRAM) → `dispatch_call` real
→ `func_08025c0c` (`main`, con sus 29 funciones reales de
inicialización, nunca individualmente investigadas hasta ahora) →
`func_08037c0c` → `func_08037f54` → `func_0803801c` → `func_0804ccb0`
→ `func_0804cc78` — todo esto corre de verdad, sin abortar.

**El bloqueo (RESUELTO, ver `docs/DECISIONS.md` 2026-10-20):**
`FUN_0804ca80` (928 líneas) no es una función misteriosa de lógica de
juego ni un bug del lifter — es un loop real, perfectamente correcto,
de **sondeo directo de "EEPROM lista"** en `0x0D000000`. Diagnosticado
instrumentando el loop con `gdb` (breakpoints por línea imprimiendo
registros reales en cada vuelta, mucho más rápido y confiable que
seguir el p-code a mano): la dirección real leída es `0x0D000000`, no
`0xD0000000` como una primera lectura apurada del código generado
sugería. Causa raíz real: **`save_is_eeprom_port()` solo reconocía el
rango angosto `0x0DFFFF00`-`0x0DFFFFFF`**, pero esta ROM (exactamente
16 MB) usa el extremo ANCHO del rango real documentado por GBATEK para
carts de 16MB o menos (`0x0D000000`-`0x0DFFFFFF` completo) — corregido
en `save.h`/`EEPROM_PORT_BASE`, ver "Controlador de EEPROM" más arriba
para el detalle completo.

**Con el fix, `test_boot` YA NO SE CUELGA.** Avanza más allá de
`FUN_0804ca80` y encuentra un bloqueo distinto, mucho más simple:
`dispatch_call` aborta con "`dirección no resuelta: 0x03000BF0`" — una
función real copiada a IWRAM (por el mismo memcpy ya confirmado, ROM
`0x08FDA478`→IWRAM `0x03000000`) que nunca apareció en
`symbols/functions.csv` (análisis estático no puede ver código
IWRAM-only, igual que pasó con `_user_irq_handler` en su momento — ver
"Fase 1" más abajo). Su dirección real en ROM es
`0x08FDA478 + 0xBF0 = 0x08FDB068`.

**`test_boot` sigue fallando** (ahora por un `abort()` limpio con
diagnóstico claro, no por timeout — igual de honesto, solo que ahora
el fallo es casi instantáneo en vez de tardar 30 segundos).

**`FUN_03000bf0` ya lifteada** (helper chico del mixer Sappy/M4A, 88
bytes, justo antes de `FUN_03000c48` — ver `docs/DECISIONS.md` para el
detalle completo, incluido un error real cometido y recuperado durante
el proceso de sembrarla en Ghidra, y un segundo bug real del lifter
encontrado y corregido de paso). Nuevo script de recuperación
`tools/analysis/ghidra_scripts/SeedAllFromCsv.java`: re-siembra TODAS
las funciones de `symbols/functions.csv` de una sola vez (idempotente)
— útil cada vez que el proyecto de Ghidra necesite reconstruirse desde
la lista curada en vez de descubrir todo de cero con auto-análisis.

**Bug real del lifter encontrado y corregido (dos veces) durante este
episodio** (ver `docs/DECISIONS.md` para el detalle completo): el
heurístico de `BRANCHIND` (cuándo un salto indirecto es un retorno
real vs. un despacho real) no distinguía bien un retorno anticipado
legítimo (función con VARIOS puntos de salida) de un despacho real a
una tabla en una función que TAMBIÉN guarda `lr` para su propio
epílogo (como `_user_irq_handler`). Corregido verificando que la
instrucción INMEDIATAMENTE ANTERIOR al `BRANCHIND` haga un `LOAD` real
desde `sp` (el `pop` real), no solo que la función guarde `lr` en
algún punto.

**El patrón se repitió mecánicamente 6 veces más** (nuevo
`tools/lifter/discover_and_lift.py` automatiza sembrar+medir+agregar+
liftear+regenerar en un solo comando, dejando la verificación con
`test_boot` como paso manual aparte): `0x08027ee0` (thunk trivial "`bx
lr`"), `0x08023f34`, `0x0800d864`/`0x0800d890` (secuenciales),
`0x0800dfcc`, `0x080240ac` — las 6 THUMB, ninguna con dependencias
nuevas. De paso, el propio flujo encontró un bug real (modo equivocado
al sembrar `0x03003370`, corregido con el nuevo
`ReseedFunctionAt.java` + acotado por rango a su vecino ARM real —
detalle completo en `docs/DECISIONS.md`).

**Segundo cluster real de "límites mal puestos" encontrado en
`0x030034b0`** (ver `docs/DECISIONS.md` para el diagnóstico completo
con `ExportRawRange.java`) — **NO resuelto todavía, a propósito, para
no apurar la investigación.** Resultó ser una rutina real de
descompresión (LZ77/RLE) con varios puntos de entrada compartidos
(`0x03003480`, `0x03003498`, `0x030034b0`, posiblemente más) que llama
repetidamente a los 3 lectores de bitstream Elias-gamma ya
identificados como "mal delimitados" en Fase 3 — confirma que esas 3
funciones son las PRIMITIVAS de bits de ESTA rutina más grande, no un
cluster aislado sin relación. Mapear todos los puntos de entrada
reales y el final verdadero de la rutina es la tarea pendiente más
inmediata de Fase 5.

**134/135 tests en total.** El resto de Fase 5 (bootear hasta el
primer frame real y comparar contra `tests/golden/boot_120.csv`) sigue
bloqueado hasta resolver este cluster de descompresión.

## 2026-10-21 — `_user_irq_handler`: tamaño real corregido (296 bytes,
## no 318) y confirmación completa del ciclo deshabilitar/servir/restaurar

El tamaño registrado desde Fase 4 (318 bytes) estaba mal: la cola real
de la función (`0x03001ca0`-`0x03001cc8`, 40 bytes) había quedado
analizada en modo THUMB cuando en realidad es ARM (ver
`docs/DECISIONS.md` 2026-10-21 para el diagnóstico completo con
`DumpDwords.java` + BizHawk real como referencia). Confirmado el ciclo
completo de la rutina maestra de IRQ: al entrar, guarda
`{r0,r1,r2,r3,lr,spsr}` en pila y pone `IME=1`/recorta `IE` (quitando
el bit que se va a servir, vía la máscara `0x20F4` ya documentada);
despacha al sub-handler real (`bx` a una dirección leída de la tabla en
`0x03004290`, con `lr` apuntando de vuelta a la propia cola de
`_user_irq_handler`, no al llamador original); al volver, cambia a modo
IRQ con interrupciones deshabilitadas (`msr cpsr_cf`), hace el pop
completo de `{r0,r1,r2,r3,lr}`, y **restaura `IE` al valor COMPLETO
que tenía al entrar** (`strh r2,[r3,#0x0]`, con `r2` el valor
recién restaurado de pila) + restaura `SPSR` (`msr spsr_cf,r0`) antes
del `bx lr` final real. Tamaño real: 296 bytes
(`03001ba0,ARM,296,_user_irq_handler` en `symbols/functions.csv`).
