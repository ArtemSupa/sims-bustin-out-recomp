# PROGRESS.md

Estado actual del proyecto y próximos pasos. Leer esto al empezar cada sesión.

## Fase actual: Fase 0 — Setup (completa) → preparando Fase 1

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

### Siguiente paso (al retomar)

1. **Fase 0 cerrada.** Arrancar Fase 1 (Análisis): proyecto de Ghidra con la
   ROM cargada, detección de funciones ARM/Thumb, `symbols/functions.csv`,
   identificar motor de sonido (probablemente M4A/Sappy) y chip de guardado.
2. Decidir si se integra la verificación de ROM como paso previo al build
   (ej. target de CMake que invoque el script) o se deja como paso manual
   documentado — pendiente de discusión con el usuario.

## Decisiones relevantes

Ver `docs/DECISIONS.md`:
- Toolchain: GCC/MinGW-w64 + CMake + Ninja (no MSVC).
- SDL2: vía CMake `FetchContent`, diferido a la Fase 4.
- Verificación de ROM: script Python en `tools/analysis/`, no C.
