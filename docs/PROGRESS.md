# PROGRESS.md

Estado actual del proyecto y próximos pasos. Leer esto al empezar cada sesión.

## Fase actual: Fase 1 — Análisis (en curso)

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

### Siguiente paso (al retomar)

1. Ampliar la cobertura de `symbols/functions.csv` más allá del descenso
   recursivo estático (identificar tablas de punteros a función, código
   copiado a IWRAM en runtime) — es el camino para encontrar el driver de
   sonido y tener más señal para identificar el compilador.
2. Decidir si se integra la verificación de ROM como paso previo al build
   (ej. target de CMake que invoque el script) o se deja como paso manual
   documentado — pendiente de discusión con el usuario.
3. Cuando la lista de funciones esté razonablemente estable: arrancar Fase
   2 (harness de verificación con mGBA headless y trazas golden), que
   también sirve para descubrir funciones que el análisis estático no
   encontró — probablemente la vía más directa para destrabar el motor de
   sonido.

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
