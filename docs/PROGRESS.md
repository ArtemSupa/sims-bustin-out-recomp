# PROGRESS.md

Estado actual del proyecto y próximos pasos. Leer esto al empezar cada sesión.

## Fase actual: Fase 0 — Setup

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
  header) y compara contra el hash esperado en `docs/HARDWARE.md`. Lógica de
  parseo de header probada con un buffer sintético (no con la ROM real, que
  aún no está presente).
- `docs/HARDWARE.md`, `docs/DECISIONS.md`, `docs/PROGRESS.md` creados.

### Pendiente (bloqueado en el usuario)

- **Colocar la ROM real en `rom/baserom.gba`** (no se puede commitear ni
  generar automáticamente). Después de eso, correr:
  ```sh
  python tools/analysis/verify_rom.py --update
  ```
  para registrar el SHA1 y los datos de header esperados en
  `docs/HARDWARE.md`.

### Siguiente paso (al retomar)

1. Confirmar que `verify_rom.py --update` corre limpio contra la ROM real y
   que el título/código de juego son los esperados para *The Sims: Bustin'
   Out*.
2. Decidir si se integra la verificación de ROM como paso previo al build
   (ej. target de CMake que invoque el script) o se deja como paso manual
   documentado — pendiente de discusión con el usuario.
3. Con la Fase 0 cerrada, arrancar Fase 1 (Análisis): proyecto de Ghidra,
   `symbols/functions.csv`, identificación de modo ARM/Thumb por función.

## Decisiones relevantes

Ver `docs/DECISIONS.md`:
- Toolchain: GCC/MinGW-w64 + CMake + Ninja (no MSVC).
- SDL2: vía CMake `FetchContent`, diferido a la Fase 4.
- Verificación de ROM: script Python en `tools/analysis/`, no C.
