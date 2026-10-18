# DECISIONS.md

Registro de decisiones de arquitectura: fecha, decisión, motivo, alternativas descartadas.

## 2026-10-17 — Metodología de análisis estático con Ghidra (Fase 1)

**Decisión:** para generar `symbols/functions.csv`, se desactivan los
analizadores de Ghidra que buscan inicios de función por patrón de bytes en
todo el binario (`Function Start Search` y variantes, `Create Address
Tables`, `Non-Returning Functions - Discovered`), y en su lugar se siembra
manualmente el entry point real de la ROM (`0x08000000`, modo ARM) para que
el resto del código se descubra por descenso recursivo real (seguimiento de
`B`/`BL`/`BX` y referencias de constantes que los demás analizadores por
defecto de Ghidra sí resuelven correctamente).

**Motivo:** la primera corrida con la configuración por defecto de Ghidra
(todos los analizadores activados) generó 171.841 "funciones", de las
cuales el 80% de las reportadas en modo Thumb tenían un tamaño de cuerpo
impar — imposible, porque cada instrucción Thumb mide exactamente 2 bytes.
Esto prueba que esos analizadores interpretaron gráficos, audio, texto y
datos de nivel (que son la mayoría de los bytes de una ROM de 16MB) como si
fueran código, por buscar patrones de prólogo byte a byte en memoria sin
distinguir código real de datos. Además, el `BinaryLoader` (import de
binario crudo) no marca ningún punto de entrada por sí solo — a diferencia
de un loader de ELF/PE — así que sin sembrar el entry point manualmente el
auto-análisis no tenía ninguna semilla desde la cual arrancar y no
encontraba ninguna función.

Con esta configuración (analizadores agresivos desactivados + entry point
sembrado), el resultado fue 247 funciones (7 ARM + 240 Thumb), con 0% de
tamaños Thumb imposibles. Es mucho menos que las funciones reales del
juego, pero es una base confiable: cada entrada representa código
realmente alcanzable por flujo de control resuelto estáticamente, no una
coincidencia de bytes.

**Alternativas descartadas:**
- *Dejar los analizadores agresivos activados y filtrar el CSV después*
  (ej. descartar funciones de tamaño impar o muy chicas): tapa el síntoma
  sin corregir la causa — seguirían quedando miles de "funciones" de
  tamaño par que también son datos mal interpretados, solo que no se
  pueden detectar con un chequeo tan simple. Violaría el principio de
  "nunca hacer trampa para que algo pase" del CLAUDE.md.
- *Usar un loader/extensión de GBA de terceros para Ghidra* (ej.
  Ghidra-GBA): depende de mantener una extensión externa instalada en cada
  máquina; el mapeo de memoria y la semilla de entry point son triviales de
  reproducir con un script propio en `tools/analysis/ghidra_scripts/`, sin
  esa dependencia.

