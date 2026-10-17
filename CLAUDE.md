# CLAUDE.md — Recomp de The Sims: Bustin' Out (GBA)

## Objetivo

Recompilación estática de **The Sims: Bustin' Out (Game Boy Advance)** a un ejecutable nativo y multiplataforma.
El código ARM7TDMI de la ROM se traduce a C portable, y un runtime propio reimplementa el hardware del GBA
(PPU, audio, DMA, timers, interrupciones, guardado, input) sobre SDL.

Targets: Linux y Windows primero; después macOS, Android y web (Emscripten).

## Principios (no negociables)

1. **Verificación antes que avance.** Nada se da por bueno sin una prueba que lo compare contra el juego original corriendo en un emulador de referencia.
2. **Nunca hacer trampa para que un test pase.** Prohibido: hardcodear valores, poner casos especiales por dirección para "arreglar" una diferencia, desactivar tests o regenerar trazas golden para que calcen. Si algo no calza, se investiga la causa raíz.
3. **Tareas chicas.** Una función, un subsistema o un bug por vez. Si una tarea crece, se divide y se anota en `docs/PROGRESS.md`.
4. **Portabilidad desde el día uno.** Solo C99/C11 estándar y SDL en la capa de plataforma. Tipos de ancho fijo (`uint8_t`, `uint32_t`, etc.) siempre; nunca `int`/`long` para datos del GBA. Nada de APIs exclusivas de un SO fuera de `src/platform/`.
5. **La ROM es del usuario.** Nunca se commitea la ROM, ni assets extraídos, ni código generado que contenga datos de la ROM embebidos. El build lee la ROM desde una ruta local.
6. **Documentar decisiones.** Toda decisión de arquitectura va en `docs/DECISIONS.md` (fecha, decisión, motivo, alternativas descartadas).

## Estructura del repo

```
.
├── CLAUDE.md
├── CMakeLists.txt
├── rom/                    # .gitignore — aquí va la ROM local (baserom.gba)
├── tools/
│   ├── analysis/           # scripts de Ghidra, detección de funciones, export de símbolos
│   ├── lifter/             # traductor ARM/Thumb -> C
│   └── trace/              # harness de trazas con el emulador de referencia
├── symbols/                # base de funciones: dirección, modo (ARM/Thumb), tamaño, nombre
├── generated/              # .gitignore — C generado por el lifter
├── src/
│   ├── runtime/            # bus de memoria, CPU state, IRQ, DMA, timers, BIOS
│   ├── ppu/                # gráficos
│   ├── apu/                # audio
│   ├── save/               # chip de guardado
│   └── platform/           # SDL: ventana, input, audio, timing
├── tests/
│   ├── golden/             # trazas de referencia (no se regeneran sin autorización explícita)
│   └── ...
└── docs/
    ├── PROGRESS.md         # estado actual y próximos pasos
    ├── DECISIONS.md        # registro de decisiones
    └── HARDWARE.md         # notas del hardware relevantes para este juego
```

## Fases

Trabajar una fase a la vez. No pasar a la siguiente sin cumplir el criterio de salida.

### Fase 0 — Setup
- Inicializar repo, CMake, `.gitignore` (rom/, generated/, build/).
- Script que verifique la ROM por SHA1 y aborte si no calza. Registrar el hash esperado en `docs/HARDWARE.md`.
- Leer el header de la ROM (título, código de juego, tamaño) y anotarlo.
- **Salida:** `cmake --build` compila un binario vacío en Linux y Windows; la verificación de ROM funciona.

### Fase 1 — Análisis
- Configurar el mapa de memoria del GBA: BIOS `0x00000000`, EWRAM `0x02000000`, IWRAM `0x03000000`, I/O `0x04000000`, paleta `0x05000000`, VRAM `0x06000000`, OAM `0x07000000`, ROM `0x08000000`, SRAM `0x0E000000`.
- Proyecto de Ghidra con la ROM cargada (loader de GBA o mapa manual). Opcional: exponerlo vía MCP (GhidraMCP o REA).
- Detectar funciones y su modo (ARM vs Thumb). Exportar a `symbols/functions.csv`.
- Identificar: código copiado a IWRAM en runtime, tablas de punteros a funciones, datos mezclados con código, tipo de chip de guardado, motor de sonido (probablemente M4A/Sappy; confirmar).
- Intentar identificar el compilador original (patrones de prólogo/epílogo) y anotarlo.
- **Salida:** lista de funciones con modo y límites, revisada; `docs/HARDWARE.md` con hallazgos.

