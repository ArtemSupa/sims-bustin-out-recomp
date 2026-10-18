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

## Motor de sonido

**Pendiente de identificar la marca (M4A/Sappy vs. otro), pero ya hay
evidencia directa de acceso a hardware de sonido.** No se encontraron
strings "SAPPY"/"M4A"/"MP2K" en la ROM (los hits iniciales de "M4A" eran
ruido de bytes al azar, no texto real; esa ausencia no descarta Sappy/M4A,
ese motor no suele dejar un literal reconocible).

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
sonido si usa Timer+DMA como la mayoría de los juegos de GBA), pero
decodificar esa tabla correctamente requiere leer el desensamblado real
(el pseudocódigo decompilado no alcanza: un intento de sembrar un slot
candidato dio una función espuria de 12 bytes con "Bad instruction data" y
se descartó en vez de dejarlo como si fuera válido). Queda pendiente para
una sesión futura.

Con esta técnica, `symbols/functions.csv` pasó de 247 a **389 funciones**
(16 nuevas en IWRAM, incluyendo el handler de IRQ; el resto en ROM,
alcanzadas transitivamente desde las nuevas referencias). Reproducible con
`python tools/analysis/run_ghidra_analysis.py --overwrite --iwram-dump
<ruta a un frameN_iwram.bin>` (el dump de IWRAM es derivado de la ROM y
nunca se commitea; hay que regenerarlo con `tools/trace/run_trace.py
--keep-scratch`).

## Compilador original

**Pendiente, no confirmado — con evidencia parcial.** No se encontraron
strings de banner de compilador (`CodeWarrior`, `GCC`, `Metrowerks`,
`arm-none-eabi`) — los hits de "GCC" eran coincidencias de bytes al azar en
datos binarios, no texto real.

Revisando el pseudocódigo decompilado:

- El arranque (`0x080000c0`, 44 bytes ARM) es el patrón estándar de
  *AgbMain* provisto por el SDK oficial de Nintendo: copia secciones de la
  ROM a RAM con una rutina tipo memcpy (`FUN_08000288`, redondea a múltiplos
  de 4 bytes) y salta a `main` vía un puntero a función en una tabla fija.
  Este código es **agnóstico al compilador** — viene del SDK, no del
  compilador C usado para el resto del juego — así que no sirve para
  identificarlo.
- Varias funciones chicas entre `0x080003a0` y `0x08000420` (12-32 bytes)
  tienen forma de rutinas de soporte de runtime para aritmética de
  precisión extendida (shift con propagación de carry, patrón
  `CARRY4(...)`/duplicar y acarrear bit a bit). Usan una convención de
  pasaje de parámetros **no estándar**: registros `r8`/`r9` como entrada
  implícita en vez de `r0`-`r3` (AAPCS). Esto es consistente con helpers de
  runtime optimizados a mano que algunos compiladores generan para
  operaciones de 64 bits, pero **no alcanza para distinguir** GCC vs
  CodeWarrior vs ARM RVCT sin comparar contra binarios de referencia
  conocidos, que no se tienen a mano. Queda pendiente.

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

**Confirmado, al menos el manejador de interrupciones.** Ver "Motor de
sonido" arriba para el detalle: `_user_irq_handler` en `0x03001BA0` no
existe en la ROM estática, se copia a IWRAM en el arranque. Esto es
esperable y estándar en juegos de GBA (código sensible a latencia
corriendo desde IWRAM, que es más rápida que la ROM en wait states).

La tabla de punteros a sub-handlers en `0x03001CE4` (un slot por tipo de
interrupción) es el siguiente candidato obvio a decodificar — probablemente
ahí está el mixer de sonido (timer-driven) si el motor usa DMA sound como
la mayoría de los juegos de GBA. Pendiente: requiere desensamblado real,
no alcanza con el pseudocódigo decompilado.

## Pendiente para Fase 1

- Motor de sonido: confirmar la marca (M4A/Sappy vs. custom) — ya hay
  evidencia de acceso a `SOUNDCNT_X`, falta identificar el mixer real.
- Compilador original: por patrón de código, no por string (sin evidencia
  todavía).
- Decodificar la tabla de sub-handlers de interrupción en IWRAM
  `0x03001CE4` con desensamblado real (no solo pseudocódigo).
- Seguir ampliando `symbols/functions.csv` con más capturas de memoria en
  otros puntos del juego (Create-a-Sim, Load-a-Sim).
