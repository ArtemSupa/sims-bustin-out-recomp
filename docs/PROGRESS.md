# PROGRESS.md

Estado actual del proyecto y próximos pasos. Leer esto al empezar cada sesión.

## Fase actual: Fase 1/Fase 2 en paralelo (ninguna cerrada)

Las trazas de la Fase 2 (BizHawk) se están usando activamente para ampliar
el análisis estático de la Fase 1 (capturas de memoria real → Ghidra) —
ver "Código copiado a IWRAM" en `docs/HARDWARE.md`. Es el flujo de trabajo
que el propio CLAUDE.md anticipa ("las trazas también sirven para
descubrir funciones que el análisis estático no encontró").

### Hecho

- Repo inicializado con `git init`, `.gitignore` (ignora `rom/`, `generated/`,
  `build/`, artefactos de CMake, editores).
- Estructura de directorios creada según CLAUDE.md: `rom/`, `tools/{analysis,
  lifter,trace}`, `symbols/`, `generated/`, `src/{runtime,ppu,apu,save,
  platform}`, `tests/golden/`, `docs/`.
- `CMakeLists.txt` mínimo: C11 estándar, sin extensiones, warnings altos
  (`-Wall -Wextra` / `/W4`). Compila `src/main.c` (placeholder) a
  `sims_recomp`. Verificado con CMake 4.4.4 + Ninja 1.13.2 + GCC 16.2.0
  (MinGW-w64/UCRT64) en Windows: `cmake -S . -B build -G Ninja && cmake
  --build build` compila y el binario corre OK.
- Entorno de build instalado en esta máquina Windows vía winget + MSYS2:
  CMake, GCC (MinGW-w64 UCRT64), Ninja, GDB. Agregado `C:\msys64\ucrt64\bin`
  al PATH de usuario.
- `tools/analysis/verify_rom.py`: calcula SHA1 de `rom/baserom.gba`, parsea
  el header de GBA (título, código de juego, fabricante, versión, checksum de
  header) y compara contra el hash esperado en `docs/HARDWARE.md`.
- `docs/HARDWARE.md`, `docs/DECISIONS.md`, `docs/PROGRESS.md` creados.
- **ROM verificada.** El usuario colocó `rom/baserom.gba` (16,777,216 bytes).
  `verify_rom.py --update` registró el hash esperado en `docs/HARDWARE.md`:
  - SHA1: `fb5662172fadebf4577f6f6f163741fc041c11e6`
  - Título de header: `THE SIMS ADV` (truncado a 12 ASCII — el header de GBA
    no guarda el nombre comercial completo)
  - Código de juego: `ASIE` (A = juego genérico, SI = short code, E = región
    USA/inglés)
  - Checksum de header y byte fijo (0x96) OK.
  - Verificación posterior (sin `--update`) confirmada: detecta coincidencia
    y también detecta mismatch (se probó con una copia con 1 byte alterado).
- Bug encontrado y corregido en `verify_rom.py`: la regex que lee el hash
  esperado desde `docs/HARDWARE.md` no toleraba el `**` de negrita markdown
  antes del backtick, por lo que `--update` implícito se disparaba siempre en
  vez de solo verificar. Corregido y reverificado.

**Fase 0 cerrada.**

### Hecho (Fase 1)

- Ghidra 12.1.4 instalado en `C:\ghidra` (release oficial, SHA256
  verificado). Requiere JDK completo (no solo JRE) porque los scripts de
  análisis están en Java — confirmado `javac` disponible en esta máquina.
- `tools/analysis/scan_rom_strings.py`: busca strings conocidas en la ROM
  con contexto alrededor de cada hit. **Chip de guardado confirmado:
  EEPROM** (strings `EEPROM_V124` / `EEPROM_NOWAIT`, tags de la librería de
  backup oficial del AGB SDK). Motor de sonido y compilador: sin evidencia
  por string, quedan pendientes por patrón de código.
- `tools/analysis/run_ghidra_analysis.py` + 4 scripts Java en
  `tools/analysis/ghidra_scripts/` (`DisableAggressiveFunctionSearch`,
  `SetupGbaMemoryMap`, `SeedEntryPoint`, `ExportFunctionsCsv`): pipeline
  reproducible de un solo comando que importa la ROM, aplica el mapa de
  memoria del GBA, siembra el entry point real y exporta
  `symbols/functions.csv`. Detalle completo y la causa raíz del primer
  intento fallido (171.841 "funciones" espurias por analizadores agresivos
  interpretando datos como código) en `docs/DECISIONS.md` y
  `docs/HARDWARE.md`.
- **`symbols/functions.csv` generado: 247 funciones** (7 ARM + 240 Thumb),
  0% de tamaños Thumb imposibles (validado). Es un primer pase por
  descenso recursivo desde el entry point real — no la lista completa;
  faltan funciones alcanzadas solo por punteros/tablas en RAM, a completar
  en Fase 2 con trazas de ejecución.
- **Revisión manual del CSV (no solo estadística).** Se decompiló el
  pseudocódigo de las 247 funciones (`ExportDecompiledCode.java`, uso
  local — nunca se commitea) y se leyó una muestra. Todo coherente: el
  arranque es el *AgbMain* estándar de Nintendo (copia secciones de la ROM
  y salta a `main` vía puntero a función), hay helpers de runtime,
  recorridos de listas enlazadas, control de video. Sin señales de
  desensamblado erróneo.
- **Motor de sonido: sigue sin confirmar, ahora con motivo claro.** De las
  247 funciones, solo UNA referencia a un registro de I/O en total
  (`REG_DISPCNT`, apagar pantalla) y CERO referencias a registros de
  sonido/timers/DMA. El driver de sonido no está entre el código alcanzado
  por descenso recursivo estático — se invoca vía vectores de interrupción
  o punteros en RAM, fuera del alcance actual.
- **Compilador original: sigue sin confirmar.** El arranque es código del
  SDK de Nintendo (agnóstico al compilador). Un puñado de funciones chicas
  (~0x080003a0-0x08000420) parecen helpers de runtime para aritmética de
  64 bits con convención de registros no estándar (r8/r9), pero no alcanza
  para distinguir GCC/CodeWarrior/RVCT sin binarios de referencia.

**Fase 1: en pausa, no cerrada.** Queda pendiente ampliar
`symbols/functions.csv` más allá del descenso recursivo estático (tablas de
punteros a función, código copiado a IWRAM) y confirmar motor de sonido y
compilador — ver `docs/HARDWARE.md`. Se pasó a la Fase 2 porque las trazas
de ejecución son la vía más directa para destrabar ambos.

### Hecho (Fase 2)

- **BizHawk 2.11 instalado** (vía winget, `TASEmulators.BizHawk`) con su
  core de GBA (`mgba.dll` — el mismo mGBA que pide el CLAUDE.md). Se
  evaluaron y descartaron dos alternativas antes de elegir esta (mGBA +
  bindings de Python compilado con MinGW: tope real con `cffi`/`pycparser`
  no pudiendo parsear headers con extensiones GCC; stub de GDB de mGBA: sin
  acceso al framebuffer renderizado real y sin garantía de que la
  inyección de input sobreviva). Detalle completo en `docs/DECISIONS.md`.
- `tools/trace/record_trace.lua`: corre headless (`EmuHawk.exe
  --chromeless --lua=...`), avanza N frames con una secuencia de input
  opcional, vuelca EWRAM/IWRAM/VRAM/PALRAM/OAM crudos + un screenshot PNG
  real (240x160) por frame a un directorio de scratch temporal (nunca se
  commitea).
- `tools/trace/png_decode.py`: decodificador PNG mínimo propio (RGB8 sin
  interlace, sin dependencias externas) para poder hashear los píxeles
  reales del framebuffer.
- `tools/trace/run_trace.py`: orquesta todo — graba, calcula SHA1 por
  región y por framebuffer, escribe la traza final como CSV de hashes (chico,
  seguro de commitear) + un `.meta.json` con el SHA1 de la ROM y los
  parámetros de grabación.
- `tests/compare_trace.py`: re-graba con los mismos parámetros del
  `.meta.json` y compara contra una traza golden, reportando el primer
  frame/región donde diverge — **criterio de salida de la Fase 2 del
  CLAUDE.md**.
- **Validado:** determinismo confirmado (dos grabaciones idénticas de 30
  frames dieron CSVs byte a byte iguales) y `compare_trace.py` probado en
  ambos caminos: coincidencia exacta y divergencia inyectada a propósito
  (detecta el frame y la región exactos).
- **Primera traza golden commiteada: `tests/golden/boot_120.csv`** (120
  frames de boot, sin input).
- **Segunda traza golden: `tests/golden/main_menu_1050.csv`** (1050
  frames, con input hasta llegar al menú principal — Create-a-Sim /
  Load-a-Sim / Options / GCN Link). Secuencia de input commiteada en
  `tools/trace/inputs/to_main_menu.csv`: A en frames 40-42 (confirma
  "English" en la pantalla de selección de idioma) y Start en frames
  950-954 (pasa la pantalla de título "Press START"). Determinismo
  reverificado con `tests/compare_trace.py`.
- **Dos bugs encontrados y corregidos en el harness al grabar esta traza:**
  1. `record_trace.lua` llamaba `joypad.set(buttons, 1)` con índice de
     player — **no tiene ningún efecto** en el core GBA de BizHawk (es de
     un solo jugador). Confirmado con un diagnóstico leyendo `KEYINPUT`
     (`0x04000130`) directo de memoria: con índice de player no cambiaba
     nunca (quedaba en `0x03FF`, nada presionado); sin índice, sí
     (`0x03FE` al presionar A). Corregido a `joypad.set(buttons)`.
  2. `run_trace.py` pasaba la ruta de `--inputs` tal cual al script Lua
     sin resolver a absoluta — si se pasaba una ruta relativa (ej.
     `tools/trace/inputs/to_main_menu.csv`), Lua no la encontraba porque
     el directorio de trabajo de EmuHawk al arrancar no es la raíz del
     repo (`NLua.Exceptions.LuaScriptException: No se pudo abrir el
     archivo de inputs`). Corregido resolviendo siempre a ruta absoluta
     antes de escribir el config que lee el script Lua.

### Hecho (vuelta a Fase 1, usando la traza del menú)

- **`symbols/functions.csv`: 247 → 389 funciones.** Técnica nueva:
  `tools/analysis/ghidra_scripts/ImportIwramSnapshot.java` reemplaza el
  bloque IWRAM vacío de Ghidra por una captura real de memoria
  (`frameN_iwram.bin` de `tools/trace/run_trace.py --keep-scratch`), y
  `SeedIwramHandler.java` siembra el manejador de interrupciones leyendo
  el puntero fijo de la BIOS en IWRAM `0x03007FFC`. `run_ghidra_analysis.py`
  ahora acepta `--iwram-dump <ruta>` (opcional). Detalle completo y las
  alternativas descartadas en `docs/DECISIONS.md`.
- **Motor de sonido: mecanismo de hardware confirmado.** El manejador de
  interrupciones (`0x03001BA0`, confirmado copiado a IWRAM en runtime)
  escribe `SOUNDCNT_X` (`0x04000084`) y despacha, entre otros, al handler
  de Timer1. Un primer intento de decodificar la tabla de sub-handlers
  solo con pseudocódigo dio una función espuria (se descartó). Con dos
  scripts nuevos de uso puntual (`ExportDisassembly.java`,
  `DumpDwords.java`) se leyó el desensamblado real y se encontró la causa:
  `0x03001CE4` no es la tabla, es un literal pool con el *puntero* a la
  tabla real (`0x03004290`). El slot de Timer1 ahí apunta a `0x03000004`
  (ya conocida), cuyo desensamblado hace el clásico retrigger de
  `DMA1CNT_H`/`DMA2CNT_H` (bit15 off/on) — **confirma DMA Sound vía
  Timer1+DMA1/DMA2**, el mecanismo estándar de audio digital del GBA.
  Detalle completo en `docs/HARDWARE.md` y `docs/DECISIONS.md`.
- **Código copiado a IWRAM: confirmado**, tres casos concretos (handler de
  interrupciones, retrigger de DMA Sound, y el mixer/secuenciador — ver
  siguiente punto).
- **Pipeline de audio completo identificado.** El handler de `VBlank`
  (`0x0801F680`, uno de los 13 slots de la tabla de interrupción) llama
  condicionalmente a `FUN_03001080` (IWRAM), que a su vez llama a
  `FUN_03000c48` (IWRAM, 1048 bytes — la función de IWRAM más grande
  encontrada) con un patrón clásico de buffer circular. Arquitectura
  completa: `VBlank` → secuenciador (`FUN_03001080`) → mixer
  (`FUN_03000c48`) → buffer circular → `Timer1` re-dispara DMA1/DMA2 →
  `FIFO_A`/`FIFO_B`. Las tres funciones ya estaban en
  `symbols/functions.csv` (no hizo falta sembrar nada nuevo). Ver
  `docs/HARDWARE.md` para el detalle.

### Siguiente paso (al retomar)

1. Identificar si el motor de sonido es específicamente Sappy/M4A o un
   driver custom (no bloqueante — el mecanismo de hardware ya está
   confirmado y es suficiente para diseñar el runtime de audio en Fase 4).
2. Revisar los handlers de Timer0, VCount, HBlank y Timer3|Serial de la
   misma tabla (`0x03004290`, offsets `0x14`, `0x08`, `0x10`, `0x00`) —
   están en ROM, todavía sin revisar en detalle (`VBlank` ya sí).
3. Seguir grabando secuencias más profundas (Create-a-Sim, Load-a-Sim) y
   re-importando capturas de IWRAM/EWRAM a Ghidra para seguir ampliando
   `symbols/functions.csv`.
4. Decidir si se integra la verificación de ROM como paso previo al build
   (ej. target de CMake que invoque el script) o se deja como paso manual
   documentado — pendiente de discusión con el usuario.

## Decisiones relevantes

Ver `docs/DECISIONS.md`:
- Toolchain: GCC/MinGW-w64 + CMake + Ninja (no MSVC).
- SDL2: vía CMake `FetchContent`, diferido a la Fase 4.
- Verificación de ROM: script Python en `tools/analysis/`, no C.
- Metodología de análisis con Ghidra: analizadores agresivos de búsqueda de
  funciones desactivados + entry point sembrado manualmente (evita miles de
  falsos positivos por datos mal interpretados como código).
- Scripts que corren dentro de Ghidra headless: Java, no Python (Ghidra
  12.x no trae Jython; PyGhidra requiere configuración extra no disponible
  por defecto).
- Harness de trazas (Fase 2): BizHawk + Lua (core mGBA incluido) en vez de
  compilar mGBA standalone con bindings de Python o usar su stub de GDB.
- Ampliar la Fase 1 importando capturas reales de IWRAM (Fase 2) a Ghidra,
  en vez de intentar encontrar código copiado a IWRAM solo con análisis
  estático de la ROM (imposible: ese código no existe como tal en la ROM).