**Pendiente (no es una regresión, es inherente al método):** el descenso
recursivo desde un solo entry point no encuentra funciones alcanzadas solo
por punteros a función en RAM/tablas de datos. Se completa en la Fase 2 con
trazas de ejecución reales (ver CLAUDE.md, Fase 2 y Fase 3 sobre "saltos
indirectos").

## 2026-10-17 — Scripts de Ghidra en Java, no Python

**Decisión:** los pre/post-scripts de `tools/analysis/ghidra_scripts/` que
corren DENTRO de Ghidra headless (`SetupGbaMemoryMap`,
`DisableAggressiveFunctionSearch`, `SeedEntryPoint`, `ExportFunctionsCsv`)
están escritos en Java, no en Python como el resto de `tools/analysis/`.

**Motivo:** Ghidra 12.1.4 ya no trae Jython embebido (lo reemplazó por
PyGhidra, que requiere un entorno CPython3 + puente `jep` configurado por
separado, no disponible por defecto en `analyzeHeadless`). Un primer
intento de escribir estos scripts en Python fallo en tiempo de ejecucion
con `Ghidra was not started with PyGhidra. Python is not available`. Los
scripts Java siempre funcionan porque Ghidra los compila sobre la marcha
con el JDK del sistema (se requiere un JDK completo con `javac`, no solo un
JRE).

**Alternativas descartadas:**
- *Configurar PyGhidra* (instalar el paquete `pyghidra` + `jep` compatible
  con esta build exacta de Ghidra): mas superficie de configuracion y de
  mantenimiento para un puñado de scripts chicos; Java sin dependencias
  extra es mas simple y mas portable entre maquinas.
- *Volver a Jython*: no es una opcion, Ghidra 12.x no lo incluye.

## 2026-10-17 — Toolchain de compilación en Windows

**Decisión:** GCC vía MinGW-w64 (MSYS2, entorno UCRT64), con CMake + Ninja como
generador de build.

**Motivo:** mantiene el mismo compilador (GCC) entre Windows y Linux, reduciendo
el riesgo de divergencias de comportamiento entre plataformas en código C puro.
El proyecto apunta a C99/C11 estándar (CLAUDE.md, principio 4); GCC tiene el
soporte más predecible y consistente de esos estándares entre las plataformas
objetivo.

**Alternativas descartadas:**
- *Clang/LLVM*: igual de portable, pero menos usado en los proyectos de
  referencia que menciona el CLAUDE.md (gbarecomp, Minish Cap recomp, etc.).
- *MSVC (Visual Studio Build Tools)*: es el compilador "nativo" de Windows,
  pero su soporte de C99/C11 difiere de GCC/Clang en detalles (ej. designated
  initializers, VLAs, modo de redondeo FP), lo que podría introducir
  divergencias sutiles entre el build de Windows y el de Linux/CI.

## 2026-10-17 — Obtención de SDL2

**Decisión:** SDL2 se integrará vía CMake `FetchContent` cuando arranque la
Fase 4 (runtime / capa de plataforma), no se instala como dependencia de
sistema.

**Motivo:** reproducibilidad total del build en cualquier máquina o CI sin
pasos de instalación manual previos (vcpkg, pacman, apt, etc.). El costo es un
primer build más lento porque SDL2 se compila desde fuente.

**Alternativas descartadas:**
- *vcpkg*: buena integración con CMake, pero agrega una herramienta externa
  más para mantener.
- *SDL2 de sistema (MSYS2 pacman / paquetes de distro)*: más rápido de
  compilar, pero menos reproducible entre máquinas distintas y rompe el
  principio de "un solo `cmake --build`" para levantar el proyecto.

## 2026-10-17 — Verificación de ROM en Python

**Decisión:** `tools/analysis/verify_rom.py` (Python 3 estándar, sin
dependencias externas) calcula el SHA1 de `rom/baserom.gba`, parsea el header
de GBA (título, código de juego, fabricante, versión, checksum de header) y
compara contra el hash esperado registrado en `docs/HARDWARE.md`.

**Motivo:** los scripts de `tools/` son herramientas de análisis, no parte del
runtime recompilado; no están sujetos al principio de "solo C99/C11 estándar"
(CLAUDE.md, principio 4), que aplica a `src/`. Python simplifica el parsing de
binarios y el manejo de texto/regex para actualizar el markdown, y ya es parte
del stack de herramientas típico de proyectos de decomp (scripts de Ghidra,
etc.).

**Alternativas descartadas:**
- *Script en C*: consistente con el resto del proyecto, pero más verboso para
  una tarea de un solo uso ocasional (verificar antes de compilar).
- *Hash hardcodeado en CMakeLists.txt*: mezclaría una responsabilidad de
  análisis/verificación dentro del build system; además el CLAUDE.md prohíbe
  explícitamente commitear datos derivados de la ROM, y un hash fijo en el
  repo antes de tener la ROM real habría obligado a adivinarlo o a pedírselo
  al usuario fuera de flujo.
