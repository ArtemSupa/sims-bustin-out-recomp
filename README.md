# The Sims: Bustin' Out — Recompilación nativa (GBA)

**Recompilación estática** de *The Sims: Bustin' Out* de Game Boy Advance a un
ejecutable nativo. No es un emulador: el código ARM7TDMI del juego se **traduce
a C** una sola vez, y un runtime propio reimplementa el hardware de la GBA
(gráficos, audio, DMA, timers, interrupciones, guardado) sobre SDL.

El resultado es un binario normal que corre el juego a velocidad plena, con
pantalla completa, remapeo de teclas, controles táctiles, cheats y mods — en
Windows, Linux y Android.

> **Necesitás tu propia copia de la ROM.** Acá no hay ROM, ni gráficos, ni
> sonidos, ni texto del juego: nada de eso se distribuye. Ver [Legal](#legal).

---

## Estado

El juego **se juega**: arranca, pasa los logos, llega al menú, carga una partida
y se puede jugar una sesión con audio y sin errores visuales — verificado en
hardware físico (teclado real y teléfono real, no automatizado).

| | |
|---|---|
| **Funciones traducidas** | 571 de la ROM, a ~280.000 líneas de C |
| **Tests** | 148, todos verdes |
| **Windows** | ✅ jugable |
| **Linux** | ✅ compila (mismo código; nada exclusivo de un SO fuera de `src/platform/`) |
| **Android** | ✅ jugable, ~59 fps, con controles en pantalla |
| **macOS / Web** | ⏳ no empezados |

Lo que **todavía no está**: descompresión LZ77 (necesaria para modear
gráficos), selector de ROM en Android (hay que copiarla con `adb`) y la
calibración ciclo-exacta del reloj — el juego anda, pero nuestro conteo de
ciclos queda ~0,09% por encima del real.

---

## Cómo funciona

```
  ROM (tu copia)
      │
      ├── Ghidra ──► p-code ──► lifter (Python) ──► 571 archivos .c
      │                                                  │
      │                                                  ▼
      └───────── datos, gráficos, paletas ─────►  runtime de hardware (C + SDL)
                                                         │
                                                         ▼
                                                   ejecutable nativo
```

**El lifter** (`tools/lifter/`) traduce cada función de la ROM a una función C
que opera sobre un struct con los registros y flags del ARM7TDMI. Los accesos a
memoria pasan todos por el bus del runtime, así que se puede interceptar I/O.
Los saltos indirectos (tablas de punteros, `bx`) se resuelven con un dispatcher
por dirección, y lo que no esté en la tabla cae a un **intérprete de respaldo**
— que es también lo que corre el código automodificante que el juego se escribe
encima en IWRAM.

**El runtime** (`src/runtime/`) reimplementa el hardware pieza por pieza: bus de
memoria, interrupciones, DMA, timers, llamadas al BIOS, PPU (fondos, sprites,
prioridades, efectos de color), input, el chip EEPROM de guardado y el audio por
DMA con sus dos FIFOs.

**La verificación** es el principio no negociable del proyecto: nada se da por
bueno sin compararlo contra el juego original corriendo en un emulador de
referencia. `tests/golden/` guarda, por frame, hashes SHA-1 del framebuffer y de
cada región de memoria tomados con BizHawk, y los tests reportan el primer frame
en el que el recomp se desvía. Nunca se regeneran para que un test pase.

---

## Descargas

Los binarios están en [**Releases**](../../releases). Son autocontenidos: no hay
que instalar nada al lado.

| Plataforma | Archivo |
|---|---|
| Windows 10/11 (64 bits) | `sims_play.exe` |
| Android 7+ (arm64-v8a) | `sims.apk` |

Ninguno de los dos trae la ROM: hay que poner la tuya. El APK es solo
`arm64-v8a`, que es lo que tiene cualquier telefono real; para un emulador
de Android hace falta `x86_64`, que se compila con
`python tools/android/build_apk.py --abi x86_64`.

---

## Cómo jugar

### Windows

1. Bajá `sims_play.exe`.
2. Poné tu ROM al lado, en una carpeta `rom/`, con el nombre `baserom.gba`:

   ```
   sims_play.exe
   rom/baserom.gba
   ```

   O pasale la ruta directamente: `sims_play.exe D:\juegos\mi_rom.gba`
3. Doble clic. Arranca en la pantalla de inicio: **JUGAR** para empezar.

Al lado de la ROM se van creando solos la configuración (`sims_config.ini`), la
partida (`.sav`) y la lista de cheats.

### Android

El APK está firmado con una clave de desarrollo, así que Android va a avisar que
viene de un origen desconocido.

```sh
adb install -r sims.apk
adb push baserom.gba /sdcard/Android/data/com.recomp.simsbustinout/files/baserom.gba
```

Después se abre como cualquier app. Los controles en pantalla aparecen solos: en
horizontal a los costados del juego, en vertical en la franja negra de abajo. El
botón **MENU** abre las opciones con el juego en pausa.

### Linux

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target sims_play
./build/sims_play ruta/a/tu_rom.gba
```

(Antes hay que generar el C — ver [Compilar desde cero](#compilar-desde-cero).)

---

## Controles

| Botón de GBA | Tecla | | Acción | Tecla |
|---|---|---|---|---|
| Cruceta | Flechas | | Menú | `Esc` |
| A | `Z` | | Turbo (mantener) | `Tab` |
| B | `X` | | Pausa | `P` |
| L / R | `A` / `S` | | Captura de pantalla | `F12` |
| Select | `Backspace` | | Volcar RAM | `F11` |
| Start | `Enter` | | Cheats on/off | `F9` |

Todas se pueden reasignar desde el menú (`Esc`), que además tiene escala de
ventana, pantalla completa, filtro de suavizado, contador de FPS, velocidad del
turbo, volumen y colchón de audio. Lo que se cambia se guarda en disco.

En Android no se muestran las filas de teclas ni las de ventana: ahí se juega
con el dedo y la ventana es siempre toda la pantalla.

---

## Extras

**Cheats.** El menú trae un gestor de cheats que acepta códigos GameShark
pegados tal cual, y `F9` los apaga todos de una. Para encontrar direcciones
nuevas: `F11` vuelca la RAM y `tools/analysis/buscar_memoria.py` va filtrando
candidatos entre volcados sucesivos.

**Mods.** El runtime puede parchear datos de la ROM en memoria al arrancar
(`sims_mods.txt`, o parches `.ips`). Las paletas ya funcionan: con
`tools/mods/paleta.py` se localiza la paleta de una pantalla, se modifica y se
verifica midiendo cuánto cambió de verdad en pantalla. Los gráficos están
comprimidos y todavía no se pueden tocar. El código nunca se parchea, y el motor
avisa si un parche cae encima de una función traducida.

**Grabar y reproducir input.** `SIMS_RECORD_INPUT=archivo.csv` graba los botones
frame por frame; esos CSV son los que usan los tests para llegar a un estado
concreto del juego de forma reproducible.

---

## Compilar desde cero

El repo **no incluye el C generado** (es una traducción de la ROM, ver
[Legal](#legal)): se produce localmente a partir de tu copia.

Hace falta CMake 3.20+, un compilador de C11 (GCC/Clang/MSVC), Python 3.10+ y
[Ghidra](https://ghidra-sre.org/) 11+ para el export de p-code. SDL2 se baja
solo con `FetchContent`.

```sh
# 1. verificar la ROM (el SHA-1 esperado está en docs/HARDWARE.md)
python tools/analysis/verify_rom.py

# 2. análisis estático con Ghidra headless — una sola vez, tarda
python tools/analysis/run_ghidra_analysis.py

# 3. traducir las 571 funciones a C, en generated/
python tools/lifter/lift_all.py
python tools/lifter/gen_dispatch_table.py

# 4. compilar
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target sims_play
```

Para Android (sin Gradle, a propósito — el motivo está en `docs/DECISIONS.md`):

```sh
python tools/android/preparar.py     # baja SDL2 y chequea el NDK
python tools/android/build_apk.py --abi arm64-v8a   # telefono real
python tools/android/build_apk.py --abi x86_64      # emulador
python tools/android/build_apk.py --abi todos       # las dos en un APK
```

### Tests

```sh
cmake --build build
ctest --test-dir build --output-on-failure
```

148 tests: las instrucciones ARM y Thumb contra una implementación de
referencia, cada subsistema del hardware contra GBATEK, las funciones traducidas
una por una, y el arranque completo contra las trazas golden.

---

## Documentación

El proyecto se documenta mientras se hace, no después:

- **[`docs/PROGRESS.md`](docs/PROGRESS.md)** — estado y próximos pasos, sesión por sesión.
- **[`docs/DECISIONS.md`](docs/DECISIONS.md)** — cada decisión de arquitectura con fecha, motivo y alternativas descartadas.
- **[`docs/HARDWARE.md`](docs/HARDWARE.md)** — notas del hardware de la GBA relevantes para este juego, medidas contra la consola real.
- **[`CLAUDE.md`](CLAUDE.md)** — las reglas de trabajo del proyecto.

Está todo en castellano, igual que los comentarios del código.

---

## Legal

Este repositorio contiene **solo código propio**: el runtime de hardware, el
traductor, las herramientas y los tests. No contiene la ROM, ni código traducido
de la ROM, ni gráficos, sonidos, paletas o texto del juego. El `.gitignore`
excluye todo eso desde el primer commit, y el historial está limpio.

Para usar cualquier cosa de acá necesitás tu propia copia legítima de *The Sims:
Bustin' Out* (GBA). El SHA-1 que esperan los scripts está en
`docs/HARDWARE.md`.

*The Sims* es propiedad de Electronic Arts; el juego original es de Maxis y
Griptonite Games. Este proyecto no tiene ninguna relación con ellos ni está
avalado por ellos: es un trabajo de ingeniería inversa, hecho por interés
técnico y de preservación.

El código propio se publica bajo la licencia [MIT](LICENSE). Lo que esa
licencia cubre y lo que no está escrito aparte, en [`NOTICE.md`](NOTICE.md):
una licencia solo puede cubrir lo que es de uno, y lo que viene de la ROM no lo
es.

---

## Referencias

Nada de esto se inventó de cero. Las fuentes que más sirvieron:

- **[GBATEK](https://problemkaputt.de/gbatek.htm)** — la documentación del hardware de la GBA. Es la autoridad de todo el runtime.
- **gbarecomp** y el recomp de *The Minish Cap* — arquitectura de un recomp de GBA con runtime de hardware.
- **[N64: Recompiled](https://github.com/N64Recomp/N64Recomp)** / *Zelda 64: Recompiled* — el trabajo que hizo creíble la idea de recompilar estáticamente una consola entera.
- **[BizHawk](https://tasvideos.org/BizHawk)** y **[mGBA](https://mgba.io/)** — los emuladores de referencia contra los que se mide cada frame.