### Fase 2 — Harness de verificación
- Emulador de referencia: mGBA en modo headless con scripting, o equivalente.
- Generar trazas golden: por frame, hash de framebuffer, de IWRAM/EWRAM y registros de I/O relevantes; y opcionalmente traza de PCs ejecutados.
- Inputs grabados y reproducibles (secuencia de botones por frame) para llegar a distintos estados del juego.
- Las trazas también sirven para descubrir funciones que el análisis estático no encontró.
- **Salida:** `tests/` puede comparar cualquier binario contra las trazas golden y reportar el primer frame/dirección donde diverge.

### Fase 3 — Lifter
- Traductor de ARM y Thumb a C. Cada función de la ROM pasa a ser una función C que opera sobre un struct de estado de CPU (registros, flags CPSR, modo).
- Accesos a memoria siempre a través del bus del runtime (`mem_read32`, `mem_write16`, etc.) para poder interceptar I/O.
- Saltos indirectos (`bx`, `mov pc`, tablas): dispatcher por dirección. Si la dirección no está en la tabla, se registra en un log y se cae a un intérprete de respaldo. Esas direcciones se agregan luego a `symbols/`.
- Cambios ARM↔Thumb, condicionales, shifts con carry y casos borde de flags: tests unitarios por instrucción contra una implementación de referencia.
- **Salida:** el lifter traduce el 100% de las funciones conocidas a C que compila; los tests de instrucciones pasan.

### Fase 4 — Runtime
Orden sugerido: bus de memoria → IRQ y VBlank → DMA → timers → BIOS (SWI) → PPU → input → guardado → audio.
- BIOS: decidir entre HLE de las SWI usadas o recompilar un BIOS. Registrar la decisión.
- PPU: render por scanline a un framebuffer de 240x160; empezar por los modos y features que el juego realmente usa.
- Timing: el juego corre a ~59.73 fps sincronizado con VBlank; el runtime controla el ritmo, no el SO.
- **Salida:** cada subsistema tiene tests propios basándose en la documentación del hardware (GBATEK).

### Fase 5 — Primer frame y jugabilidad
- Bootear hasta el primer frame visible y compararlo contra la traza golden.
- Avanzar con las secuencias de input grabadas, corrigiendo la primera divergencia cada vez.
- **Salida:** el juego llega al menú, carga partida y se puede jugar una sesión sin divergencias graves.

### Fase 6 — Multiplataforma
- CI que compile Linux, Windows, macOS, Android (SDL) y web (Emscripten) en cada push.
- **Salida:** builds verdes en todas las plataformas objetivo.

## Cómo trabajar (instrucciones para el agente)

- Al empezar cada sesión, leer `docs/PROGRESS.md` y continuar desde ahí.
- Al terminar cada tarea: correr los tests, actualizar `docs/PROGRESS.md` (qué se hizo, qué falta, bloqueos) y hacer commit con mensaje descriptivo.
- Para traducir o revisar funciones en lote, partir por las más simples (menos instrucciones, sin llamadas) y subir en complejidad.
- Si una función parece mal delimitada (empieza a media función, mezcla datos), detenerse y corregir `symbols/` antes de seguir.
- Si hay ambigüedad real de diseño, detenerse y preguntar en vez de suponer.
- No modificar `tests/golden/` sin que el usuario lo pida explícitamente.
- Preferir scripts reproducibles en `tools/` por sobre pasos manuales.

## Referencias

- GBATEK (documentación del hardware de GBA/NDS).
- gbarecomp y el recomp de Zelda: The Minish Cap: arquitectura de recomp GBA con runtime de hardware.
- Decomp de Klonoa: Empire of Dreams con Claude Code (blog de gambiconf): división de funciones y trampas comunes.
- Writeups de Chris Lewis sobre Snowboard Kids 2: loop automatizado con `claude -p`, funciones simples primero.
- Wiki de BFM-decomp (Brave Fencer Musashi): metodología por fases para decomps con agentes.
- GB Recompiled: validación de un recomp con trazas de un emulador.
