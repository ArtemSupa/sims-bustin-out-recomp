# DECISIONS.md

Registro de decisiones de arquitectura: fecha, decisión, motivo, alternativas descartadas.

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
