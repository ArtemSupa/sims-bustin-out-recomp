# PROGRESS.md

Estado actual del proyecto y próximos pasos. Leer esto al empezar cada sesión.

## (2026-12-10, cont.) — Listo para publicar en GitHub

Auditoria del repo para que pueda ser **publico**, mas `README.md` y
`LICENSE`. Detalle completo en `docs/DECISIONS.md`.

**El repo ya estaba limpio y se verifico, no se supuso.** Se reviso la
historia completa (`git log --all --diff-filter=A`), no solo el arbol de
hoy: lo unico que existio alguna vez de `rom/` y `generated/` son sus dos
`.gitkeep`. Cero binarios en la historia, cero tiras de bytes de ROM en
archivos de texto, 7 lineas de desensamblado en todo `docs/` (una sola
explicacion), y cero datos personales o rutas absolutas de la maquina.

**Los binarios NO van al repo: van adjuntos a un Release.** El `.exe` y el
`libmain.so` del APK son las ~280.000 lineas de C traducido de la ROM ya
compiladas -- el principio 5 de `CLAUDE.md` en forma binaria. Un Release se
puede borrar sin reescribir la historia de git, que es justo la propiedad
que conviene tener. Se armaron en `dist/` (gitignoreado) con
`SHA256SUMS.txt`.

**`-O2` destapo una corrupcion de pila en un test.** El binario de Release
se paso por los 148 tests antes de publicarlo y **uno se cayo con
SIGSEGV**. No era el codigo traducido: en `test_func_0801155c.c` el modelo
de referencia del test escribia 67 entradas en un `int32_t[64]` (el caso de
overflow real pasa `cap=72`). En Debug caia en relleno y pasaba de
casualidad. Arreglado con un tope y un chequeo que lo vuelve un fallo
visible. **148/148 en Debug y en Release.**

Verificado que el binario de Release arranca de verdad: 8 segundos en
pantalla, config/cheats/mods/partida cargados y audio abierto (WASAPI, 65 ms).
Pesa 10,9 MB contra los 24,6 del Debug.

**Pendiente**: el usuario crea el repo y pasa la URL para el push y el
Release.

## (2026-12-10, cont.) — Dos bugs del toque, visibles solo en Android

Probando el menu de pausa en el telefono salieron dos defectos reales,
los dos por como Android entrega los eventos (en escritorio no pasan).

**Cada toque contaba DOBLE.** Android manda dos eventos por toque: el de
dedo y uno de raton SINTETIZADO. Se atendian los dos, asi que un toque en
"velocidad del turbo" lo movia de 4X a 6X. SDL los marca con
`SDL_TOUCH_MOUSEID` y ahora se ignoran.

**El boton de MENU abria una de cada dos veces.** La accion se decidia
muestreando que dedos habia al final del frame, y un toque corto puede
entrar y salir de la cola dentro del MISMO frame -- entonces no hay
ningun dedo y la accion se pierde. Ahora el menu se dispara con el evento
de apoyar el dedo. Los botones del juego siguen por muestreo, que es lo
correcto para algo que se sostiene.

**El contador de FPS mentia tras una pausa** (marcaba 3,9): promedia
tiempo de pared e incluia el rato con el menu abierto. Se reinicia al
salir, junto con el reloj del proximo frame -- si no, el control de ritmo
cree que se atraso toda la pausa y el juego sale corriendo.

Verificado en el telefono: un toque = un paso; MENU abre 3 de 3 y VOLVER
AL JUEGO vuelve; FPS al volver 59,6-59,9. 148/148 tests.

## (2026-12-10, cont.) — Barra de estado y menu de pausa tactil

Dos cosas que el usuario reporto jugando en el telefono.

**La barra con el nombre de la app que tapaba el 10% de arriba era un bug
nuestro**, no de Android: `menu_apply_live()` comparaba el estado real de
la ventana (pantalla completa) contra la opcion "pantalla completa" (que
vale "no") y la APAGABA. Volvia en cuanto se tocaba cualquier opcion. En
Android ese bloque no tiene nada que manejar y queda bajo
`#ifndef __ANDROID__` -- encerrando SOLO ese bloque, porque el primer
intento puso un `return` arriba de la funcion y se saltaba tambien el
filtro de escalado y la latencia de audio.

**El menu tactil "no hacia nada" y era cierto.** El menu de ESC dibujaba
un panel dentro del framebuffer de 240x160 y solo entendia teclado: en un
telefono no hay con que moverse y las filas quedan de tres pixeles. El
arreglo no fue agregarle toque sino **borrarlo**: la pantalla de inicio
ya mostraba esas mismas filas en grande y respondia al dedo, asi que
ahora sirve para los dos momentos (`LauncherModo`). En pausa el boton de
arriba dice VOLVER AL JUEGO y el fondo va semitransparente para dejar ver
la partida detenida.

Se borraron `menu_render()` y el dibujo de `menu.c`; lo que queda ahi es
el modelo de filas, que es lo que las dos pantallas comparten.

Con el dedo tampoco se muestran ya TAMANIO DE VENTANA ni PANTALLA
COMPLETA: no significan nada en un telefono, y eran justo las que hacian
reaparecer la barra.

148/148 tests.

**SIN PROBAR EN EL TELEFONO**: se desconecto antes de poder instalarlo.

## (2026-12-10, cont.) — Botones mas grandes y cruceta de 8 direcciones

Pedido del usuario despues de probarlos. **Las diagonales ahora se VEN**:
la cruceta es una cuadricula de 3x3 y las cuatro esquinas son celdas
propias que mandan las dos teclas de su diagonal. Antes existian pero
salian de un solape invisible entre brazos, y en un control tactil lo que
no se dibuja no existe para quien lo usa. Con celdas propias ya no hace
falta solape: las nueve se tocan sin huecos.

**A y B** pasan de 2/3 a 5/6 de la tecla de la cruceta, **L y R** de 1/2
a 2/3, y **MENU/turbo** al tamanio de los hombros.

Agrandarlos rompio la disposicion y **lo encontro el test, no el ojo**:
en vertical L se metia en la cruceta y MENU dentro de L; en horizontal
los atajos pisaban los hombros. Ahora los cuatro chicos van juntos y
lejos de los pulgares (franja de arriba si la hay, si no arriba de cada
franja lateral).

Tambien se arreglo un defecto que solo se vio renderizando: apretar
izquierda encendia las dos diagonales que la contienen, porque el
resaltado miraba "alguna" de sus teclas en vez de "todas".

Verificado en el telefono: START responde y la diagonal abajo-derecha
mueve la seleccion del menu del juego. 148/148 tests.

## (2026-12-10) — Controles tactiles PROBADOS en el telefono

**Verificado tocando de verdad en el Galaxy S25 (Android 17):** la
pantalla de inicio se ve entera y en horizontal, **JUGAR** entra al
juego, **START** pasa del titulo al menu, **la cruceta** mueve la
seleccion, **A** elige y carga la partida real del usuario, y se juega a
**59-60 fps** con los controles en las franjas negras sin tapar nada.

Tres problemas aparecieron solo al probarlo, y ninguno se habria visto de
otra forma:

1. **El telefono quedaba en VERTICAL.** El manifest pide
   `sensorLandscape` pero SDLActivity manda; la via que SDL respeta es
   `SDL_SetHint(SDL_HINT_ORIENTATIONS, ...)` antes de crear la ventana.
2. **En vertical los controles se dibujaban encima del juego y encimados
   entre si.** La disposicion solo miraba las franjas laterales, y en
   vertical no hay ninguna -- pero sobra muchisimo arriba y abajo. El
   usuario pidio que fueran al negro de abajo, que es lo correcto. Ahora
   hay tres disposiciones (laterales / abajo / encima como ultimo
   recurso) y **START y SELECT se reservan primero**, que era el error de
   fondo.
3. **La barra de estado tapaba 185 px de arriba**, justo donde caen L, R,
   MENU y el turbo. Se arregla pidiendo pantalla completa en Android, no
   reservando margen (eso desperdiciaria un sexto de la pantalla en
   escritorio).

### Un bug de jugabilidad que encontro el test

**A y B se solapaban**: desplazados 3/5 del radio, la distancia entre
centros queda en 1,70 radios cuando hacen falta 2, asi que un dedo entre
los dos apretaba los DOS. Con 4/5 son 2,26 radios.

Y el test que lo encontro **cambio de forma**: comparar rectangulos no
sirve para zonas redondas (se tocan por la caja sin tocarse). Ahora
**barre la pantalla punto por punto** y verifica que un dedo nunca active
una combinacion prohibida (A+B, L+R, START+SELECT, arriba+abajo,
izquierda+derecha, boton de juego + accion del emulador). Las diagonales
de la cruceta son la unica permitida. Prueba lo que el jugador puede
notar, no una propiedad geometrica parecida.

148/148 tests.

### Lo que falta

1. **Que el usuario lo juegue con los dedos** y diga si los botones caen
   comodos (tamanio y posicion son decisiones de diseno que solo se
   evaluan jugando).
2. **Que escuche el audio en el telefono** (AAudio abre a 16384 Hz con 65
   ms de colchon; el valor esta calibrado contra WASAPI en Windows).
3. Selector de ROM: hoy hay que empujarla con `adb push`.

## (2026-12-09) — Controles tactiles, pantalla de inicio, y L/R que estaban invertidos

Tres modulos nuevos en `src/platform/`, todos sin SDL y con tests:
`ui_draw.c` (dibujo sobre un lienzo ARGB), `touch.c` (cruceta, A/B, L/R,
START/SELECT, MENU y turbo) y `launcher.c` (la pantalla de inicio).

**La pantalla de inicio** corre antes del juego y no vuelve hasta que se
elige JUGAR. No duplica las opciones: salen del mismo modelo que el menu
de ESC, asi que una opcion nueva aparece sola en las dos.

**Los controles van en las franjas negras**, sin tapar el juego: el GBA
es 3:2 y un telefono casi 2:1, asi que sobran ~340 px a cada lado. Es lo
contrario de lo que hace la mayoria de los emuladores en telefono, y aca
se puede porque el espacio sobra. Solo se dibujan encima si la pantalla
es tan cuadrada que no quedan franjas utiles.

**Sin teclado no se muestran las filas de asignar teclas** (pedido del
usuario): en Android no se pueden completar -- hay que apretar la tecla
que se quiere asignar -- y ademas no se usan. Son 14 de 23 filas.

Opcion nueva `controles_tactiles`: 0 nunca, 1 siempre, 2 auto (el
defecto, que consulta si hay pantalla tactil).

### Un bug real de hace mes y medio: L y R invertidos

GBATEK pone **R en el bit 8 y L en el bit 9** de KEYINPUT -- al reves de
lo intuitivo -- y `src/runtime/input.h` los tenia cambiados desde la Fase
4. Apretar L le llegaba al juego como R. En este juego rotan la camara,
asi que se sentia como que gira para el lado contrario y se le echaba la
culpa al juego.

Lo encontro `test_touch.c`, que ata sus bits a los del runtime a
proposito. `test_input.c` **no ejercitaba L ni R** (solo A, B y START),
que es por lo que nadie lo vio. Ahora fija los diez bits uno por uno
contra la tabla de GBATEK.

### Lo que esta verificado y lo que no

Verificado: el dibujo, mirando renders a PNG -- lo que encontro tres
defectos (cruceta cortada contra el borde, brazos horizontales dibujados
girados, contornos redondeados con marcas en las puntas); el acierto de
cada boton y las diagonales de la cruceta; que los controles no invadan
el juego; que la pantalla de inicio corra en la app real y retenga al
juego; y que sin teclado desaparezcan exactamente las filas de tecla.

**NO verificado: el toque real y JUGAR -> juego.** El telefono se
desconecto a mitad del trabajo. En escritorio no se pudo suplir porque
los eventos de teclado y de boton SINTETIZADOS no llegan a SDL (medido:
`SendKeys` produce `SDL_TEXTEDITING` sin `SDL_KEYDOWN` porque postea
`WM_CHAR`; `keybd_event`/`mouse_event` no producen ningun evento de tecla
ni de boton). Es del arnes, no del codigo -- el camino de teclado del
launcher es el mismo que el del menu de ESC, ya confirmado por el
usuario. 148/148 tests.

### Proximo paso

Probarlo en el telefono: instalar el APK, tocar JUGAR, y ver si la
cruceta y los botones responden donde se ven.

## (2026-12-09) — ANDROID: corre en un telefono real a velocidad plena

**Verificado en un Samsung Galaxy S25 (Android 17, arm64-v8a) por USB.**
La app se instala, arranca, carga la partida real del usuario y se juega.

```
pantalla de titulo   59,5 - 59,9 fps
dentro del juego     57,8 - 58,9 fps   (~98% de los 59,7275 Hz del GBA)
```

En la practica es velocidad plena. **No esta medido si el 2% que falta es
CPU o el control de ritmo** (2% de 16,7 ms son 0,3 ms, del orden de la
granularidad del `SDL_Delay`); distinguirlo no cambia la conclusion.

Recorrido hecho sin tocar el telefono, inyectando teclas por adb: titulo
-> menu principal -> Cargar Sim -> ranura 1 -> la casa, con el Sim en la
moto y el HUD completo.

**Cero codigo especifico de Android para los archivos del jugador.** La
configuracion, los cheats, los mods y la partida se crearon solos en el
directorio privado de la app, porque sus rutas se derivan de la de la ROM
-- el cambio hecho horas antes por un bug de rutas en Windows.

### Tres cosas que solo aparecieron al correrlo de verdad

1. **Paginas de 16 KB.** Android 17 mostro un dialogo de compatibilidad:
   las librerias no estaban alineadas. Google ya lo exige para publicar, y
   en un dispositivo con paginas de 16 KB la app no carga. El arreglo son
   dos partes: el enlazador (`-Wl,-z,max-page-size=16384`) y zipalign
   (`-P 16`). Verificado con `llvm-readelf -l`: los LOAD pasaron a 0x4000.
2. **`zipalign -P` y `-p` son excluyentes** y el `4` final es posicional.
   Combinarlos hace que imprima su ayuda y falle; el APK queda sin firmar
   y el sintoma es un `INSTALL_PARSE_FAILED_NO_CERTIFICATES` al instalar.
3. **El contador de FPS en pantalla no se lee en un telefono.** Ahora
   `mostrar_fps` tambien lo imprime cada 5 s por stderr -> logcat.

### Para probar input sin controles tactiles

`adb shell input keyevent <cod>` **no alcanza**: manda pulsacion y suelta
en el mismo instante y el runtime muestrea una vez por frame, asi que la
tecla se pierde. Con `--longpress` si llega.

```
adb shell input keyevent --longpress 66   # Return = START
adb shell input keyevent --longpress 54   # Z = A
adb shell input keyevent --longpress 20   # Abajo
```

### Lo que falta

1. **Controles tactiles.** Todo lo de arriba se hizo por USB; en el
   telefono solo la app arranca y se ve pero no responde. Es el siguiente
   trabajo y es de diseno: cruceta y botones en pantalla, y repensar el
   menu de ESC (hoy todo es teclas asignables).
2. **Que el usuario escuche el audio.** AAudio abre a 16384 Hz con 65 ms
   de colchon; nadie lo escucho todavia en el telefono.
3. **Selector de ROM.** Hoy hay que empujarla con `adb push`.

## (2026-12-09) — Android: compila para las dos arquitecturas y se empaqueta en un APK

El riesgo grande del port era si las ~280.000 lineas de C generado
compilaban con el NDK. **Compilan, sin un solo error ni warning**, para
`x86_64` (emulador) y `arm64-v8a` (telefonos reales). El runtime no tenia
ni una API no portable fuera de `src/platform/` -- medido con grep: cero
`windows.h`, cero `_WIN32`. El principio 4 de CLAUDE.md se sostuvo.

```
python tools/android/preparar.py    # NDK + SDL2 + clases Java de SDL
python tools/android/build_apk.py --abi x86_64     # emulador
python tools/android/build_apk.py --abi arm64-v8a  # telefono
python tools/android/build_apk.py --abi todos --instalar
```

| | |
|---|---|
| `libmain.so` x86_64 | 38,4 MB |
| `libmain.so` arm64-v8a | 47,8 MB |
| APK (una ABI) | 44,7 MB |
| Escritorio | 146/146 tests, intacto |

**Sin Gradle, a proposito.** Esta maquina tiene JDK 23 y el `sdkmanager`
del SDK ya no corre con el (`javax.xml.bind` se saco en Java 11); el
plugin de Android para Gradle tiene la misma clase de problema de
versiones. Lo que hace Gradle para un APK de una actividad son seis pasos
con herramientas que ya estan en `build-tools`, y hacerlos a mano los
deja reproducibles y sin red en tiempo de build. Ver DECISIONS.md.

**La decision de rutas de diciembre pago sola.** La ROM va al directorio
privado de la app (`getExternalFilesDir`), que no necesita ningun permiso
y que adb escribe directo. Como la configuracion, los cheats, los mods y
la partida se derivan de la ruta de la ROM -- cambio hecho por un bug en
Windows, sin pensar en Android -- los cinco archivos caen solos ahi **sin
una linea de codigo especifica de Android**.

**stdout/stderr -> logcat.** En Android esos descriptores van a la nada, y
todo el runtime diagnostica por `stderr`. `android_entry.c` los redirige a
logcat, asi `adb logcat -s sims` muestra lo mismo que la consola en
escritorio sin tocar el runtime.

**Las dos listas de fuentes estan atadas** por
`tools/android/verificar_fuentes.py`: si alguien agrega un `.c` a
`sims_play` y se olvida de Android, falla con el nombre del archivo.

### Lo que falta (y por que todavia no se probo)

1. **No se ejecuto.** Las dos AVDs de esta maquina apuntan a imagenes de
   sistema que **no estan instaladas** (`system-images/` vacio): son ~1,5
   GB mas, mas `cmdline-tools` modernas (~150 MB) porque el `sdkmanager`
   viejo no corre con Java 23. Un telefono real por USB evita las dos
   descargas y ademas mide el rendimiento donde importa.
2. **Rendimiento desconocido.** El emulador con GL por software no lo
   contestaria bien.
3. **Controles tactiles.** Sin teclado la app arranca pero no se juega.
   Es el siguiente trabajo, y es de diseno: hay que dibujar cruceta y
   botones, y repensar el menu de ESC (hoy todo es teclas asignables).
4. **Selector de ROM.** Hoy hay que empujarla con `adb push`.

## (2026-12-09) — 31 funciones lifteadas y alpha blending implementado

Con el harness llegando al juego de verdad (entrada anterior), las dos
cosas que faltaban dejaron de ser invisibles.

### 31 funciones que corrian interpretadas, ahora lifteadas

Medido en 3200 frames de la partida real del usuario: 34 direcciones de
la ROM caian al interprete. Se lifteron las 31 alcanzables con
`discover_and_lift.py` (una por vez, como pide la herramienta); las 3
restantes caen en la zona alta de IWRAM (`0x03002a20`, `0x03005e60`,
`0x03007160`), que es donde vive la pila, y siguen sin diagnosticar.

Las 31 verificadas una por una: todas terminan en un retorno real, que es
la senial de que los limites no estan cortados (ver "metadatos de funcion
mal puestos", la clase de bug que mas veces freno este proyecto).

**Y eso destapa mas**: con esas 31 corriendo nativas el juego llega mas
lejos y aparecen **54 direcciones nuevas** sin liftear. Es lo esperable --
cada vuelta pela una capa. Tambien aparecieron 3 desbalances de pila
nuevos (`func_080250ac` +20, `func_08026eec` +52, `func_08002030` +20) que
hay que mirar: pueden ser puntos de entrada secundarios legitimos, como el
`+84` ya documentado de `func_030034b0`, o limites mal puestos.

### Alpha blending (BLDCNT efecto 1)

Implementado con la formula de GBATEK. El compositor ahora conserva el
pixel que queda justo debajo del visible, que es lo que faltaba: se guarda
el valor anterior en cada escritura, y como se pinta de atras hacia
adelante eso deja exactamente el segundo de arriba.

Medido en la partida real: el juego pide alpha el **44% de los frames**
(`BLDCNT=0x1042`, target1=BG1, target2=OBJ, `BLDALPHA=0x0808`). El
comentario de `blend.h` que decia "este juego nunca lo usa" era cierto del
arranque y los menus, y falso del juego.

**Pero el framebuffer no cambia ni un pixel, y la razon esta medida:**
GBATEK pide que la capa de arriba sea 1st target Y la de abajo 2nd target.
BG1 tiene prioridad 2 y los 11 sprites habilitados tambien, y a igual
prioridad el sprite gana sobre cualquier fondo -- asi que BG1 nunca queda
encima de un OBJ. Cero coincidencias, muestreado cada 50 frames en todo el
rango donde el juego pide alpha. Tampoco hay sprites semi-transparentes.

O sea que el juego configura un alpha que su propia geometria de capas no
puede disparar. Es posible y no es raro, **pero no esta verificado contra
hardware real**: si nuestra regla de empate o nuestras prioridades
estuvieran mal, el hardware podria mostrar una mezcla que nosotros no. Esa
es la pregunta abierta; se cierra comparando contra BizHawk con la misma
partida y el mismo input.

Si verificado: la formula (6 casos de GBATEK, incluido el que distingue
dividir antes de dividir despues de sumar -- el primer borrador lo tenia
al reves y se corrigio contra mGBA y NanoBoyAdvance), las dos condiciones
de capa, la mascara de ventanas, y la contabilidad del pixel de abajo de
punta a punta en el compositor.

### Un test que pasaba por accidente

`clear_all()` de `test_compositor.c` dejaba los 128 slots de OAM en cero, y
una entrada de OAM en cero **no es "no hay sprite"**: es un sprite valido
en (0,0), tile 0, prioridad 0. Habia 127 sprites fantasma apilados en la
esquina. Los escenarios viejos pasaban igual porque sus sprites dibujaban
lo mismo que los fantasmas; el primero que puso un sprite de prioridad 1
debajo de un fondo se encontro con que ganaba el sprite. Ahora se
deshabilitan, y cada escenario prueba lo que dice.

### Estado

146/146 tests.

### Proximos pasos

1. Las **54 direcciones nuevas** sin liftear (segunda vuelta del mismo
   proceso) y los 3 desbalances de pila nuevos.
2. Las 3 direcciones de IWRAM alto (`0x03002a20`, `0x03005e60`,
   `0x03007160`), sin diagnosticar desde hace semanas.
3. **Verificar el alpha contra BizHawk** con la misma partida: es la
   unica forma de saber si "no se ve nada" es correcto o es que nuestras
   prioridades difieren del hardware.

## (2026-12-09) — Mods: funcionan sobre los DATOS de la ROM, verificado en el framebuffer

Hay motor de mods. Un mod parchea la copia de la ROM que vive en memoria,
una sola vez al arrancar, antes del primer frame. Formatos: un `.txt`
editable a mano e **IPS** (el estandar, para poder usar parches y
herramientas que ya existen). La lista va en `rom/sims_mods.txt`.

```
[Menu principal en azul]
activo = 1
08eefcce = 1F 7C 00 01 04 80

[Un mod grande que vive en su propio archivo]
activo = 1
parche = graficos_nuevos.ips
```

**Mod de demostracion CONFIRMADO POR EL USUARIO (2026-12-09):** *"ahora lo
vi en la pantalla de inicio, el color ahora es mas naranjo"*. Intercambio
de rojo y azul en la paleta de la **pantalla de titulo** (la del "Premi
START", que aparece en cada arranque), 61,3% de la pantalla cambiada de
forma notable. **La cadena entera de modding esta verificada contra el
juego real: encontrar la paleta -> armar el parche -> aplicarlo al
arrancar -> verlo en pantalla.**

### El primer intento no se veia, y las tres razones valen para cualquier mod

El primer mod se dio por bueno con esta medicion: 94,8% de pixeles
distintos, y el 100% de esas diferencias exactamente la transformacion
pedida. Las dos cosas eran ciertas. **El usuario abrio el juego y no vio
nada.**

1. **Pantalla equivocada.** Era la paleta de la SELECCION DE IDIOMA, no la
   del menu: el input llega al menu en el frame 950 y la corrida fue de
   640. Con partida guardada esa pantalla ni aparece.
2. **Cambio imperceptible.** El color dominante (87% de los pixeles) pasaba
   de `(74,0,66)` a `(66,0,74)`: dos violetas oscuros iguales a simple
   vista. "Los pixeles cambian" y "el cambio se ve" son afirmaciones
   distintas, y solo se midio la primera.
3. **(Al corregirlo, una tercera.)** La paleta del titulo esta **dos veces**
   en la ROM, en `0x08ee3d7a` y en `0x08fc7232`, y el juego carga la
   segunda. Parchear la primera -- la que devuelve cualquier busqueda -- no
   cambia un solo pixel.

Las tres estan tapadas ahora:

- `paleta.py hacer` parchea **todas** las copias del bloque por defecto.
  Escribir una copia que el juego no usa no hace nada malo (son bytes que
  nadie lee), asi que sale gratis y borra la clase de error entera en vez
  de pedir que se adivine.
- `paleta.py verificar` corre el boot con y sin el parche y decide por
  **cuanta pantalla cambio de forma NOTABLE** (delta de canal >= 24/255),
  no por cuantos pixeles difieren ni por el promedio. El promedio mezcla
  "cambio poquito en todos lados" (invisible) con "cambio muchisimo en un
  rincon" (visible pero chico). Con la metrica buena, el mod fallido da
  6,7% y no 94,8%.

### Que se puede modificar hoy (medido, no supuesto)

Se busco cada trozo de paleta y de VRAM vivas dentro de los 16 MB de ROM.

| Contenido | Se puede? | Por que |
|---|---|---|
| **Paletas** | **SI** | Guardadas sin comprimir. La del menu principal esta verbatim en `0x08eefcce`, 512/512 bytes iguales |
| Graficos (tiles) | No directamente | Cero trozos de los 98304 bytes de VRAM viva aparecen en la ROM: estan comprimidos. Se descomprimen por SWI del BIOS, que ya implementamos, asi que un parche RECOMPRIMIDO funcionaria -- falta un compresor LZ77 en `tools/` |
| Texto | No todavia | Ni una string del juego en ASCII en los 16 MB (se probaron "Sims", "Maxis", "Tutorial", "New Game", "Espanol"...). Otra codificacion o comprimido: es analisis aparte |
| Codigo | **No, y nunca** | Ya esta traducido a C y compilado. En runtime nadie lee esos bytes |

Ese ultimo punto es el que mas facil hace perder tiempo, porque falla en
silencio: el parche carga, no da error, y el juego se comporta igual. Por
eso el motor **lo avisa al arrancar**, con los limites reales de
`symbols/functions.csv` (461 rangos, 50766 bytes) que ahora emite
`gen_dispatch_table.py`. No es una heuristica.

Detalle real: un parche sobre codigo que todavia corre **interpretado** si
funciona (el interprete lee de la memoria viva). Pero es inservible como
base: en cuanto esa funcion se liftea, el mod se apaga solo.

### Herramientas

`tools/mods/paleta.py` automatiza el camino que funciona:

```
# 1. llegar a la pantalla y volcar su paleta
BOOT_INPUT_CSV=tools/trace/inputs/to_name_done.csv BOOT_FRAME_LIMIT=1000 \
BOOT_TRACE_OUT_DIR=/tmp/tr BOOT_TRACE_EVERY=900 ./build/test_boot.exe

# 2. de donde sale esa paleta?
python tools/mods/paleta.py buscar /tmp/tr/frame900_palram.bin

# 3. armar el mod
python tools/mods/paleta.py hacer 00ee3d7a --colores 240 --efecto rb \
       --salida rom/sims_mods.txt

# 4. SE VE?  (sin esto no esta hecho)
python tools/mods/paleta.py verificar rom/sims_mods.txt \
       --input tools/trace/inputs/to_name_done.csv --frame 900
```

Pantallas ya ubicadas: **titulo** en el frame 900 de `to_name_done.csv`
(paleta en `0x08fc7232`, con copia muerta en `0x08ee3d7a`); **seleccion de
idioma** en el frame 600 de `to_main_menu.csv` (`0x08eefcce`); **nombre del
Sim** en el frame 1200 de `to_name_done.csv`.

`buscar` compara banco por banco contra la ROM, y **extiende** cada bloque
encontrado hacia los bancos vecinos casi uniformes: buscarlos solos daria
miles de falsos positivos, pero pegados a un bloque ya ubicado su posicion
se deduce y solo queda comprobarla. Asi el bloque del menu principal pasa
de 192 a los 512 bytes reales. Efectos: `rb`, `gris`, `invertir`,
`tinte:R,G,B`.

Ningun archivo de mod se commitea (`.gitignore`): una paleta modificada
son datos de la ROM. Las herramientas si.

### Estado

146/146 tests (nuevo `test_mod`: parche que llega al bus, aviso de codigo,
texto con errores, IPS con RLE y truncado, ida y vuelta de guardado).

### Proximos pasos

1. **Que el usuario vea el mod de demostracion** (pantalla de titulo). Ya
   esta puesto y activo en `rom/sims_mods.txt`.
2. **Mods en el menu de ESC**, para prender y apagar sin editar el
   archivo. Con el aviso de que se aplica al reiniciar: un mod ya leido no
   se puede sacar en caliente.
3. **Compresor LZ77** en `tools/`, que es lo que destraba los mods de
   graficos -- el salto mas grande en lo que se puede modificar.
4. Los 130 de 132 funciones que la sesion real del usuario interpreto y
   siguen sin liftear.

## (2026-12-08) — Dos bugs del usuario: ventana que salta de monitor, y configuracion en dos archivos

El usuario reporto los dos con la duda de si eran bugs. **Los dos lo eran.**

**La ventana se iba a la otra pantalla al cerrar el menu.**
`menu_apply_live()` recentraba la ventana en cada salida del menu, aunque no
se hubiera cambiado nada -- y `SDL_WINDOWPOS_CENTERED` significa "monitor
0", no "el que estas usando". Ahora solo se toca la ventana si el tamanio
cambio de verdad, y se centra en el monitor donde ya esta.

**La configuracion no se guardaba.** No era el guardado: eran DOS archivos.
La ruta era relativa al directorio actual, asi que el `.bat` (que hace cd a
la raiz) y el doble clic a `build\sims_play.exe` leian archivos distintos.
Confirmado mirando el disco: habia uno en la raiz y otro en `build/`.

Ahora **los archivos del jugador se derivan de la ruta de la ROM**, igual
que el `.sav`, asi que no dependen de desde donde se lance. Los tres quedan
juntos en `rom/`:

```
rom/baserom.sav        la partida
rom/sims_config.ini    teclas y opciones
rom/sims_cheats.txt    cheats
```

La configuracion vieja **se migra sola** la primera vez (se copia, no se
mueve; la vieja se puede borrar). Verificado lanzando desde tres lugares
distintos: los tres usan el mismo archivo.

Y el juego ahora imprime la ruta absoluta al arrancar, para que "¿cual
archivo esta usando?" no requiera mirar el disco.

---


## (2026-12-08) — CONFIRMADO: el cheat de dinero infinito funciona

El usuario: *"probe y si estaba el dinero infinito, aunque gastara no
bajaba la cifra"*. El codigo GameShark `13003954 0000FFFF` que paso anda
tal cual, asi que la cadena entera (formato GameShark -> motor ->
escritura por frame) esta verificada contra el juego real.

Tambien reporto: *"aprete f11 para desactivarlo pero quedo igual"*. Dos
cosas, las dos de diseño:

- **F11 es el volcado de RAM, no el apagado.** Apagar estaba escondido en
  el menu, entre 26 filas. Ahora hay una tecla dedicada: **F9 prende y
  apaga TODOS los cheats de una**.
- **Apagar un cheat NO devuelve el valor viejo.** Deja de forzarlo, nada
  mas; el numero que ya quedo escrito sigue ahi hasta que el juego lo
  cambie. Con dinero infinito, apagar no te deja pobre: te deja con la
  plata y la posibilidad de gastarla. Ahora el aviso lo dice.

Y para que se vea de un vistazo: mientras haya cheats activos aparece
**`CHEATS N`** abajo a la izquierda. Solo si los hay.

**Teclas del emulador (6):** ESC menu, TAB turbo, P pausa, F12 captura,
F11 volcado de RAM, F9 prender/apagar cheats.

De paso se unifico la rutina de dibujar texto (estaba duplicada entre el
menu y los avisos sobre el juego, y la segunda copia vivia dentro de
`sdl_platform.c` donde no se podia revisar mirandola). Ahora las dos usan
`font_draw()`, y eso permitio ver el HUD renderizado sobre fondo claro
antes de entregarlo.

---


## (2026-12-08) — Buscador de memoria y codigos GameShark

El usuario pidio el buscador y paso un codigo real: *"Dinero ilimitado
(GameShark): 13003954 0000FFFF"*.

**Los codigos GameShark ahora se pegan tal cual** en `sims_cheats.txt`. Ese
se decodifica como "escribir 0xFFFF de 16 bits en 0x03003954". Soportados
los tres tipos de escritura directa (0 = 8 bits, 1 = 16, 2 = 32); los
**cifrados** (v3) se rechazan solos porque su direccion no cae en RAM.

**El buscador de memoria** esta partido en dos:

- En el juego, **F11** vuelca la RAM a `volcado_NNN.bin` (EWRAM + IWRAM,
  crudo). Funciona tambien **en pausa**, que es cuando mas sirve.
- `tools/analysis/buscar_memoria.py` compara volcados y filtra, guardando
  el estado en `busqueda.json`.

Dos caminos: si se ve el numero, `--valor N` en cada pasada; si no (una
barra de energia), `--todo` y despues alternar `--bajo` / `--subio` /
`--igual`, que es lo que descarta rapido.

Verificado con una busqueda completa sobre IWRAM real con un valor
escondido entre ruido: **147.456 -> 4.077 -> 1**, la correcta, con la
direccion verdadera comprobada presente despues de cada filtro.

**Sobre el codigo del usuario:** en un volcado real al frame 400,
`0x03003954` esta en cero junto con toda esa zona (el juego no la poblo
todavia). No confirma ni desmiente; eso se sabe jugando.

### Proximos pasos

Sin crashes conocidos pendientes. Abierto: mods (la capa de overlay de ROM
es natural porque todas las lecturas pasan por el bus; lo caro es el
analisis de donde esta cada cosa), exportar a otras plataformas (Fase 6,
Emscripten parece lo mas valioso), las ~130 funciones que la partida real
interpreta, los despachos a la zona de pila de IWRAM, y el alpha blending.

---


## (2026-12-08) — Cheats

El usuario pregunto si se podian agregar. Si, y encaja natural: todos los
accesos a memoria pasan por el bus.

**Como funciona.** `sims_cheats.txt` al lado del ejecutable
(`SIMS_CHEATS=<ruta>` lo cambia):

```
[Dinero al maximo]
activo = 1
02001234:32 = 999999
```

La DIRECCION siempre se lee en hexadecimal; el VALOR en decimal salvo que
lleve `0x` o `h`. Las escrituras se aplican **una vez por frame**, que es lo
que las hace servir: el juego recalcula sus variables todo el tiempo.

Aparecen en el menu (ESC) como filas al final, y se prenden con ENTER o con
las flechas. Al salir del menu se guarda que quedo activo y que no.

**Solo RAM**: EWRAM, IWRAM, paleta, VRAM y OAM. La ROM y los registros de
I/O se rechazan a proposito -- una direccion mal tipeada en I/O puede
disparar un DMA, y ese sintoma es indistinguible de un bug del emulador.

**Diagnostico incluido:** a los ~10 segundos el juego imprime cuantas
escrituras llevan hechas los cheats. Cero = apagado o direccion rechazada;
alto y sin efecto = la direccion esta mal.

### Lo que falta, y es lo que de verdad importa

**De donde salen las direcciones.** Hoy hay que saberlas. Dos caminos:

1. **Codigos de internet**: los de GBA son GameShark/Action Replay v3,
   cifrados. Haria falta implementar el descifrado.
2. **Buscarlas uno mismo**, estilo Cheat Engine: volcar la RAM, cambiar el
   valor en el juego, volcar de nuevo, quedarse con las direcciones que
   cambiaron como corresponde. Encaja con las herramientas que ya hay en
   `tools/` y no depende de nadie.

La segunda es la que hace los cheats auto-suficientes, y es el proximo paso
natural de esta linea.

### Proximos pasos del proyecto

Sin cambios en el resto. Ya **no hay crashes conocidos pendientes**. Las
lineas abiertas son: buscador de memoria para cheats; los 130 funciones que
la partida real interpreta (`traces/partida_interp.log`, cobertura y
velocidad, no bugs); los despachos a la zona de pila de IWRAM; alpha
blending (`BLDCNT=0x1042`); y las entradas espurias del CSV.

---


## (2026-12-08) — Los "4 crashes latentes" no eran crashes. Herramienta corregida y 7 funciones lifteadas

El usuario pidio cerrar los cuatro saltos de cola pendientes, que se le
habian presentado como *"los unicos crashes latentes conocidos y
localizados"*. **Esa afirmacion era mia y era falsa.**

### Lo que midio la primera consulta

`CheckAddress.java` sobre el proyecto de Ghidra existente (con `-process`,
sin tocar nada) dice que hay en cada destino:

```
0x0802C004  push {r4,r5,r6,lr}
0x08014834  push {r4,r5,r6,r7,lr}
0x0801600C  push {lr}
0x08047904  push {lr}
```

Los cuatro son **prologos de funcion**, no direcciones interiores. Y en el
C generado los cuatro despachos vienen precedidos de
`cpu->lr = <constante>`: son **`bl`, llamadas normales**.

Una llamada a una funcion real sin liftear es **correcta**: cae al
interprete, que la corre desde su prologo, y su `pop {pc}` vuelve al `lr`
que puso el `bl`. Por eso dos de ellas ya se habian ejecutado en la partida
del usuario sin provocar nada.

El bug de verdad (el crash "al entrar al bar") era un `b` a una direccion
INTERIOR, donde el epilogo compartido restaura un `lr` distinto del que el
interprete espera. Nada que ver.

### La herramienta gritaba lobo, y se arreglo

`audit_tail_jumps.py` buscaba "despacho a constante fuera de la tabla" y
llamaba a todo eso salto de cola. Ahora es
**`tools/analysis/audit_dispatch_targets.py`** y separa:

- **`bl` a funcion sin liftear** -- correcto; liftearla es cobertura y
  velocidad, no correctitud.
- **`b` a direccion interior** -- bug latente, con el `RANGE_OVERRIDES`
  sugerido.

El discriminador (el lifter emite `cpu->lr = <constante>` antes de un `bl`
y nada antes de un `b`) se midio sobre todo el codigo generado: las 7
llamadas tienen el `lr` exactamente 3 lineas antes y ninguna carece de el,
asi que la ventana de 8 lineas tiene margen.

### Lo que sí se hizo, y cuanto rindió

Se liftearon igual las cuatro, y como cada una llamaba a otra sin liftear
se siguio la cascada hasta cerrarla: **siete funciones nuevas**
(`0x08047904`, `0x0801600C`, `0x08014834`, `0x0802C004`, `0x080015BC`,
`0x0800D7E4`, `0x080479E4`), todas por `discover_and_lift.py`, todas
entrando limpio en huecos entre funciones conocidas y **sin agregar un solo
solape nuevo** al CSV (siguen siendo los 11 conocidos). 540 funciones.

La auditoria ahora reporta **cero en las dos categorias**: no queda ninguna
cola compartida mal traducida, ni ninguna llamada a constante sin liftear.

**Pero el rendimiento real fue chico, y conviene decirlo:** de las **132**
direcciones distintas que la partida real del usuario tuvo que interpretar,
esta tanda cubre **2**. Siguen 130.

### El próximo paso que esto dejó a la vista

`traces/partida_interp.log` -- el log de una partida REAL del usuario -- es
una lista medida de 132 funciones que el juego ejecuta de verdad y que
corren interpretadas. Es muchisimo mejor fuente de trabajo que la auditoria
de despachos, porque son las que el juego usa, no las que se pueden
descubrir leyendo el codigo generado.

Liftearlas es cobertura y velocidad (hoy no hay evidencia de que ninguna
este mal), y se hace una por una con `discover_and_lift.py`.

### Lección

Dos veces el mismo dia una herramienta de auditoria propia apunto al lugar
equivocado (la otra fue la metrica de "~16109 Hz"). El patron comun:
**la herramienta medía una proxy y se reportó la conclusión.** Antes de
convertir la salida de una herramienta nueva en una prioridad de trabajo,
verificar UN caso a mano -- aca hubiera costado una sola consulta a Ghidra.

### Otros pendientes (sin cambios)

1. Despachos a la zona de PILA de IWRAM (`0x03007160`, `0x03005E60`,
   `0x03002A20`): no abortan, pero ejecutar codigo desde la pila no puede
   estar bien. Sin diagnosticar.
2. Alpha blending: medido `BLDCNT=0x1042` (BG1 + sprites al 50/50).
3. El mezclador `FUN_03000b38` se automodifica; hoy coincidimos con el
   estado vivo (ver docs/HARDWARE.md).
4. Entradas espurias del CSV (`0x08015FDE/FF6/FFC/6002`) que ensucian el
   balance de pila.
5. Los 4 canales PSG sin implementar.

---


## (2026-12-08) — Mas opciones de configuracion; el tamanio de ventana ya no pide reiniciar

El usuario confirmo que el menu anda (*"pude cambiar los botones, la
resolucion y pude grabar y cargar dentro del juego"*) y reporto que el
tamanio solo tomaba efecto reiniciando el .exe. Arreglado: no habia motivo
tecnico. Lo unico que todavia pide reiniciar es prender/apagar el audio.

**Opciones nuevas:** pantalla completa, mostrar FPS, escalado nitido/suave,
velocidad del turbo (2x-16x), y tres teclas de emulador mas (turbo, pausa,
captura de pantalla). El menu paso de 15 a 23 filas y ahora **se desplaza**
siguiendo al cursor.

**Teclas por defecto:** ESC menu, TAB turbo (mantener), P pausa, F12
captura. ESC abre el menu SIEMPRE, aunque se reasigne.

**Las capturas salen en 240x160**, sin la escala de la ventana: sirven para
mirar pixeles y comparar contra hardware, que es como se verifica lo visual
en este proyecto.

### La leccion de esta tanda

Renderizar el menu a una imagen **y mirarla** encontro dos defectos que
ningun test de logica podia ver: una marca que chocaba con la columna de
valores, y una linea de ayuda que se cortaba contra el borde. De ahi salio
un test que mide cada texto contra el ancho real del panel. **Cuando algo
es visual, hay que verlo** -- y conviene dejar la forma de verlo
automatizada (`menu_render()` escribe en un buffer plano justamente para
eso).

### Proximos pasos

Sin cambios: el mas valioso sigue siendo **los cuatro saltos de cola**
(`python tools/analysis/audit_dispatch_targets.py`). **CORREGIDO mas abajo: cuatro de los
seis no eran crashes latentes sino llamadas normales a funciones sin
liftear.** Despues, los despachos a la zona de pila de IWRAM,
el alpha blending (`BLDCNT=0x1042`) y limpiar las entradas espurias del CSV.

---


## (2026-12-08) — Guardado en disco y menu de configuracion en pantalla

Con el juego ya jugable y confirmado, el usuario pidio *"un launcher para la
configuracion del juego, savestates y todo eso, ya que se cierra el juego y
no hay nada guardado, configuracion de botones, etc"*. Se hizo lo que
resuelve el problema real, y se dejo escrito lo que no se puede hacer.

### 1. La partida se guarda en disco

Era un hueco real: el chip EEPROM funcionaba desde la Fase 4 pero vivia solo
en memoria. Ahora se respalda en `rom/baserom.sav` (los 8 KB crudos del
chip, intercambiable con un .sav de mGBA/BizHawk). Se vuelca medio segundo
despues de que la rafaga de escrituras del juego termina, y al cerrar.
`SIMS_SAVE=<ruta>` lo cambia, `SIMS_SAVE=` lo desactiva. Detalle en
docs/DECISIONS.md.

### 2. Menu de configuracion con ESC

Remapeo de los diez botones, tamanio de ventana, audio on/off, volumen y
colchon. Se guarda en `sims_config.ini`, que el juego crea solo la primera
vez con comentarios explicando cada opcion.

Lo importante del diseno: **la logica y el DIBUJO estan fuera de SDL**
(`config.c`, `font.c`, `menu.c`), asi que se pueden probar. El menu se
renderiza a una imagen en un test y se mira -- descubrir que quedo ilegible
apretando ESC en el juego es el peor momento para descubrirlo.

Pausa el juego sin ningun mecanismo especial: mientras el menu esta abierto,
el hook de VBlank no vuelve. Es la otra cara del diseno que impide los
savestates.

### 3. Savestates: NO, y el motivo quedo escrito

El flujo de control del juego esta codificado en la recursion de C
(`func_08000000` nunca retorna, el frame se presenta a decenas de llamadas
de profundidad). Un snapshot necesitaria restaurar la pila nativa, que no se
puede en C portable. Las dos alternativas reales (correr el juego en su
propia pila, o repeticion acelerada del input grabado) estan evaluadas con
su costo en docs/DECISIONS.md.

### Proximos pasos

Sin cambios respecto de la entrada anterior; lo de arriba fue un desvio
pedido. El mas valioso sigue siendo **los cuatro saltos de cola que
quedan** (`python tools/analysis/audit_dispatch_targets.py`): son los unicos
crashes latentes conocidos Y localizados, y dos se ejecutaron de verdad en
la partida del usuario.

Despues: los despachos a la zona de pila de IWRAM, el alpha blending
(`BLDCNT=0x1042`), y limpiar las entradas espurias del CSV.

---


## (2026-12-08) — CONFIRMADO POR EL USUARIO: audio bien, mision del bar pasada, sin crashes

Reporte textual, con teclado fisico, que es la unica confirmacion que vale
en este proyecto: *"jugue varios minutos, pase la mision del bar e incluso
jugue mas alla y no hubo ningun crash ni error visual ni nada"*.

Eso cierra las dos cosas que se trabajaron hoy:

- **Audio**: suena bien. Eran tres bugs distintos -- el contenido del buffer
  (una entrada espuria del CSV cortaba la rutina que rebobina el DMA), el
  ritmo del anillo de SDL (arrancaba vacio), y codigo automodificante (el
  one-shot que programa el periodo real del reloj de muestreo).
- **El crash "al entrar al bar"**: el salto de cola del mezclador de Krawall
  traducido como llamada. El usuario paso ese punto exacto y siguio jugando.

Sobre el estado del proyecto: es el punto mas lejano que alcanzo nunca, y a
diferencia de reportes anteriores esta **confirmado por el usuario en la
sesion**, no inferido de que el proceso siguiera vivo. Arranque, idioma,
titulo, menu, creacion de personaje completa, jugabilidad con HUD, audio, y
al menos una mision completada.

### Proximo paso mas valioso

Los **cuatro saltos de cola que quedan** (`tools/analysis/audit_dispatch_targets.py`
los lista). Son los unicos crashes latentes conocidos Y localizados, y dos
de ellos se ejecutaron de verdad en la partida del usuario sin abortar:

```
func_08001b5c -> 0x0802C004      SE EJECUTO
func_08014b40 -> 0x08014834      SE EJECUTO
func_080157d0 -> 0x0801600C
func_0804511c -> 0x08047904
```

Para cada uno hay que delimitar la funcion que CONTIENE el destino -- no
sembrar el destino, que repetiria el error de "entrada espuria" arreglado
hoy -- y despues poner el `RANGE_OVERRIDES`.

Despues de eso, por orden: los despachos a la zona de pila de IWRAM, el
alpha blending (`BLDCNT=0x1042`), y limpiar las entradas espurias del CSV
que ensucian el balance de pila.

---


## (2026-12-08) — AUDIO CONFIRMADO POR EL USUARIO. Y un salto de cola traducido como llamada: el crash "al entrar al bar"

**El usuario confirmo que el audio se escucha bien.** Cierra el tema que
abrio esta sesion: eran tres bugs (contenido, ritmo y codigo
automodificante), y hoy la musica y los efectos suenan.

En la misma partida reporto un crash nuevo: *"estuve jugando artos minutos y
crasheo en la mision de recoger los pollos del tio Palurdete al entrar al
bar"*.

### El bat de grabar hizo exactamente lo que tenia que hacer

`traces/partida.log` traia el motivo y `traces/partida.csv` 25.430 filas de
input. Las dos ultimas lineas del log eran el diagnostico entero:

```
interp: 0x030007DC (arm) no esta lifteada -- se interpreta
scheduler_wait_vblank: REENTRADA detectada
```

### La causa

`0x030007DC` no es una funcion: esta **28 bytes dentro** de `FUN_030007c0`.
Son las dos variantes del mezclador de Krawall, con la forma clasica de
"cola compartida": dos entradas con prologos propios (una lee el parametro
en `+0x1e`, la otra en `+0x1f`) que terminan saltando a UN cuerpo comun.

El lifter emitia ese `b` como `dispatch_call(0x030007dc)` + `return`. Para
una llamada estaria bien; para un salto rompe en dos pasos: la direccion es
interior a otra funcion (no esta en la tabla, cae al interprete), y el
interprete corta cuando el PC vuelve al `lr` **que tenia al entrar** -- pero
la rutina **pisa `lr` como scratch justo antes del salto** (`add lr,r5,#1`).
Asi que el `bx lr` del epilogo no se reconoce como retorno y el interprete
sigue ejecutando el codigo del llamador, y del llamador del llamador, hasta
chocar con una guarda. Choco con la de reentrada de VBlank.

**Correccion:** al principio se atribuyeron a este bug las direcciones raras
del log (`0x03007160`, `0x03005E60`, `0x03002A20`, todas en la zona de PILA
de IWRAM). Medido: aparecen IGUAL antes y despues del arreglo, asi que son
un problema distinto y anterior. Siguen sin diagnosticar -- no abortan, pero
despachar a la zona de pila no puede estar bien. (`0x03007160` ya estaba
anotada como "vista una vez, sin investigar" desde hace sesiones.)

### El arreglo

Dos `RANGE_OVERRIDES` que abarcan el cuerpo compartido ademas de la entrada
alternativa, asi el salto queda dentro de la funcion generada y sale como un
`goto`:

```python
0x03000684: (0x03000604, 0x030006a4),
0x030008a4: (0x030007c0, 0x030008c8),
```

Verificado: los dos `dispatch_call` desaparecieron y quedaron
`goto L_0300061c` / `goto L_030007dc`. 142/142 tests.

### Herramienta nueva: `tools/analysis/audit_dispatch_targets.py`

Encuentra toda esta clase de una sola corrida (despachos a direccion
CONSTANTE que no es punto de entrada registrado). Sobre las 533 funciones
habia **seis**.

**Quedan CUATRO pendientes**, con el destino en codigo sin delimitar:

```
func_08001b5c -> 0x0802C004      SE EJECUTO en la partida del usuario
func_08014b40 -> 0x08014834      SE EJECUTO en la partida del usuario
func_080157d0 -> 0x0801600C
func_0804511c -> 0x08047904
```

Las dos primeras corrieron de verdad y NO crashearon, lo que encaja con el
mecanismo (solo explota si el `lr` que ve el interprete no es el de
retorno), pero son fragiles por construccion. Para arreglarlas hay que
delimitar primero la funcion que contiene cada destino con
`discover_and_lift.py` y recien despues poner el rango. **Es el proximo
paso mas valioso: son los unicos crashes latentes conocidos y localizados.**

### Sobre el repro

La secuencia grabada **no** reproduce el crash (test_boot completa los
56.000 frames). Era esperable: 15 minutos de juego son muy sensibles al
frame exacto de cada tecla. El valor del CSV estuvo en otra parte -- dice
cuales caminos se ejecutaron de verdad, y asi se supo que dos de los cuatro
pendientes son reales y no teoricos.

### Otros pendientes

1. **Despachos a la zona de PILA de IWRAM** (`0x03007160`, `0x03005E60`,
   `0x03002A20`): tres direcciones que el juego despacha y que caen entre
   0x03002000 y 0x03008000, donde vive la pila. No abortan y se repiten
   identicas corrida tras corrida, asi que no son basura al azar -- pero
   ejecutar codigo desde la pila no puede estar bien. Sin diagnosticar.
2. Alpha blending: medido `BLDCNT=0x1042` (BG1 + sprites al 50/50).
3. El mezclador `FUN_03000b38` se automodifica (8 palabras, el shift del
   indice de muestra pasa de `ASR #5` a `ASR #4`). Hoy coincidimos con el
   estado vivo; si el audio alguna vez suena raro de forma que dependa de
   la pista, mirar esto PRIMERO. Ver docs/HARDWARE.md.
4. Balance de pila: `0x08015FDE/FF6/FFC/6002` (+4) son las entradas
   espurias del CSV ya documentadas (etiquetas interiores de un `switch`);
   vale limpiarlas.
5. Los 4 canales PSG siguen sin implementar; ~127 funciones interpretadas.
6. La escala absoluta del volumen por canal sigue sin verificar contra
   audio real capturado.

---


## (2026-12-08) — CODIGO AUTOMODIFICANTE: la cola de cada buffer de audio no se leia nunca

El usuario: *"lo probe con el bat y sigue igual"*. Tenia razon. El arreglo
del buffer circular (entrada anterior) era real pero no era la causa de lo
que se oia.

### Tres cosas descartadas MIDIENDO antes de teorizar

1. **El emulador llega holgado:** 1600 frames en 8,6 s = 185 fps, tres veces
   el tiempo real. No es falta de CPU.
2. **SDL concede exactamente lo pedido:** 16384 Hz, 2 canales, bloques de
   512. No hay resampleo oculto. Quedo como diagnostico permanente en la
   primera linea del log.
3. **El buffer circular anda bien:** 45 s de juego real con
   `SIMS_AUDIO_STATS=1` dieron 0 re-cebados, 0 descartados, y 81
   correcciones de deriva en 662.528 cuadros (0,012%).

### La causa real

Entre dos rebobinados del buffer de mezcla se consumian **1074-1076
muestras, no 1104**. El buffer mide 1104 bytes por canal: la **cola de cada
buffer no se leia nunca**. Un salto en la onda cada 67 ms, 15 veces por
segundo.

El periodo lo fija `TM1CNT_L`, que el juego escribe DOS veces: `0xFBCD`
(1075) en `kraInit` y despues `0xFBB0` (1104, el largo exacto del buffer).
Nuestro build solo hacia la primera.

Y el motivo es bueno: el word que la ROM copia a IWRAM `0x0300004C` es
`ldr r0,[pc,#0x34]`, **no** el `bx lr` que hay ahi en runtime. El handler
del IRQ de Timer1 sigue mas alla de `0x0300004C`, programa el periodo real,
y **se escribe un `bx lr` encima para desactivarse**: un one-shot que se
apaga solo. Nuestro Ghidra se sembro desde un volcado de IWRAM tomado
DESPUES del auto-parche, asi que para nosotros esa cola no existia.

### La decision

Una recompilacion estatica no puede representar esto: la funcion C congela
una de las dos versiones del codigo, cualquiera que se elija. El interprete
si puede, porque lee cada instruccion de la memoria viva.

Asi que `0x03000004` se **omite de la tabla de despacho a proposito** y
corre interpretada. Mecanismo nuevo: `SELF_MODIFYING` en
`tools/lifter/gen_dispatch_table.py` (direccion -> motivo), del mismo estilo
que `RANGE_OVERRIDES`. **No es una limitacion que se tolera: es para esto
que CLAUDE.md pedia un interprete de respaldo desde la Fase 3.**

**Medido despues: el origen avanza exactamente 1104 bytes en cada
rebobinado, siempre** (antes alternaba 1072/1088).

### Lo que lo vigila

- `test_dispatch_table` verifica el invariante de verdad: toda direccion del
  CSV esta en la tabla O declarada automodificante, nunca las dos.
- `test_interp` tiene la forma exacta del patron real (un one-shot que se
  escribe `bx lr` encima), y se verifico que **falla** si se le pone al
  interprete una cache de instrucciones.

142/142 tests.

### Leccion del dia, que mordio tres veces

**Una metrica agregada puede verse sana con una senal patologica, o apuntar
al lugar equivocado por como se promedia.** Los "724 cruces por cero/seg"
eran el zumbido del artefacto; el "~16109 Hz" de `test_boot` sale de dividir
por frames sin audio; y "85,9% de muestras con senal" se veia bien mientras
se perdia la cola de cada buffer. Lo que sirvio las tres veces fue mirar
**una cantidad con un valor esperado exacto**: bytes entre rebobinados =
1104.

Y la tecnica que resolvio los dos bugs grandes del dia: **preguntarle a
BizHawk QUIEN escribe un registro** (`emu.getregisters()` dentro del
callback de `event.onmemorywrite`; en ARM R15 lee como PC+8). Dos veces
senalo la funcion culpable en una sola corrida.

### Proximos pasos

1. **Que el usuario lo escuche de nuevo.** El bat ya exporta
   `SIMS_AUDIO_STATS=1`, asi que `traces\partida.log` va a traer la linea de
   diagnostico cada ~10 segundos.
2. Si siguen los artefactos: muchos "sostenidos"/"re-cebados" = colchon
   chico (`SIMS_AUDIO_LATENCY=120`); muchos "repetidos"/"salteados" = deriva
   del reloj de la placa; ninguno de los dos = contenido.
3. **Nuevo en el balance de pila:** aparecieron `0x08015FDE/FF6/FFC/6002`
   con +4 bytes (65 retornos). Son las entradas espurias del CSV ya
   documentadas (NO son funciones, son etiquetas interiores de un `switch`)
   y ahora se alcanzan mas seguido porque el camino de audio avanza
   distinto. Vale limpiarlas.
4. Alpha blending: medido `BLDCNT=0x1042` (BG1 + sprites al 50/50).
5. La escala absoluta del volumen por canal sigue sin verificar contra audio
   real capturado.
6. Los 4 canales PSG siguen sin implementar; ~127 funciones interpretadas.

---


## (2026-12-08) — RITMO DEL AUDIO: el anillo arrancaba vacio, asi que cada bloque se vaciaba a mitad de camino

El usuario probo el audio ya arreglado: *"si bien ahora la musica y sonidos
se escuchan bien, pero no del todo bien, como un 80% se escucha bien, pero
la musica a veces tiene retrasos o saltos, como artefactos, como si tuviera
un poco de delay pero despues se ajusta, como que no suena limpio"*.

### Lo primero fue descartar la frecuencia

Medido: desde que el motor de sonido arranca (frame 28), el productor
entrega 431.543 cuadros en 1572 frames = **16396 Hz contra los 16384 Hz
nominales, 0,07% de desvio**. El ritmo estaba bien, el problema era otro.

**Trampa que mordio DOS veces el mismo dia:** el "~16109 Hz" que imprime
`test_boot` sale de dividir por TODOS los frames, incluidos los ~28 del
arranque sin audio. Otra metrica agregada apuntando al lugar equivocado
(la primera fue los "724 cruces por cero/seg" que resultaron ser el zumbido
del artefacto, no una onda sana).

### La causa

El anillo arrancaba **vacio** con el dispositivo ya andando, y las dos
puntas son a rafagas con granos distintos: el emulador entrega ~274 cuadros
de golpe cada 16,7 ms (corre el frame y duerme), y la placa pide un bloque
entero de una sola vez. Con el anillo en cero su nivel se queda pegado ahi:
**cada bloque se vacia a mitad de camino y sostiene la ultima muestra el
resto**. Eso es exactamente "un poco de delay y despues se ajusta".

### El arreglo, y por que se movio de archivo

Tres piezas: colchon con cebado (no se consume hasta juntar ~60 ms),
correccion de deriva proporcional y repartida (cuadros SUELTOS de 61 us,
inaudibles, en vez de tirar o sostener cientos de golpe) y re-cebado si el
anillo se vacia del todo por un hipo del sistema.

Pero lo importante del dia es esto: **la logica se saco de
`sdl_platform.c`, donde no se puede probar, a `src/platform/audio_ring.{h,c}`,
sin dependencia de SDL**, con `tests/platform/test_audio_ring.c`
ejercitandola con el MISMO patron de rafagas del juego real.

Valio de inmediato: **el test encontro dos bugs en el arreglo mismo**, antes
de que el usuario tuviera que volver a escuchar nada.

1. **Autoridad insuficiente.** Un cuadro fijo por bloque son 0,2% de
   autoridad sobre el ritmo. Alcanza para el 0,07% del emulador pero no para
   el reloj de la placa del usuario. Con autoridad insuficiente el nivel se
   escapa igual, nada mas que despacio. Ahora es proporcional al error, con
   tope del 1,5%.
2. **Los dos lados no son simetricos.** El disparo bajo era proporcional al
   objetivo (`target/2`), y para colchones chicos eso cae POR DEBAJO del
   tamanio de un bloque: el nivel bajaba a 491 cuadros con bloques de 512 y
   el anillo se vaciaba igual (10.000 sostenidos, 19 re-cebados en 2
   millones). Quedarse con latencia de mas es una molestia; quedarse corto es
   un hueco audible. El lado bajo ahora es un margen ABSOLUTO (bloque +
   rafaga); el alto sigue proporcional.

Medido despues, sobre 2 millones de cuadros y tres ritmos distintos:

```
ritmo exacto   nivel_min=1300  sostenidos=0  recebados=0  correccion=0,00%
-0,5% (lento)  nivel_min= 641  sostenidos=0  recebados=0  correccion=0,47%
+0,5% (rapido) nivel_min=1334  sostenidos=0  recebados=0  correccion=0,49%
```

Y se verifico que el test **falla** con el diseno viejo puesto de nuevo: 11
chequeos, incluido "750 cuadros sostenidos por falta de datos". Un test de
regresion que no se vio fallar no vale nada.

### Diales nuevos

- `SIMS_AUDIO_LATENCY=<ms>`: colchon, 60 ms por defecto. Subirlo si el
  sistema hace hipos, bajarlo si molesta el retardo.
- `SIMS_AUDIO_STATS=1`: imprime al salir cuanto hubo que corregir,
  sostener, re-cebar y descartar. **Para que un proximo "no suena limpio" se
  pueda medir en vez de discutir** -- si el usuario lo corre con esto y
  manda la linea, dice de una si es el colchon, la deriva o el contenido.

142/142 tests.

### Proximos pasos

1. **Que el usuario lo escuche de nuevo**, idealmente con
   `SIMS_AUDIO_STATS=1`. Si siguen los artefactos, la linea de stats dice
   donde mirar: muchos "sostenidos"/"re-cebados" = colchon chico (probar
   `SIMS_AUDIO_LATENCY=120`); muchos "repetidos"/"salteados" = deriva del
   reloj de la placa; ninguno de los dos = el contenido, no el ritmo.
2. Alpha blending: medido `BLDCNT=0x1042` (BG1 + sprites al 50/50).
3. La escala absoluta del volumen por canal sigue sin verificar contra audio
   real capturado (la relacion 100%/50% si es la documentada).
4. Fuga de pila de `0x030034B0` (+84): punto de entrada secundario ya
   documentado, pero ahora se llama mucho mas seguido.
5. Los 4 canales PSG siguen sin implementar; ~127 funciones interpretadas.

---


## (2026-12-08) — EL AUDIO SUENA: una funcion lifteada estaba cortada justo entre "apagar el DMA" y "volver a prenderlo"

El usuario habia probado el audio recien conectado y reporto: *"se escucha
horrible, unos pitidos, interferencias, silencios, nada de los sonidos y la
musica del juego"*. Lo dejamos apagado y esta sesion arranco por ahi.

### Lo primero fue descartar la hipotesis que teniamos anotada

Estaba anotado como sospecha nº1 que el mezclador tratara como **sin signo**
el byte del FIFO, que es una muestra **con signo**. Se descarto **leyendo el
codigo**: `fifo_pop()` ya castea a `int8_t` y `current_sample` ya es
`int8_t`. Dos minutos, cero corridas.

### La medicion que sirvio

`test_boot` ya reportaba el dato y no lo habiamos mirado: **solo el 5,7% de
las muestras tenia senal**. El resto estaba exactamente en el bias. Y el WAV
daba la estructura exacta del pitido:

```
corridas CON senal mas comunes: 8  (x1486)
corridas EN CERO mas comunes:   16 (x1160)
```

8 con senal + 16 en cero = periodo de 24 muestras a 16384 Hz = **682 Hz**.
Eso explica de una los "724 cruces por cero por segundo" que se habian
medido el dia anterior y se habian leido como "hay una onda de verdad": no
era musica, era el zumbido del artefacto. **Leccion: una metrica agregada
(RMS, cruces por cero) puede verse sana con una senal completamente
patologica; mirar la ESTRUCTURA temporal, no solo los promedios.**

### La causa

Volcando los bytes que entraban al FIFO junto con su direccion de origen:
**el origen del DMA nunca volvia al principio del buffer**. Trepaba
linealmente y, pasados los 1104 bytes del buffer de mezcla, leia lo que
hubiera despues en la EWRAM.

Sonda nueva, `tools/trace/sound_dma_probe.lua`, contra hardware real: el
motor **reinicia el DMA cada ~4 frames** (apaga y prende `DMA1CNT_H` y
`DMA2CNT_H`). Ese re-encendido es el UNICO rebobinado que existe -- el
controlador copia SAD a un registro interno justo al habilitar el canal.
Nuestro build: **1 encendido y 398 apagados** en 1600 frames.

Preguntandole a BizHawk **quien** escribe ese registro (`emu.getregisters()`
dentro del callback de escritura) salio `FUN_03000004` (IWRAM, ARM, 76
bytes). Y nuestra funcion C **terminaba en el primer `strh`**, el que
APAGA.

El culpable: una entrada **espuria** en `symbols/functions.csv`,
`03000024,THUMB,44`, que arrancaba a mitad de esa funcion ARM -- justo en el
`orr r1,#0x8000` que esta ENTRE el apagar y el prender -- y con el modo
equivocado. Ghidra no admite funciones solapadas, asi que el cuerpo quedaba
cortado ahi.

**Misma clase de bug que ya freno este proyecto cuatro veces: metadatos de
funcion mal puestos. Van cinco.** Ante cualquier sintoma raro, sospechar
PRIMERO de los limites y el modo de las funciones.

### Un segundo bug, independiente, que tambien hacia falta arreglar

`dma.c` hacia persistir el origen entre recargas escribiendo la direccion
avanzada **de vuelta en el registro SAD**. El hardware real nunca toca SAD:
avanza una copia **interna** que carga desde SAD al habilitarse el canal
(GBATEK). Con el bug, el valor del juego se perdia, asi que incluso con el
reinicio funcionando el rebobinado habria leido una direccion ya pisada por
nosotros.

El test que ya existia no lo atrapaba porque verificaba que el SAD
**avanzara**, y eso era cierto en los dos casos. Se agregaron dos
comprobaciones que si discriminan (que el SAD quede intacto, y que
re-habilitar rebobine) **y se verifico que fallan con el codigo viejo puesto
de nuevo** -- un test de regresion que no se vio fallar no vale nada.

### Y un tercero: el mezclador era mono y sumaba los dos canales

Con lo anterior arreglado aparecio recorte: el rango de salida se iba a
`0x018..0x3FC` (los topes del DAC son `0x000` y `0x3FF`). Medido,
`SOUNDCNT_H=0x9a0c`: este juego manda el **canal A solo a la izquierda** y
el **canal B solo a la derecha**. Son los dos lados de un estereo, no dos
voces que se suman -- y sumarlos da el doble de amplitud que cualquiera de
los lados reales. Ahora `audio_mix_output_lr()` saca los dos lados por
separado, y SDL y el WAV salen en estereo. **Cero muestras recortadas.**

### Resultado

```
antes:   5,7% de muestras con senal, rango 0x100..0x2FE, zumbido de 682 Hz
despues: 81,3% de muestras con senal, rango 0x100..0x2FE, 0 recortadas,
         1725 cruces por cero/seg, picos a media escala
```

141/141 tests. **El audio volvio a estar PRENDIDO por defecto**
(`SIMS_AUDIO=0` lo apaga).

**Lo que NO esta verificado: que suenen las notas e instrumentos correctos.**
Eso lo tiene que confirmar el usuario escuchando. El WAV para escuchar sin
jugar se genera con:

```
BOOT_FRAME_LIMIT=1600 BOOT_INPUT_CSV=traces/partida.csv   BOOT_AUDIO_WAV=audio.wav build/test_boot.exe
```

### Subproducto: la marca del motor de sonido quedo REABIERTA

Entender el streaming dio evidencia que **contradice** la conclusion de
Fase 1 (Sappy/M4A). Los reinicios del DMA caen en scanlines que van
**corriendo** frame a frame (L69, L75, L80, L86, L91...): un swap disparado
desde VBlank caeria siempre en la misma linea, asi que lo dispara el **IRQ
del Timer1**, cuyo reload es exactamente el largo del buffer en muestras.
Sappy/M4A reinicia desde VBlank y su frecuencia sale de una tabla fija que
**no incluye 16384 Hz**. Eso apunta a **Krawall**, que es lo que dice de
forma independiente `tsbodp`. Detalle y tabla de valores medidos en
`docs/HARDWARE.md`. No afecta al runtime (emulamos el hardware, no la
libreria).

### Proximos pasos

1. **Que el usuario lo escuche.** Es lo unico que falta para cerrar audio.
2. Alpha blending: medido `BLDCNT=0x1042` (BG1 + sprites al 50/50).
3. Fuga de pila de `0x030034B0` (+84, 22 veces en esta corrida): es el punto
   de entrada secundario ya documentado (entra a media funcion salteando el
   prologo), pero ahora se llama mucho mas seguido porque el camino de audio
   avanza de verdad -- vale confirmar que sigue siendo legitimo.
4. Los 4 canales PSG siguen sin implementar (sin evidencia de uso).
5. ~127 funciones corriendo interpretadas que convendria liftear.

---


## (2026-12-08) — HAY AUDIO: nadie lo estaba reproduciendo, y le faltaba el bias del DAC

El usuario confirmo que, despues del arreglo del flip, jugo varios minutos
sin crashes y con el personaje bien. Lo unico que reporto: *"no se escucha
nada de musica, pero eso ha sido desde siempre"*.

Resultaron ser dos cosas distintas, y ninguna estaba en la emulacion del
sonido en si.

### 1. No habia dispositivo de audio

`src/platform/sdl_platform.c` llamaba a `SDL_Init(SDL_INIT_VIDEO)` -- sin
`SDL_INIT_AUDIO` -- y en todo el proyecto no habia un solo
`SDL_OpenAudioDevice`. El runtime de audio (FIFO, timers, DMA; cerrado en
la Fase 4) venia funcionando y produciendo muestras correctas todo este
tiempo: **cada muestra se calculaba y se tiraba**.

Medido antes de escribir una linea de SDL: **1.089.893 muestras en 4000
frames = ~16.274 Hz**, practicamente los 16.384 Hz estandar del motor de
sonido. O sea que el pipeline entero ya andaba.

Lo que se agrego:

- **`audio_set_sample_hook()`** en `src/runtime/audio.c`: una muestra por
  tick real del reloj de muestreo (cada desborde de timer que consume un
  byte del FIFO). Va como hook registrable, igual que
  `bios_set_vblank_wait_hook` y `cycle_set_tick_hook`, por la misma razon:
  `audio.c` no tiene que saber que existe SDL, y los tests que no quieren
  sonido no pagan nada.
- **Salida SDL** en la capa de plataforma: buffer circular + callback. El
  manejo del desfase de ritmo es deliberadamente simple y esta anotado
  como tal: si el buffer se llena se descarta la muestra mas vieja, y si
  se vacia el callback repite la ultima en vez de meter un cero (que
  suena como un chasquido). No es resampleo de verdad.

### 2. Faltaba el valor de reset de SOUNDBIAS

Con el audio ya conectado, la primera medicion dio algo raro: el rango de
salida del DAC era **0x000..0x0FE**, cuando tiene que estar centrado en
0x200. Toda la onda pegada al piso, con la mitad negativa recortada contra
cero -- eso no suena a musica, suena a distorsion.

Causa: `SOUNDBIAS` (0x04000088) valia **0**. GBATEK: los bits 1-9 son el
nivel de BIAS y su valor de **reset es 100h**, o sea 0x0200 leyendo el
registro entero; ese offset es justamente lo que convierte las muestras
CON SIGNO del mezclador en el valor SIN SIGNO de 10 bits del DAC. Este
juego nunca escribe SOUNDBIAS -- se apoya en el valor de reset, como la
mayoria -- y nuestro `bus_init()` dejaba toda la I/O en cero.

Arreglado en `bus.c`, junto a los otros dos valores de reset que ya
estaban documentados ahi por la misma clase de motivo (KEYINPUT = 0xFFFF,
DISPCNT = forced blank). Despues del arreglo el rango es **0x100..0x2FE**,
centrado.

### Como se verifico sin oir nada

El audio es la unica parte del runtime que no se puede comprobar mirando,
asi que se agrego `BOOT_AUDIO_WAV=<ruta>` a `test_boot`: escribe las
muestras a un WAV con la misma conversion que usa la capa de SDL. Eso
permite medirlo y, sobre todo, que cualquiera lo escuche y lo compare
contra el juego real.

Sobre 66,5 s de audio generado:

```
  RMS por segundo:  5553, 1012, 112, 0, 5711, 1012, ... 9296, 6096
  pico absoluto:    16384 de 32767  (media escala, sin recorte)
  cruces por cero:  724 por segundo
```

La energia VARIA en el tiempo (pasajes fuertes, suaves y silencios), no
hay recorte, y hay una onda de verdad cruzando el cero -- no es ruido ni
una continua. Eso es lo que se puede afirmar objetivamente.

**Lo que NO se verifico**: que suenen las notas e instrumentos
correctos. Para eso hace falta escucharlo, o comparar el WAV contra una
grabacion de BizHawk con el mismo input.

### Nota sobre el mezclador

Sigue siendo **mono**: `audio_mix_output()` ignora los bits de habilitar
izquierda/derecha por canal de SOUNDCNT_H, como estaba documentado desde
la Fase 4. Tambien siguen sin implementarse los 4 canales PSG clasicos
(sin evidencia de uso en este juego). Ninguna de las dos cosas impide oir
la musica; quedan anotadas.

141/141 tests.

### Proximo paso

Que el usuario pruebe con sonido. Si quiere escuchar sin jugar, el WAV se
genera con:

```
BOOT_FRAME_LIMIT=4000 BOOT_INPUT_CSV=traces/partida.csv \
  BOOT_AUDIO_WAV=traces/audio.wav build/test_boot.exe
```

---

## (2026-12-07) — NINGUN SPRITE SE VOLTEO NUNCA: los bits de flip estaban en la posicion equivocada

El usuario jugo un buen rato sin un solo crash y reporto errores graficos
con el personaje: *"cuando el personaje camina a la izquierda se ve medio
crasheado el sprite, el de mi personaje y el del tio Palurdete"*.

Causa: en `src/runtime/obj_render.h`, el flip horizontal estaba definido
como el **bit 9** y el vertical como el **bit 10**. GBATEK ("OBJ Attribute
1") dice **bit 12** y **bit 13**; los bits 9-13 son el indice de
parametros AFINES, y de ahi salio la confusion. Efecto real: **ningun
sprite del juego se volteo nunca**, en toda la historia del proyecto.

Un personaje caminando a la izquierda se arma con varias piezas de OAM,
todas con flip horizontal. Sin voltear, cada pieza dibuja su contenido sin
espejar y el personaje sale partido en tiras con un hueco en el medio --
exactamente lo que el usuario describio.

### Por que el test no lo detecto, y como se arreglo eso

`tests/runtime/test_obj_render.c` tenia un caso de flip... que usaba
**las mismas constantes que el codigo** (`ATTR1_HFLIP | ATTR1_VFLIP`) y
probaba los dos flips **juntos**, comprobando solo la esquina opuesta en
diagonal. Con los dos bits en la posicion equivocada, el codigo igual los
veia activos y el test pasaba. **Un test que usa la misma constante que el
codigo no puede detectar que la constante este mal.**

El test nuevo usa los valores de bit LITERALES tomados de GBATEK, prueba H
y V por separado, y agrega una guarda de regresion explicita: poner los
bits 9 y 10 en un sprite NO afin no tiene que mover nada. Verificado que
el test nuevo falla 6 veces con el codigo viejo.

### La herramienta que lo encontro: aislar el renderizador

Comparar framebuffers contra BizHawk frame-por-frame no servia: medido,
con la partida del usuario las dos corridas divergen antes del frame 1000
(basta el desfase de animacion conocido), y despues el personaje ni esta
en el mismo lugar.

`tools/trace/render_real_state.c` rompe esa dependencia: carga en nuestro
bus la VRAM, la paleta, la OAM y los registros de PPU que el hardware real
tenia en un frame concreto (los registros los reconstruye
`ppu_state_at.py` desde la sonda, unica forma de conocer los write-only),
corre `compositor_render_frame()` sobre ESE estado y escribe el resultado.
Si el renderizador es correcto, tiene que dar la captura real -- sin
importar en que punto del juego este cada corrida.

Con eso, el diagnostico fue directo y cuantitativo. Para el objeto 6 del
personaje (16x32, tile 81, flip H) en el frame real 7500, prediciendo los
pixeles con las reglas del hardware:

```
                                      antes      despues
  pixeles del sprite correctos      68 (26%)   257 (100%)
```

Y el paso que lo cerro fue probar la prediccion **sin** flip: calzaba con
nuestra salida al **100%**, o sea que no estabamos volteando nada. Eso
convirtio "el sprite se ve raro" en "el bit de flip no llega".

### Lo que NO cierra: falta el alpha blending

La diferencia de pantalla completa contra el real bajo de 18018 a 17196
pixeles estructurales. Lo que queda es casi todo el terreno, y la causa
esta medida: en ese frame `BLDCNT = 0x1042`, o sea **efecto 1 (alpha
blending)** con target1 = BG1, target2 = OBJ y EVA=EVB=8 (mezcla 50/50).
El juego mezcla la capa de vegetacion con los sprites, y nosotros no
implementamos alpha (esta documentado como diferido en
`src/runtime/blend.h`: el compositor descarta el color de la capa de
abajo, asi que implementarlo es un cambio de estructura, no una formula
mas).

Visualmente el efecto es sutil -- las dos imagenes parecen pasto -- pero
numericamente cubre media pantalla. El usuario no lo reporto; queda como
el proximo item claro de fidelidad grafica, ahora con la configuracion
exacta medida en vez de "en algun momento hara falta".

### Otro hallazgo de la misma sesion

El chequeo de balance de pila ahora incluye al interprete, y eso destapo
tres fugas REALES en funciones interpretadas: `0x0801257C` (-40),
`0x080125C4` (-40) y `0x0801266C` (-68). Antes la culpa le caia a un
veneer `_call_via_rN` de 4 bytes. Sin investigar todavia.

141/141 tests.

### Proximo paso

Que el usuario vuelva a jugar y confirme que el personaje se ve bien
caminando a la izquierda. Despues, alpha blending.

---

## (2026-12-07) — EL JUEGO LLEGA A LA JUGABILIDAD REAL: creacion de personaje completa, carta de intro, y la pantalla de juego con HUD

Con la partida grabada del usuario como entrada, el arnes determinista
atraviesa **toda** la creacion del personaje y entra al juego:

```
f    0  escena  0   (vacia)
f   26  escena 12   seleccion de idioma
f  351  escena  3   logo de EA
f  565  escena  4   pantalla de titulo        fases 0,1,2,0,1,2,3
f  949  escena  5   menu principal            fases 0,1
f 1127  escena 19   menu en grilla            fases 0,1,2,6,3,8,9,4,10,11,5,12
                    (nombre -> personalizar -> personalidad)
f 2167  escena 25   carta de bienvenida       fases 0,1,2,3,4
f 2776  escena  1   scene_primary_step        <-- JUEGO
```

Verificado con capturas del framebuffer, no por inferencia:

- **f2200** muestra la carta en español, con el nombre que puso el
  usuario: *"¡Estás en SimValley, AAA! ... Tío Palurdete"*.
- **f3200** muestra la pantalla de juego: el Sim parado en un camino, el
  HUD completo (retrato, barras de necesidades, iconos de accion) y el
  reloj con hora y dinero.

Corrida de 6000 frames: **sin abortar**, estable en la escena 1, 49
funciones cubiertas por el interprete, y el unico desbalance de pila sigue
siendo el legitimo de `func_030034b0` (+84, punto de entrada secundario en
IWRAM).

### Como se llego: el ciclo cerrado de grabar-reproducir-arreglar

La grabacion del usuario (`tools\jugar_y_grabar.bat`) convirtio cada
crash en un repro determinista, y a partir de ahi cada iteracion fue
mecanica: correr, leer la ultima linea de stderr, arreglar, repetir.
Cuatro vueltas, todas la misma clase de cosa -- **funciones de la BIOS que
no teniamos**:

```
0x11  LZ77UnCompWram    -> implementada
0x14  RLUnCompWram      -> implementada (parametrizando la de 0x15)
0x12  LZ77UnCompVram    -> implementada (parametrizando la de 0x11)
0x0A  ArcTan2           -> implementada
```

Ninguna es una adivinanza: las cuatro estan documentadas en GBATEK con su
algoritmo exacto, y las dos de descompresion comparten decodificador con
las variantes que ya existian, diferenciandose SOLO en como escriben --
que es la diferencia real del hardware (VRAM no acepta escritura fiable de
un byte, asi que esa variante acumula de a 16 bits).

Dos detalles que valian la pena hacer bien:

- **La retro-referencia de LZ77 lee del DESTINO mientras se escribe.** No
  es un detalle de implementacion: cuando `disp + 1 < largo` la referencia
  se solapa consigo misma, y asi es como el formato expresa una
  repeticion. En la variante Vram puede apuntar a un byte que todavia esta
  en el acumulador sin volcar, asi que hay que devolver el pendiente en
  vez de leer memoria vieja.
- **`ArcTan2` usa el polinomio REAL de la BIOS de Nintendo** (GBATEK, y
  reproducido igual en las reimplementaciones abiertas), no una
  aproximacion propia. El juego usa el angulo para posicionar cosas en
  pantalla: un LSB de diferencia se ve como un pixel corrido respecto del
  hardware real.

Se mantuvo la disciplina del archivo: solo se implementa lo que tiene
llamador real confirmado. `Halt`/`Stop`/`IntrWait` generico y
`ObjAffineSet` siguen sin HLE porque siguen sin aparecer.

### Herramienta nueva

`BOOT_TRACE_EVERY=N` en `test_boot`: vuelca 1 de cada N frames. Un volcado
completo son ~500 KB por frame, asi que una corrida de 4000 frames son
~2 GB cuando lo que se quiere mirar son tres pantallas.

### Lo que esto NO cierra

- La escena 1 se alcanza y se mantiene estable 3200 frames, pero la
  grabacion del usuario termina en el frame 2532: **nadie probo todavia
  jugar DENTRO de la escena 1**. Que se vea el HUD no significa que
  responda.
- Quedan 49 funciones que corren interpretadas. Funcionan, pero cada una
  es una funcion real sin liftear: hay que agregarlas a
  `symbols/functions.csv` (el log de `RECOMP_INTERP_LOG` las lista en
  formato pegable). OJO: `0x08015FDE/FF6/FFC/6002` NO son funciones, son
  etiquetas interiores de un `switch` -- esas necesitan resolucion de la
  tabla de saltos, no sembrarse.
- `interp: 0x03007160 (arm)` aparece una vez y no se investigo. Esa
  direccion esta en IWRAM alta, cerca de la pila; puede ser una rutina
  copiada legitima o algo raro. Anotado.

141/141 tests.

### Proximo paso

Que el usuario juegue DENTRO de la escena 1 y vea si responde. Es la
primera vez que hay algo que jugar de verdad, y la grabacion queda
encendida: si aparece un crash, ya viene reproducible.

---

## (2026-11-26) — CRASH DE LA PANTALLA DE PERSONALIDAD RESUELTO: `mov pc` no es `bx`

El crash que el usuario encontro al confirmar la pantalla de personalidad
quedo cerrado, y el camino es un buen ejemplo de para que sirvio todo lo
construido hoy: la grabacion lo convirtio en repro determinista en dos
minutos, y el interprete de respaldo paso de ser infraestructura a ser la
pieza que mantiene el juego andando.

### El repro

`tools\jugar_y_grabar.bat` grabo la partida del usuario en
`traces/partida.csv` (397 filas, hasta el frame 2371) y su log. Corriendo
esa secuencia en `test_boot` el crash sale **identico**, con los mismos
tres mensajes:

```
interp: 0x08014834 (thumb) no esta lifteada -- se interpreta
interp: 0x08015FF6 (arm)   no esta lifteada -- se interpreta     <-- el problema
bios_swi: numero de SWI sin HLE implementado todavia: 0xEF        <-- donde murio
```

El `(arm)` es la pista: `0x08015FF6` esta DENTRO de
`scene_palette_menu_step`, que es Thumb. Interpretar Thumb como ARM es
decodificar basura, y la basura termino en un `swi` inventado.

### La causa: `mov pc, rN` no hace interworking, y el p-code no lo distingue

Leyendo los bytes de la funcion:

```
0x08015f78: 6800   ldr r0,[r0]        <- lee la tabla de saltos
0x08015f7a: 4687   mov pc, r0         <- NO es `bx r0`
0x08015f84: tabla: 5FC0 5FC6 5FCC 5FD2 5FD8 5FDE 5FE4 6006
                   5FEA 5FF0 5FF6 5FFC 6002 6006 6006   (todas PARES)
```

La tabla guarda direcciones **pares**, y eso es CORRECTO: en ARMv4T
`mov pc` ignora el bit 0 y deja el modo como estaba. Solo `bx` (y `blx`,
que no existe en v4T) hace interworking.

Nuestro `_mode_expr()` en `codegen.py` inferia el modo del bit 0 cada vez
que la instruccion enmascaraba el pc (`pc = X & 0xfffffffe`). El problema
es que **Ghidra traduce `mov pc,rN` y `bx rN` EXACTAMENTE igual**: los dos
emiten ese enmascarado seguido de BRANCHIND. Mirando solo el p-code son
indistinguibles, aunque su semantica de modo sea opuesta.

**Arreglo:** la regla ahora depende del MNEMONICO, que el p-code exportado
si trae (`INSN 08015f7a mov 2`). Solo `bx`/`blx` toman el modo del bit 0;
`mov pc`, `pop {pc}`, `ldm {...,pc}` y `add pc,rN` conservan el modo de la
funcion. Eso es literalmente la regla de ARMv4T.

Queda anotado en el codigo que este proyecto ya se habia quemado una vez
matcheando mnemonicos por texto (ver el comentario de SWI en
`_translate_op`): la diferencia es que `bx`/`blx` no llevan sufijos de
flags ni de direccionamiento, solo de condicion, que el `startswith`
cubre.

### Resultado, medido

El mismo repro, despues del arreglo: **termina los 3000 frames sin
abortar**. Y las fases dentro de la escena 19 muestran que el juego pasa
de largo el punto donde moria:

```
ANTES:   0 1 2 6 3 8 9 4 10  -> vuelve a 0 en f2467 y CRASHEA en f2468
DESPUES: 0 1 2 6 3 8 9 4 10 -> 11 (f2431) -> 5 (f2463)   <-- fases nuevas
```

El crash era exactamente al salir de la fase 10, que es lo que el usuario
describio como "al confirmar esa pantalla".

### El interprete haciendo su trabajo

Ahora el log dice:

```
interp: 0x08014834 (thumb) no esta lifteada -- se interpreta
interp: 0x08015FF6 (thumb) no esta lifteada -- se interpreta
interp: 0x08015FFC (thumb) no esta lifteada -- se interpreta
interp: 0x08015FDE (thumb) no esta lifteada -- se interpreta
```

Las tres ultimas son casos del `switch` que **Ghidra nunca desensamblo**:
solo se llega a ellos por la tabla de saltos, que no resolvio. El export
de p-code del rango salta de `0x08015ff4` directo a `0x08016006`. Sin el
interprete, cada una de esas tres habria sido un abort y una ronda de
investigacion; con el, son tres lineas de log y el juego sigue.

### Deuda que esto deja anotada

- **`0x08014834`** (`scene_palette_menu_adjust_selection`, 548 bytes) es
  una funcion de verdad que falta liftear: candidata directa para
  `symbols/functions.csv`.
- **`0x08015FDE`, `0x08015FF6`, `0x08015FFC`** NO son funciones -- son
  etiquetas interiores de `scene_palette_menu_step`. Agregarlas a
  `symbols/` seria repetir el error que genero las entradas basura de
  ayer. Lo que corresponde es resolver la tabla de saltos (que esta en el
  literal pool de la propia funcion, en `0x08015f84`, y se puede leer de
  la ROM) y sembrar esas direcciones como instrucciones del cuerpo, para
  que el `switch` de `codegen.py` las convierta en `goto`. Mientras tanto
  el interprete las cubre correctamente.

141/141 tests.

### Proximo paso

Que el usuario vuelva a probar con `tools\jugar_y_grabar.bat` y pase la
pantalla de personalidad. La grabacion queda igual, asi que si aparece un
crash nuevo mas adelante, ya es reproducible de entrada.

---

## (2026-11-26) — HITO: tres pantallas interactivas completas, confirmado por el usuario con teclado fisico

Reporte del usuario, despues del arreglo de la coordenada Y de los
sprites: **pudo poner el nombre, pasar a la pantalla de personalizar el
Sim y personalizarlo sin problemas, pasar a la pantalla de personalidad y
configurarla sin problemas, y al confirmar esa pantalla CRASHEO.**

Es con diferencia lo mas lejos que llego el proyecto. Hasta hoy el record
era llegar a la pantalla del nombre y que cualquier tecla rompiera.

### Lo que esto cierra

El arreglo de la Y de los sprites (entrada anterior) no era cosmetico:
tres pantallas enteras de menu pasaron de inusables a usables. Es
coherente con el alcance del bug -- todo sprite en la mitad inferior de la
pantalla era invisible, y los menus de este juego ponen ahi los prompts y
buena parte de la interfaz.

### Lo que falta: el crash al confirmar la pantalla de personalidad

Primer intento de reproducirlo con la secuencia determinista que ya
existia (`to_pers_input_es.csv`, 4000 frames): **no crashea**, pero
tampoco llega -- el indice de escena se queda en 19 desde el frame 1155
hasta el final. Esa secuencia fue armada para la pantalla del nombre y no
la pasa.

Util para orientarse: la tabla de escenas (`g_scene_phase_callbacks`,
`0x0805797c`, 12 bytes por entrada) leida de la ROM y cruzada con los
nombres de la decompilacion hermana da el mapa de pantallas, y el indice
vivo esta en `0x03004350`. El camino que recorre nuestra corrida es:

```
  f    0  escena  0  scene_phase_0_empty
  f   26  escena 12  scene_text_bank_step        (seleccion de idioma)
  f  191  escena  3  scene_timed_notice_step     (logo de EA)
  f  405  escena  4  scene_two_page_step
  f  789  escena  5  scene_default_menu_step     (menu principal)
  f 1155  escena 19  scene_palette_menu_step     (nombre del Sim)
```

### Herramienta nueva: grabar la partida del usuario

Armar a ciegas la secuencia de input para navegar tres pantallas de menu
cuesta decenas de corridas de prueba y error. Y el dato ya existe: el
usuario YA reprodujo el crash. Lo que faltaba era capturarlo.

- **`SIMS_RECORD_INPUT=<ruta.csv>`** en el build jugable
  (`src/platform/sdl_platform.c`): graba los botones frame por frame en el
  MISMO formato que consumen `tools/trace/inputs/*.csv`, `BOOT_INPUT_CSV`
  de `test_boot` y el arnes de BizHawk. Asi una sola partida del usuario
  queda como repro determinista para siempre, y ademas se puede alimentar
  igual a BizHawk para comparar contra hardware real.
  Hace `fflush` por fila a proposito: la partida que interesa grabar es
  justamente la que termina en un crash, y un buffer sin vaciar se pierde
  entero cuando el proceso muere.
- **`tools/jugar_y_grabar.bat`**: lanza el build jugable con la grabacion
  encendida y redirige stderr a `traces/partida.log`. Con doble clic, el
  motivo de un crash se perdia -- ahora queda en un archivo.

Verificado que graba (cabecera escrita, aviso por stderr) antes de pedirle
nada al usuario.

141/141 tests.

### Proximo paso

Que el usuario rejuegue hasta el crash con `tools\jugar_y_grabar.bat`. Con
`traces/partida.csv` en mano, el crash pasa a ser reproducible en
`test_boot` (con el chequeo de balance de pila y el log del interprete
activos) y comparable contra BizHawk con la misma secuencia.

---

## (2026-11-26) — TODO SPRITE EN LA MITAD INFERIOR DE LA PANTALLA ERA INVISIBLE. Arreglado: la pantalla ahora es EXACTA contra hardware real

Un `int8_t` de mas. La coordenada Y de un OBJ se leia con signo, cuando en
el GBA es **sin signo (0-255) y envuelve en 256**. Para `y >= 128` el cast
daba un negativo (y=144 → -112), el sprite se consideraba arriba de la
pantalla y se descartaba **entero**.

Resultado despues del arreglo, medido contra BizHawk con la misma secuencia
de input: **nuestro frame 1396 contra el real 1399 da CERO pixeles de
diferencia estructural, con un delta maximo de 1 por canal en toda la
pantalla.** Un delta de 1 es el redondeo de la expansion 5→8 bits del core
de BizHawk: nuestro render es exacto en BGR555.

```
                      dif. estructurales   delta maximo por canal
  antes del arreglo           262                   222
  despues                       0                     1
```

### Como se llego (y las dos hipotesis que hubo que descartar)

El sintoma era el prompt "(A) Selec." que faltaba abajo a la derecha en la
pantalla "Nombra al Sim".

1. **Hipotesis de las ventanas: DESCARTADA por medicion.** La franja que
   faltaba (y=138..158) coincidia exactamente con la que gobierna WIN1, y
   `src/runtime/window.c` era el modulo mas nuevo -- parecia el sospechoso
   obvio. Pero medido: en el frame 1399 el juego ya habia APAGADO las
   ventanas (`DISPCNT=0x1f40`, bit14 en 0, desde el frame 1234), asi que la
   ventana no estaba en juego. Ademas `WININ`/`WINOUT` coinciden con el
   real.
2. **Hipotesis de los registros de PPU: DESCARTADA por medicion.** Se
   amplio `tools/trace/ppu_feature_probe.lua` con los 8 registros de
   scroll (`BGxHOFS`/`BGxVOFS`, write-only, y un scroll distinto desplaza
   una capa entera sin que se note en VRAM) y se comparo todo contra el
   real: `DISPCNT`, `BG0CNT`..`BG3CNT`, `WININ`, `WINOUT`, `BLDCNT`
   (0x00ff), `BLDY` (0) y los scrolls -- **todos identicos**. PALRAM
   identica byte a byte, OAM 3 entradas de 128 (fase de animacion), VRAM
   118 bytes de 98.304 todos en tiles de OBJ.

Con todos los datos de entrada iguales y la salida distinta, el problema
tenia que estar en el codigo de render. El paso que destrabo fue **dejar de
razonar sobre conteos de pixeles y MIRAR**: recortando la zona y
ampliandola x4 se ve que la "pildora" azul de fondo SI la dibujamos, y lo
que falta es el contenido de ENCIMA -- o sea sprites. Enumerando los OBJ
que caen en esa caja aparecen dos, en **y=142 e y=144**, los dos >= 128.

### Por que sobrevivio tanto

Para el caso que uno prueba primero -- un sprite asomando por ARRIBA de la
pantalla (y=250) -- las dos interpretaciones dan el **mismo** resultado
visible, porque -6 y "250 envolviendo" producen las mismas filas visibles.
Solo difieren cuando el sprite cae de verdad en la mitad inferior. El test
de regresion nuevo cubre los tres casos (y=144, y=128 y el wraparound de
y=250), y se verifico que **falla con el codigo viejo** (2 de los 3 casos)
y pasa con el arreglado -- el caso del wraparound pasa con los dos, que es
justamente la razon de que el bug durara.

### Herramientas e infraestructura de esta tanda

- `traces/` en el disco D: (ignorado por git) para los volcados; el disco
  del sistema esta al 100% y cada corrida de 1400 frames pesa ~700 MB.
- `tools/trace/screen_to_png.py` (nuevo): nuestro framebuffer → PNG, para
  MIRAR. `png_decode.py` ya existia pero va al reves (PNG → RGB8, para
  hashes), y comparar hashes dice "difiere", no "que se ve".
- `tools/trace/ppu_feature_probe.lua`: + los 8 registros de scroll.

### Trampa de medicion, para no volver a caer

Comparar framebuffers contra BizHawk da **~32% de pixeles distintos por
defecto**, y asusta. El 82% de eso es un delta de 1 a 8 por canal que viene
de la correccion de color del core de BizHawk, no nuestro. **Comparar
primero PALRAM/VRAM/OAM (exactos o no), y filtrar los pixeles por delta
> 32 para quedarse solo con lo estructural.** Ademas, siempre buscar el
frame real que MEJOR calza antes de concluir: el desfase conocido de ~2-3
frames convierte un render perfecto en "1951 pixeles distintos" si se
comparan frames con el mismo numero.

### Alcance del arreglo

No es cosmetico ni local: afectaba a **cualquier** sprite dibujado en la
mitad inferior de la pantalla, en todo el juego. Lo que se verifico es
una pantalla; es razonable esperar que corrija cosas que ni sabiamos que
faltaban.

141/141 tests.

### Proximo paso

Que el usuario pruebe `sims_play.exe` con teclado fisico. Es lo unico que
confirma el resultado de punta a punta, y en este proyecto ya hubo un caso
de dar progreso por bueno sin esa confirmacion.

---

## (2026-11-26) — Verificacion visual contra hardware real: la pantalla del nombre se dibuja, y la unica falta real esta acotada a una franja

Con espacio de disco en `D:` (el disco del codigo fuente) se pudo hacer por
primera vez la comparacion completa contra hardware real de una pantalla
avanzada: volcados por frame de los dos lados, framebuffer incluido.

### Infraestructura

- **`traces/`** (ignorado por git) como destino de los volcados. El disco
  del sistema esta al 100%; una corrida de 1400 frames con
  `BOOT_TRACE_OUT_DIR` pesa ~700 MB, y hacen falta dos (la nuestra y la de
  BizHawk).
- **`tools/trace/screen_to_png.py`** (nuevo): convierte los
  `frameN_screen.bin` de nuestro runtime a PNG. El proyecto ya tenia
  `png_decode.py`, que va en la direccion contraria (PNG de BizHawk →
  RGB8) para comparar hashes -- pero comparar hashes dice "difiere", no
  "que se ve". Varias veces la unica forma de entender un bug de render
  fue abrir la imagen, y hasta ahora eso se hacia a mano.
- SaveRAM de BizHawk movida a `_backup_contaminated/` antes de la corrida
  de referencia (ver el riesgo ya documentado: BizHawk la persiste entre
  corridas y contamina silenciosamente cualquier comparacion de arranque
  limpio).

### Correccion a la entrada anterior

La escena 19 (`scene_palette_menu`) **no es la pantalla de
personalizacion**: es la pantalla **"Nombra al Sim"**, el teclado en
grilla. El nombre `palette_menu` de la decompilacion hermana se refiere a
un menu en grilla ("paleta" de opciones), no a colores. Las entradas
anteriores de hoy la llamaron "personalizacion"; es la del nombre.

### Lo que se ve

Nuestro frame 1399 y el real muestran la MISMA pantalla: barra de titulo
con "Nombra al Sim", el campo con el nombre, el teclado A-Z + digitos
completo, "Listo", y las figuras decorativas de los costados. El arreglo
del bit BG2 se confirma visualmente.

### Lo que falta, acotado con precision

El real muestra ademas, abajo a la derecha, el prompt **"(A) Selec."**.
Nosotros no lo dibujamos. Medido, no estimado:

- **32,08% de los pixeles difieren**, pero **el 82% de esa diferencia es
  de 1 a 8 por canal** -- un delta de color minimo y global. **PALRAM es
  identica byte a byte** en los 4 frames comparados, asi que ese delta NO
  es nuestro: es la conversion BGR555→RGB8 del core de BizHawk
  (correccion de color), un artefacto de la comparacion. Conviene tenerlo
  presente en cualquier comparacion futura de framebuffer.
- Lo estructural son ~2.200 pixeles con delta grande, **concentrados en
  las filas y=138..158**, y es PERSISTENTE (no parpadeo): en los frames
  1260, 1300, 1340, 1370 y 1399 difieren siempre ~1.560 de los 1.890
  pixeles de esa caja, con 19-20 colores del lado real contra 14 del
  nuestro.

### El dato decisivo: los datos estan, el compositor no los dibuja

- **PALRAM: identica.**
- **OAM: 3 entradas distintas de 128**, y las tres son intercambios de
  numero de tile por fase de animacion (las letras del campo), no el
  prompt que falta.
- **VRAM: 118 bytes distintos de 98.304 (0,12%), TODOS dentro de los tiles
  de OBJ** (`0x10800..0x10FFF`) -- otra vez los sprites animados.

O sea: la memoria de video, la paleta y los sprites coinciden con el
hardware real, y aun asi falta un bloque de pixeles en una franja
concreta. **El contenido esta; no lo estamos componiendo.**

La franja y=138..158 es justamente la que gobierna la ventana WIN1 (ver la
entrada del 2026-11-25 sobre ventanas del PPU: `WINOUT=0x003c` oculta
BG0/BG1 fuera de la ventana, y la franja medida entonces fue y=138..160).
`DISPCNT` vale `0x5F40` en los dos lados -- los 4 BG, OBJ y WIN1
habilitados -- asi que no es una capa apagada.

### Proximo paso

Comparar los registros de ventana (`WIN1H`/`WIN1V`/`WININ`/`WINOUT`) y el
scroll de las capas contra hardware real en esa franja. Son write-only en
hardware, asi que del lado real hace falta engancharlos con
`tools/trace/ppu_feature_probe.lua` (que ya existe y se hizo para esto);
del nuestro alcanza con `BOOT_WATCH_ADDRS`. La sospecha fuerte, por
descarte, es `src/runtime/window.c`: es el modulo mas nuevo y el menos
ejercitado, y es el unico que puede hacer desaparecer contenido que SI
esta en VRAM.

---

## (2026-11-26) — Las otras 4 funciones truncadas, corregidas y verificadas

Cerrada la deuda que quedaba anotada de la entrada anterior: las 4
funciones que Ghidra cortaba en el primer salto indirecto, por la misma
razon que `0x08027fd4` (el `bx rN` de un `switch` compilado).

```
0x0800201c  frame_decode_animation_commands    66 -> 388 bytes
0x0802ad1c  frame_apply_movement_contact       90 -> 220 bytes
0x0803a1a4  link_apply_received_events        128 -> 632 bytes
0x0803a41c  transition_record_event            82 -> 244 bytes
```

`RANGE_OVERRIDES` en `tools/lifter/lift_all.py` y el tamanio corregido en
`symbols/functions.csv`.

### El final del rango es el de las INSTRUCCIONES, no el de la funcion

Esto costo un intento y vale anotarlo, porque aplica a cualquier
`RANGE_OVERRIDE` futuro. El primer intento uso `inicio + tamanio_total`,
que es lo que calzaba exacto con el arranque de la funcion siguiente en
los cuatro casos -- parecia el criterio limpio. Resultado medido: dos de
los cuatro cuerpos terminaban en un **`push`** en vez de en un retorno.

La razon es que entre la ultima instruccion y el arranque de la funcion
siguiente hay un literal pool, y Ghidra tiene esa zona **sin analizar**
(su propia funcion termina antes, truncada), asi que `ExportPcodeRange` la
desensambla linealmente como si fuera codigo. Con el final puesto en la
ultima instruccion los cuatro cuerpos cierran bien. `0x08027fd4` no lo
sufrio porque ahi las dos medidas coinciden (no tiene literal pool al
final).

### Como se verificaron (sin confiar en la decompilacion hermana)

1. **Ninguna rama condicional se escapa del rango.** El lifter levanta
   `MalformedFunctionBoundaryError` si un `CBRANCH` salta afuera de los
   limites; los cuatro liftean sin error. Es un chequeo estructural fuerte
   y sale de nuestro propio p-code, no de la fuente externa.
2. **Los cuatro cuerpos terminan en un retorno real** (es el chequeo que
   atrapo el primer intento equivocado).
3. **El rango no solapa a la funcion siguiente** ni le clipea bytes.
4. **141/141 tests.**
5. **El reloj de ciclos del arranque es IDENTICO** a la corrida anterior
   en los 1184 VBlankIntrWait del camino español de 1400 frames.
6. El informe de balance de pila sigue mostrando un solo desbalance, el
   legitimo de `func_030034b0` (+84, punto de entrada secundario en IWRAM).
7. `DISPCNT` sigue llegando a `0x5F40` (frame 1207): el logro de la entrada
   anterior no se rompio.

El punto 5 dice algo importante y conviene no exagerar el resultado: **estas
4 funciones NO se ejercitan en el camino de input disponible hoy**. El
arreglo es estructural y preventivo -- elimina cuatro bombas de la misma
clase que la que acabo de costar seis niveles de investigacion -- pero no
produjo ningun cambio observable todavia. La verificacion en runtime
llegara cuando el juego las alcance, y el chequeo de balance de pila ya
esta puesto para avisar si alguna sigue mal.

### Lo que NO se toco, y por que

Las tres entradas basura que el switch mal traducido habia generado en
`symbols/functions.csv` siguen ahi: `0x0802822e`, `0x08015fc0`,
`0x0802816c`. Parecia una limpieza obvia, pero medido: **`0x0802822e`
recibe 2 llamadas C directas** desde otro codigo lifteado, o sea que no es
solo el `default` del switch de `0x08027fd4` -- es una cola compartida a la
que ademas se le entra con un `bl`. Borrarla cambiaria el comportamiento de
esos dos llamadores. Queda para una tarea propia, con su propia medicion.

Nota de entorno: generar volcados completos por frame (`BOOT_TRACE_OUT_DIR`)
cuesta ~600 MB por corrida de 1400 frames, y dos corridas llenaron el disco
(que ya venia al 99%). Para comparar dos builds alcanza con el reloj de
ciclos por VBlank y el CSV de `BOOT_WATCH_ADDRS`, que son unos pocos KB.

---

## (2026-11-26) — EL BIT BG2 SE ENCIENDE. La causa era que el lifter no entendia los `switch` compilados

`DISPCNT` ahora llega a **`0x5F40`** en el frame 1206 — el mismo valor que
medimos en hardware real. Antes se quedaba en `0x5B40`, sin el bit BG2.

### La herramienta

**`src/runtime/stack_balance.{h,c}`** — chequeo de balance de pila: toda
funcion lifteada tiene que retornar con `sp` valiendo lo mismo que al
entrar. El codigo generado llama a `stack_balance_enter()` al entrar y a
`stack_balance_leave()` en CADA camino de retorno (incluida la caida por
el final del cuerpo); lo emite `tools/lifter/codegen.py`.

Lo que hace que sirva de verdad es que **distingue al culpable de las
victimas**. Si A llama a B y B pierde 12 bytes, A tambien retorna
desbalanceada, y su llamador tambien, y asi hasta arriba: un chequeo
ingenuo reporta la cadena entera y no dice cual es la causa. Aca se lleva
la profundidad de llamada y se marca si algun callee ya quedo
desbalanceado durante ESTA invocacion; solo se reporta como CULPABLE la
funcion cuyo desbalance no se explica por un callee. El resto queda como
arrastre, sin ruido.

No aborta nunca, por una razon concreta: los puntos de entrada
SECUNDARIOS (una direccion lifteada que entra a media funcion, salteando
el prologo) ejecutan el epilogo sin haber hecho el `push`
correspondiente, asi que legitimamente devuelven `sp` mas alto. Informa y
deja que la persona lea la lista. Mismo criterio que `cycle_check_stack()`.

Se activa solo donde hace falta (`RECOMP_STACK_BALANCE`, definido en la
biblioteca `generated_funcs` del CMakeLists): los ~120 tests de funcion
individual compilan los `generated/*.c` por su cuenta, el header les deja
las dos llamadas en nada, y mantienen su comportamiento exacto de antes.

`tests/runtime/test_stack_balance.c` verifica la parte no obvia: que el
camino balanceado no genere ruido, y que en una cadena solo la funcion
cuyo propio cuerpo no cierra quede acusada -- con arrastre de uno y de dos
niveles, con el caso inverso (un llamador que pierde pila teniendo
callees sanos SI es culpable), con repeticion y con dos deltas distintos.

### Lo que encontro, en la PRIMERA corrida

```
func_030034b0  sp +84   punto de entrada secundario en IWRAM (legitimo)
func_0802822e  sp +12
func_08015fc0  sp +4
func_08027fd4  sp -12   <-- la causa
func_0802816c  sp +12
```

Los 12 bytes de `func_08027fd4` son exactamente la magnitud que la
investigacion a mano habia medido el dia anterior con gdb, despues de
bajar seis niveles desde el sintoma visible. La herramienta lo dio en una
corrida.

### La causa raiz: el lifter no entendia los `switch` compilados

`0x08027fd4` es `frame_scene_object_tick`, y su `bx r0` de `0x08027FFE` NO
es una llamada indirecta ni un tail-call: es un **`switch` de 59 casos**
cuyos destinos estan todos DENTRO de la misma funcion (confirmado contra
el `transfer_records` de la decompilacion hermana: `kind:
"bounded_switch"`, tabla de 236 bytes en `0x08028004`, `default_target:
0x0802822E`).

El heuristico de `BRANCHIND` lo clasificaba como "tail-jump que nunca
vuelve" y emitia `dispatch_call_mode(...); return;`. Eso esta mal de dos
maneras: el flujo nunca llega al epilogo, asi que **la funcion retorna sin
restaurar la pila** (los 12 bytes del `push {r4,r5,lr}`), y los destinos
se piden como si fueran funciones nuevas -- de ahi venian las entradas
basura `func_0802822e`, `func_08015fc0` y `func_0802816c`, que eran
etiquetas interiores y el `default` de un switch, no funciones.

**El arreglo no necesita resolver la tabla.** Si el destino del `bx` es la
direccion de CUALQUIER instruccion de esta funcion, es un salto interno y
se traduce como `goto`; si no lo es, se conserva exactamente el
comportamiento anterior. Se emite un `switch` de C sobre el destino con un
`case` por instruccion de la funcion, y un `default` que cae al despacho
de siempre. Eso preserva el tail-jump REAL de `FUN_0803a41c` (que despacha
a 13 handlers que viven en otras funciones) sin tocarlo.

Hacia falta tambien corregir el limite de `0x08027fd4`: Ghidra cortaba su
cuerpo en el primer salto indirecto (68 de 608 bytes), asi que los casos
del switch no estaban en el cuerpo para poder saltar a ellos. Los dos
cambios son complementarios. El final del rango (`0x08028234`, donde
empieza la funcion siguiente) se verifico contra nuestros propios bytes:
el cuerpo resultante cierra la pila en 0 y termina en un retorno real.

### La cadena completa, cerrada

El switch mal traducido perdia 12 bytes de pila por llamada → con la pila
corrida, el `pop {r4,r5,r6,r7}` leia desplazado y **`r5` -- que es
callee-saved -- recibia un `lr`** → el loop principal del juego hace
`r2 = [r5]` para leer `g_irq_context`, asi que leia de ROM y obtenia
`vblank_count = 0` → `elapsed` quedaba en 0, siempre menor que el periodo
de 2, y su `do/while` **no podia salir nunca** → dejaba de correr todo el
update de frame (`g_frame_allocation_epoch` clavado en 486) →
`scene_palette_menu_phase_0` dejaba de avanzar su contador en 28 → nunca
llegaba a 15, que es donde hace `display_enable_background(2)` → **BG2
nunca se encendia**. Seis niveles.

### Despues del arreglo (medido)

- De los 5 desbalances quedo **uno**: `func_030034b0` (+84), el punto de
  entrada secundario en IWRAM, que es legitimo. Los 4 de ROM eran todos
  sintomas del mismo switch.
- El contador de fase recorre 31 → 0 completo y la fase avanza a 1.
- `g_frame_allocation_epoch` sigue subiendo (0x1E4 → 0x286 en 1500
  frames): el update de frame ya no se traba.
- **`DISPCNT` = `0x5F40`** desde el frame 1206, igual que el hardware real.

141/141 tests.

### Deuda que queda anotada

Las otras 4 funciones que la auditoria contra la decompilacion hermana
marco como truncadas en el primer `bx` siguen sin `RANGE_OVERRIDE`. No
aparecieron en el informe de balance porque este camino de input no las
ejercita, pero son la misma clase de bug esperando. Los rangos ya estan
identificados (verificar contra nuestros bytes antes de aceptarlos, como
se hizo con `0x08027fd4`):

```
0x0803a1a4: (0x0803a1a4, 0x0803a40e)   link_apply_received_events       446b
0x0800201c: (0x0800201c, 0x08002196)   frame_decode_animation_commands  306b
0x0803a41c: (0x0803a41c, 0x0803a4fe)   transition_record_event          150b
0x0802ad1c: (0x0802ad1c, 0x0802adf4)   frame_apply_movement_contact     186b
```

Tambien quedan en `symbols/functions.csv` las entradas basura que el
switch generaba (`0802822e`, `08015fc0`, `0802816c`): ya no hacen falta y
conviene sacarlas, pero hay que confirmar primero que nada mas las use.

### Proximo paso

Que el usuario pruebe `sims_play.exe` con teclado fisico en la pantalla de
personalizacion: es lo unico que confirma que la pantalla se ve completa.
El framebuffer y `DISPCNT` ya coinciden con el hardware real, pero eso no
reemplaza verlo.

---

## (2026-11-26) — EL BIT BG2 RESUELTO HASTA LA CAUSA: una fuga de 12 bytes de pila corrompe `r5` y traba el loop principal

Dos cosas pasaron esta sesion. La primera cambia el ritmo del proyecto; la
segunda cierra casi toda la cadena causal del bloqueador.

### 1. Existe una decompilacion MATCHING de esta misma ROM

`DaBrown95/tsbodp` (MIT sobre sus aportes) apunta a SHA-1
`fb5662172fadebf4577f6f6f163741fc041c11e6` — **el mismo hash exacto** que
`docs/HARDWARE.md` ya tenia registrado. Verificado de primera mano:
16.777.216 bytes, game code `ASIE`, "(USA, Europe) (En,Fr,De,Es,It,Nl)".
Publica `config/rev0/rom-map.json` con **2.566 funciones**: nombre, modo
ARM/Thumb, limites (`body_rom_start`/`body_rom_end`,
`decoded_instruction_bytes`, `referenced_literal_bytes`),
`boundary_confidence` y la evidencia de cada una; mas `ram-map.json` (el
codigo que el juego copia a IWRAM al arrancar) y `build.json` (direcciones
de datos globales).

**Reserva que corresponde** (mismo criterio que ya se anoto para otros
repos hermanos): ese proyecto tambien es generado por IA, asi que no se le
da autoridad por si mismo. Pero aca la autoridad **es verificable**:
reconstruye la ROM byte a byte contra un SHA1 que comprobamos nosotros, y
cualquier limite que se importe se puede re-verificar contra nuestros
propios bytes. Se usa **con verificacion**, nunca a ciegas. Su codigo C no
entra a este repo (el nuestro se genera de la ROM); se usan nombres,
direcciones y limites como entrada de analisis.

**Auditoria de nuestros limites contra los suyos** (499 funciones de ROM):

- **0 diferencias de modo ARM/Thumb.** La curacion manual quedo limpia —
  tranquilizador, porque esa es la clase de bug que ya causo cuatro fallas.
- 470 de 477 comparables **coinciden exacto**. Las 428 "diferencias" de
  tamanio que aparecieron en la primera pasada eran de **definicion** (si el
  literal pool cuenta o no): 49 calzan con su `size` total y 421 con su
  `decoded_instruction_bytes`. No eran bugs.
- **7 desacuerdos reales**, y 6 son exactamente las 6 funciones de nuestro
  build que tienen un despacho indirecto: nuestro cuerpo **se corta en el
  primer `bx`**. Solo `0x08015f68` tiene `RANGE_OVERRIDE`; las otras 5
  siguen truncadas:
  `0x08027fd4` (68 vs 326), `0x0803a1a4` (128 vs 446),
  `0x0800201c` (66 vs 306), `0x0803a41c` (82 vs 150),
  `0x0802ad1c` (90 vs 186). La septima es `0x0801f680` `irq_vblank`
  (454 vs 342 instr + 120 literales).
- **2.072 de sus filas de codigo no estan en nuestro CSV** (1.045 con >= 64
  bytes de instrucciones). Tenemos 534; hay ~4x disponible.

Dato que **contradice** nuestra `docs/HARDWARE.md`: segun su
`target.json`, el compilador es `agbcc (gcc 2.9-arm-000512)` para la mayor
parte del codigo y **GCC 3.0.2 para la libreria de audio Krawall** — no
Sappy/M4A, que es lo que la Fase 1 habia cerrado como confirmado. Hay que
re-chequearlo; es relevante para la linea historica de "voz 8".

### 2. La cadena causal del bit BG2, de punta a punta

Herramienta nueva: **`BOOT_WATCH_ADDRS`** en `tests/runtime/test_boot.c`
— vuelca el valor de hasta 16 direcciones UNA VEZ POR FRAME a un CSV
(`BOOT_WATCH_OUT`), con el mismo formato que va a producir el probe de
BizHawk. Existe porque la forma de investigar que funciona en este
proyecto es "medir el mismo dato en los dos lados y buscar el primer frame
donde difieren", y hasta ahora el lado nuestro de esa medicion requeria
leer los volcados completos de `BOOT_TRACE_OUT_DIR`: 600 MB de archivos
para mirar dos bytes.

Lo que la medicion mostro, nivel por nivel (todo en una sesion, donde
antes cada nivel costaba una ronda):

1. **La condicion que buscabamos NO era un switch.** Su fuente lo dice
   directo: `scene_run_step_callback()` (= nuestro `func_08027e7c`) es
   `g_scene_phase_callbacks[g_scene_request.unknown_00].step`, y
   `scene_palette_menu_step` (= `0x08015f68`) hace `switch
   (g_scene_request.unknown_10)`. Son **dos indices**, los dos en IWRAM y
   directamente observables: `g_scene_request` esta en **`0x03004350`**
   (struct de 6 words: `unknown_00` en +0, `unknown_10` en +0x10), y la
   tabla de callbacks en **`0x0805797c`**. Tambien queda explicado el
   "`0x0804ccf0` ejecuta cero veces" que habia quedado sin entender: es
   `_call_via_r0`, un veneer de 4 bytes del compilador.

2. **Por que falta el bit BG2.** `scene_palette_menu_phase_0` es una
   maquina de estados por contador: en `timer == 31` prepara la entrada, en
   `timer == 30` configura ventanas y hace `display_enable_background(1)` y
   `(0)`, y **en `timer == 15` hace `display_enable_background(2)`** — el
   bit que falta. Nuestro contador va 31 → 30 → 29 → **28 y se congela**.
   Nunca llega a 15. El "caso del switch que no corre" era en realidad el
   callback que deja de ser llamado.

3. **Que se congela.** `g_frame_allocation_epoch` (`0x03004344`), que sube
   al principio de CADA llamada a `scene_step_request_handoff`, se clava en
   **486** en el frame 1177 y no vuelve a subir en 320+ frames. (Ese 486 es
   exactamente el numero que habiamos medido para `func_08027e7c` — cierra.)
   O sea: deja de correr TODO el update de frame, mientras las
   interrupciones de VBlank siguen normales. Eso explica el "se queda
   pegado" que reporto el usuario: la pantalla queda, el juego no crashea.

4. **Donde se traba.** El loop principal (`startup_game_entry`, nuestro
   `func_08025c0c`) es:
   `handoff(); do { wait_vblank(); elapsed = abs(vblank_count -
   previous_vblank_count); } while (elapsed < g_transition_frame_period);`
   Medido: `vblank_count` SIGUE subiendo cada frame y
   `previous_vblank_count` quedo clavado, asi que `elapsed` vale 3, 4,
   5... contra un periodo de 2 — el `do/while` **deberia salir**.
   Hipotesis descartada POR MEDICION: el puntero `g_irq_context`
   (`0x03004280`) esta intacto en `0x030042D0` todo el tiempo.

5. **La causa.** Con gdb, en el salto de vuelta del loop:
   `r0 (periodo)=2`, `r4=0x0300430C` (correcto),
   pero **`r3 (vblank_count leido) = 0`** y **`r5 = 0x08001179`**. `r5`
   deberia valer `0x03004280`; `0x08001179` es una direccion de retorno
   Thumb dentro de `frame_request_refresh` (`0x08001168`). O sea: **alguien
   piso `r5`, que es callee-saved, con un `lr`**. Entonces
   `r2 = [r5]` lee de ROM, `vblank_count` sale 0, `elapsed` queda en 0, y
   el loop no puede salir nunca.

6. **De donde viene.** `frame_request_refresh` llama a `frame_schedule`
   (`0x08000618`). Medido con gdb a la entrada y a la salida de esa
   llamada: **`sp` queda 12 bytes mas abajo** (`0x03007DD0` →
   `0x03007DC4`). Doce bytes es exactamente el `push {r3,r4,r5}` /
   `pop {r3,r4,r5}` que ese codigo usa para salvar r8–r10 (en Thumb-1 no se
   puede hacer `pop {r8}`). Con la pila corrida 12 bytes, el
   `pop {r4,r5,r6,r7}` lee desplazado y **`r5` recibe el `lr`**.

   **Pero la fuga NO esta en `func_08000618`:** se verificaron sus 7
   modificaciones de `sp` una por una (−20, −12, −4, +4, +12, +16, +4 = 0,
   balanceado), tiene un solo `return`, y la unica etiqueta de su epilogo
   (`L_08000880`) cae ANTES del restore completo, asi que no hay camino que
   lo saltee. Ademas su tamanio (648) coincide exacto con el de la
   decompilacion hermana. La fuga viene de un CALLEE, y no ocurre en todas
   las llamadas (si fuera en todas, con ~486 llamadas `sp` habria derivado
   ~5,8 KB; derivo 304 bytes en total, que es profundidad de anidamiento
   normal).

### Proximo paso

Encontrar cual de los callees de `frame_schedule` pierde 12 bytes de pila
pide una **herramienta, no otra corrida a mano**: un chequeo de balance de
`sp` a traves de cada llamada lifteada, que reporte la primera funcion que
no cierra. Es la misma clase de defensa que ya pago sola dos veces en este
proyecto (`cycle_check_stack`, que encontro el underflow del menu en una
corrida en vez de tres rondas de watchpoints). Candidatos directos a
revisar primero, porque sus limites ya estan confirmados como truncados por
la auditoria de arriba: `0x08002c98` y `0x080023e8` estan entre los
callees, y las 5 funciones truncadas siguen sin `RANGE_OVERRIDE`.

140/140 tests.

---

## (2026-11-25) — INTERPRETE DE RESPALDO: la pieza que el CLAUDE.md pedia desde la Fase 3

La cadena pantalla → DISPCNT → bloque sombra → switch → cabecera →
llamador venia convergiendo **un nivel por ronda**, y cada nivel costaba
una sesion de medicion contra hardware real. La causa de fondo de ese
ritmo es estructural, no de habilidad: cada vez que el juego salta a una
direccion que no esta lifteada, `dispatch_call()` **abortaba** — el juego
entero se detiene hasta que alguien encuentre, delimite y liftee esa
funcion a mano.

El `CLAUDE.md` ya pedia la salida en la Fase 3: *"Saltos indirectos... Si
la direccion no esta en la tabla, se registra en un log y se cae a un
interprete de respaldo. Esas direcciones se agregan luego a `symbols/`."*
Nunca se habia construido (`src/runtime/dispatch.c` lo admitia en un
comentario). Ahora existe.

### Que se construyo

- **`src/runtime/interp.{h,c}`** — interprete ARM7TDMI (ARMv4T) completo:
  todo el set ARM (procesamiento de datos con el barrel shifter entero,
  transferencias simples / de bloque / halfword-signed, SWP,
  multiplicacion corta y larga, B/BL, BX, SWI, MRS/MSR) y los 19 formatos
  de Thumb. Lo unico que no cubre es lo que el ARM7TDMI del GBA
  fisicamente no tiene (coprocesador, FPU): si aparece, avisa con
  direccion y encoding exactos y aborta — nunca sigue a ciegas.

  El retorno se detecta como lo detecta el hardware: la funcion volvio
  cuando el PC vuelve a valer el `lr` de entrada. Eso cubre los tres
  idioms reales de esta ROM (`bx lr`, `pop {pc}` y el idiom Thumb-1
  `pop {rN}; bx rN`) sin reconocer ninguno por patron — justamente el tipo
  de heuristica que ya rompio el menu principal esta misma sesion.

  Cuando el codigo interpretado hace un `bl` a una direccion que **si**
  esta lifteada, llama a la funcion lifteada en vez de interpretarla: el
  trabajo ya verificado se reusa y el modelo de ciclos no cambia de
  regimen a mitad de camino.

- **El modo ARM/Thumb ahora VIAJA con la direccion.** Era el obstaculo
  real: `dispatch_call()` recibia la direccion ya enmascarada, sin el bit
  0 que el hardware usa para elegir el modo en un `bx`. Adivinarlo mirando
  los bytes del destino seria exactamente la clase de suposicion que ya
  costo cuatro bugs en este proyecto. Solucion:
  `dispatch_call_mode(cpu, target, thumb)`, y `tools/lifter/codegen.py`
  emite el modo **exacto** en los dos casos posibles, sin heuristica:
    * si la instruccion enmascaro el bit 0 del pc (`pc = X & 0xfffffffe`,
      la firma de un `bx`), el modo es el bit 0 de X — igual que en el
      hardware, y vale tambien para `pop {pc}`/`ldm {pc}`, donde la
      direccion de retorno guardada ya lleva el bit correcto;
    * si no lo enmascaro (`mov pc,lr`, `add pc,rN`, una tabla de saltos),
      esas instrucciones no cambian de modo en ARMv4T, asi que el modo es
      el de la funcion que las contiene (que sale de la columna `mode` de
      `symbols/functions.csv`, no de una adivinanza).

- **El log que pide el CLAUDE.md**: cada direccion no resuelta se imprime
  UNA vez por stderr (deduplicada: a 60 fps inundaria la salida) y, con
  `RECOMP_INTERP_LOG=<archivo>`, se acumula en un formato pegable en
  `symbols/functions.csv`.

### Como se verifico (tres niveles, ninguno opcional)

1. **`tests/runtime/test_interp.c`** — instruccion por instruccion, con los
   encodings escritos a mano desde el manual. Cubre cada clase ARM y los 19
   formatos Thumb, y sobre todo los casos borde de donde salen los bugs
   silenciosos: `LSR #0` que en realidad significa 32, `ROR #0` que es RRX,
   shift por registro con cantidad >= 32, el carry **invertido** de la
   resta, r15 leido como pc+8 (ARM) y pc+4 forzado a palabra (Thumb), el
   `bl` de dos halfwords, los tres idioms de retorno y el cambio de modo
   ARM↔Thumb por el bit 0. Se comprobo ademas que el test SI falla cuando
   se le cambia un valor esperado (no esta pasando por vacio).

2. **`tests/runtime/test_interp_diff.c`** — test DIFERENCIAL contra el C
   lifteado de la misma funcion real de la ROM. **51 funciones comparadas:
   16 registros, los cuatro flags, la memoria entera y el reloj de ciclos,
   EXACTO, sin tolerancia.** La lista la elige
   `tools/lifter/gen_interp_diff_list.py` con criterio mecanico (no una
   lista curada a mano, que se convierte en "las que pasan"). Dos redes
   para no reportar nada falso: antes de comparar, la funcion se corre dos
   veces por el camino lifteado para confirmar que el oraculo se repite, y
   un watchdog corta las que no terminan con un estado inicial sintetico —
   las dos clases de descarte se cuentan e imprimen aparte.

3. **`tools/lifter/verify_interp_fallback.py`** — la prueba de punta a
   punta. Saca una funcion real del conjunto lifteado (lo que hace que sus
   6 llamadores pasen de una llamada C directa a `dispatch_call_mode()`),
   bootea 900 frames y compara contra el boot de referencia. Resultado:
   **con `0x080117d4` ejecutada enteramente por el interprete, los 5400
   volcados por frame (EWRAM, IWRAM, VRAM, paleta, OAM y framebuffer) son
   identicos byte a byte, y el reloj de ciclos coincide en los 774
   VBlankIntrWait.** El script restaura el repo pase o falle.

### Dos hallazgos que salieron de la verificacion

- **El lifter no cobra los wait-states de ROM de las cargas del literal
  pool en Thumb.** Ghidra representa la forma Thumb de `ldr rd,[pc,#imm]`
  como la lectura directa de un varnode RAM en vez de una operacion LOAD,
  y la rama de `codegen.py` que emite `cycle_mem_access_extra()` es la de
  LOAD. En la forma **ARM** de la MISMA instruccion Ghidra si emite un
  LOAD, asi que ahi si los cobra: la omision es **asimetrica entre modos**,
  lo que confirma que es un artefacto de la representacion y no una
  decision de calibracion. El hueco tiene dos partes de la misma raiz: 7
  ciclos por carga de 32 bits, mas 2 ciclos de la fetch siguiente (deberia
  ser N y no S, porque el acceso al dato rompe la secuencialidad del bus
  del GamePak).

  **Decision: el interprete ESPEJA al lifter, no lo "arregla".** Un solo
  modelo de ciclos con dos implementaciones identicas vale mas que dos
  modelos, uno de ellos mas correcto: el interprete existe para que el
  juego siga corriendo donde no hay codigo lifteado, y para eso tiene que
  correr a la MISMA velocidad. Un segundo modelo cambiaria el pacing justo
  en los tramos nuevos y sin verificar, en un proyecto cuyo problema
  abierto conocido es precisamente un desfase de frames. El hueco se MIDE
  sin cobrarlo (`g_interp_thumb_literal_extra`), que es el dato que la
  linea de calibracion necesita para cerrarlo contra hardware real.

- **Una asimetria real entre ARM y Thumb en el refill de pipeline.** Una
  rama condicional de Thumb se traduce como UNA sola rama de p-code hacia
  el destino, mientras que una instruccion condicional de ARM se traduce
  como una rama que SALTEA el cuerpo. El lifter cobra el refill en el lado
  que salta en cada caso, que son lados OPUESTOS. El test diferencial lo
  encontro como una diferencia de exactamente 2 ciclos por rama no tomada.

### Lo que NO resuelve

El interprete no es la solucion al bloqueador actual. Medido: con el camino
en español hasta personalizar el Sim (1500 frames), el interprete se usa
**cero veces** — las 534 funciones ya cubren ese camino. El bit BG2 que
falta (`08015fc6`, 0 de 131 ejecuciones) sigue siendo una condicion dentro
de `func_08027e7c`, no una direccion sin liftear.

Lo que cambia es el **costo de las rondas siguientes**: de ahora en mas una
direccion desconocida es una linea de log y el juego sigue, en vez de un
abort que detiene todo. Y los tres niveles de verificacion quedan como
infraestructura reusable.

140/140 tests.

### Proximo paso

Sin cambios respecto de la entrada anterior: encontrar la condicion dentro
de `func_08027e7c` que decide despachar a `0x08015f68` (2 veces contra 163
en hardware real), ver que dato lee, y comparar ese dato contra el real.

---

## (2026-11-25) — El caso que falta es `08015fc6`; el cuello de botella esta en `func_08027e7c`

Enganchando los 9 casos del switch en hardware real: **solo dos se
usan**, y la suma cierra con la cabecera.

| | REAL | NUESTRO |
|---|---|---|
| cabecera `08015f68` | 163 | **2** |
| caso `08015fc0` | 32 | 3 |
| caso `08015fc6` | **131** | **0** |

**`08015fc6` es el que falta** (casi seguro el que enciende BG2).

**Pero el cuello de botella no esta en el switch:** los argumentos de la
cabecera coinciden exacto en los dos lados y el llamador tambien.
Subiendo: `func_08025c0c` 1 vs 1, `func_08027cac` 646 vs 462,
`func_08027e7c` 646 vs 486, cabecera 163 vs **2**. O sea
`func_08027e7c` corre a ~75% pero **despacha solo 2 de 163 veces**: hay
una condicion adentro que casi nunca se cumple.

**Sin explicar:** el real ejecuta `0x0804ccf0` CERO veces, pero nuestro
camino a la cabecera pasa por ahi. Puede ser un veneer inocuo o una
pista.

**Proximo paso:** encontrar la condicion dentro de `func_08027e7c` que
decide despachar, ver que dato lee, y compararlo contra hardware real.

**Nota de metodo:** esta linea converge un nivel por ronda (pantalla →
DISPCNT → bloque sombra → switch → cabecera → llamador). Funciona pero
es lento; si sigue asi conviene evaluar el **interprete de respaldo**
que pide el CLAUDE.md, que convertiria estas divergencias en un log.

## (2026-11-25) — El bit BG2 faltante: es un CASO DEL SWITCH que no corre

Cadena completa, medida; falta el ultimo eslabon.

**Dos correcciones de medicion propias:** (1) "nuestro DISPCNT vale 0"
era artefacto de leer un proceso muerto -- vale `0x5b40`; (2) "solo lo
escribimos 10 veces contra 24" tambien engania, porque un watchpoint
dispara con los CAMBIOS, no con las escrituras: contando LLAMADAS,
**nosotros 1443 y el real 1471**, con el mismo llamador. El mecanismo de
escritura anda bien; difiere el VALOR.

**La cadena:**
1. Falta el **bit 10 (BG2)**: `0x5b40` vs `0x5f40`.
2. `DISPCNT` lo escribe cada frame `func_0800d3b0` desde un **bloque
   sombra** en IWRAM; el DISPCNT sombra esta en **`0x03002ef4`**.
3. Se construye bit a bit: `0x5840`(BG3) → `0x5a40`(+BG1) →
   `0x5b40`(+BG0). **El real sigue a `0x5f40`(+BG2) en el frame ~1210.**
4. Backtrace: `func_08015fc0` → `func_0801553c` → `func_0800d5c8` →
   `func_0800d68c`.

**Ultimo eslabon:** `func_08015fc0` es uno de los **casos del switch de
`0x08015f68`**. Ejecutamos los casos de BG3, BG1 y BG0; **no se ejecuta
el que enciende BG2**.

**Proximo paso (el barato):** enganchar la ejecucion de los 9 casos
(`08015fc0/fc6/fcc/fd2/fd8/fe4/fea/ff0`) en hardware real con
`shared_tail_probe.lua` y ver cual corre alla y no aca.

## (2026-11-25) — El render incompleto es UN BIT de DISPCNT (BG2)

**Correccion:** la entrada anterior decia que nuestro `DISPCNT` valia
cero. Era un **artefacto de medicion** (un `printf` de gdb tras un
breakpoint que nunca disparo, leyendo un proceso ya terminado).

Medido bien, con el compositor corriendo por frame:

```
NUESTRO: dispcnt=5b40  winin=3f00  winout=003c  w1h=00f0  w1v=8aa0
REAL:    dispcnt=5f40  winin=3f00  winout=003c
```

`winin`/`winout` **coinciden exacto** -- la implementacion de ventanas
es correcta. La diferencia es **un bit**: el 10 (`0x400`) = **BG2
enable**.

**Por que un bit borra media pantalla:** `w1v=0x8aa0` hace que WIN1
cubra solo las filas 138-160 (una franja abajo), y `WINOUT=0x003c`
oculta BG0 y BG1 fuera de ella. Sin BG2, en todo el area util quedan
solo BG3 y OBJ.

**Quien lo escribe:** las 10 escrituras de nuestra corrida salen de
`func_0800d3b0`. Nuestra secuencia termina en `0x5b40`; el real sigue a
`0x5c40`/`0x5f40` (24 escrituras contra nuestras 10). La funcion anda
-- falta la LLAMADA posterior con BG2 encendido.

**Proximo paso:** enganchar la ejecucion de `0x0800d3b0` en hardware
real (`shared_tail_probe.lua` con `STP_ADDRS`), contar llamadas y
argumentos en esas pantallas, y comparar con las nuestras.

## (2026-11-25) — Ventanas del PPU implementadas; la causa del render incompleto es otra (`DISPCNT = 0`)

Modulo nuevo `src/runtime/window.{h,c}` (mascara por pixel desde
`DISPCNT`/`WIN0H-V`/`WIN1H-V`/`WININ`/`WINOUT`), aplicada a fondos,
sprites y efectos de color. Alcance acotado por medicion: solo WIN1, una
escritura por frame en VBlank, sin animacion por scanline. OBJ-window
deferida con aviso. Test nuevo `test_window` con los casos de GBATEK y
los dos casos borde REALES del juego (`X1>X2` y `X2>240`). **138/138
tests**, y el logo de EA sigue coincidiendo exacto (sin regresion).

**Pero NO arreglo el sintoma.** Midiendo los registros en nuestro
runtime en la pantalla del nombre (frame ~1350):

```
NUESTRO: dispcnt=0000  winin=0000  winout=0000
REAL:    dispcnt=5c40  winin=3f00  winout=003c
```

**Nuestro `DISPCNT` vale CERO: la pantalla esta apagada.** El render
incompleto no es un problema del compositor — es que el codigo que
configura `DISPCNT` para esa pantalla no corre en nuestro runtime.

**Proximo paso:** enganchar las escrituras a `0x04000000` en hardware
real (la sonda de PPU ya las registra), ver desde que frame y con que
valor, y buscar quien deberia hacer esa escritura en el nuestro.

## (2026-11-25) — Camino en ESPAÑOL hasta personalizar; aparece el primer uso real de VENTANAS de PPU

El usuario aclaro que **prueba todo en espaniol**, y mi input
determinista caia en ITALIANO (una de las 5 pulsaciones de Abajo no
registraba). Corregido con `to_espanol6.csv` (6 pulsaciones): el titulo
ahora dice "LOS SIMS - TOMAN LA CALLE". Cadena completa en espaniol en
`to_personalizar_es.csv` y `to_pers_input_es.csv`.

**El crash al apretar botones en la personalizacion esta resuelto:** 18
funciones nuevas (516 -> 534), **9 caminos de input completan sin
abortar**, 0 avisos de pila, 137/137 tests, 534/534 lifteadas (100%).

**La guarda de "direccion de retorno" se activo DOS veces** en esta
ronda, las dos sobre `0x08016006`, impidiendo repetir el bug del
underflow. Investigandolo aparecieron mas casos del mismo bloque de
switch de `0x08015f68`; ahora hay **9 casos + la cabecera** registrados
en `RANGE_OVERRIDES`.

### LIMITACION ENCONTRADA, no resuelta: faltan las VENTANAS del PPU

Comparando contra hardware real con el MISMO input, las pantallas de
nombre y personalizacion **no se renderizan completas**: falta el
teclado en pantalla y buena parte de la UI.

Causa identificada: en esas pantallas el hardware real usa
`DISPCNT=0x5c40/0x5f40` (**WIN1 habilitada**) con `WININ=0x3f00` y
`WINOUT=0x003c`. **Nuestro compositor no implementa ventanas.**

Esto NO contradice la medicion del 2026-11-23 que las daba por no
usadas: aquella se hizo sobre las pantallas INICIALES (idioma, titulo,
logo de EA), donde efectivamente no se usan. Las pantallas profundas si.

**Queda sin establecer** si el render incompleto se explica del todo por
las ventanas faltantes o si ademas hay una regresion de esta ronda: el
mismo frame se veia completo antes de agregar las 18 funciones. Hay que
implementar ventanas primero y volver a comparar.

## (2026-11-25) — Se confirma el nombre y se entra a PERSONALIZAR EL SIM

El usuario reporto que se cortaba justo al darle a "Fatto". Resuelto.

Nuevo input `tools/trace/inputs/to_name_done.csv` (= `to_menu_select` +
escribir 3 letras + bajar 3 filas hasta "Fatto" + confirmar).
**24 funciones nuevas** (497 -> 521).

**La guarda nueva demostro su valor:** el loop se detuvo solo en
`0x08016006` avisando que es la **direccion de retorno de un `bl`**, no
una funcion. Sin esa guarda la habria sembrado y habria repetido
exactamente el bug del underflow que congelo el menu.

Investigando por que se pedia, aparecio un **bloque de despacho tipo
switch** en `0x08015f68`:

```
08015fc0: bl <handler>   ;  08015fc4: b -> 08016006
08015fc6: bl <handler>   ;  08015fca: b -> 08016006
...
08016006: pop {r0}       <- epilogo COMPARTIDO por todos los casos
08016008: bx  r0
```

Los casos son destinos legitimos de una tabla de saltos, pero no
funciones standalone: lifteados con su tamanio propio (6-10 bytes) el
salto al epilogo cae fuera y se emitia como `dispatch_call`. Resueltos
con lifting por rango hasta la cola (la cabecera `0x08015f68` incluida),
y **registrados en `RANGE_OVERRIDES` de `lift_all.py`** para que un
re-lift completo no los rompa. Es seguro: la cola esta DESPUES de la
entrada, no se saltea prologo (0 avisos de pila).

**Resultado: `test_boot` entra a la personalizacion del personaje** --
Sesso / Colore pelle / Pettinatura / Colore capelli / Maglia /
Pantaloni / Scarpe, con el Sim renderizado y el boton OK. **El nombre
en pantalla dice "AAA", que es exactamente lo que escribio la secuencia
de input** -- validacion de punta a punta, no solo "no aborto".

Los siete caminos completan sin abortar y con cero avisos de pila.
137/137 tests, 516/516 funciones lifteadas al 100%.

## (2026-11-25) — El teclado en pantalla del nombre responde

El usuario reporto que llegaba a la pantalla del nombre pero crasheaba
al mover el cursor. Mismo patron de siempre: `dispatch_call` ante
direcciones nunca catalogadas. **3 funciones nuevas** (494 -> 497),
todas por el loop automatico sin intervencion manual.

Nuevo input `tools/trace/inputs/to_name_entry.csv` (= `to_menu_select`
+ Derecha/Abajo/Izquierda en el teclado en pantalla).

**Verificado que el cursor se mueve BIEN, no solo que no crashea:** el
cursor arranca en `A` y termina en `N`, que es exactamente lo que pide
la secuencia (Derecha -> `B`, Abajo -> `O`, Izquierda -> `N`). 20
pantallas distintas entre los frames 2040 y 2980.

Los seis caminos completan sin abortar y con cero avisos de pila.
137/137 tests, 497/497 funciones lifteadas.

## (2026-11-25) — El menu responde y se puede ENTRAR A CREAR UN SIM

Confirmado por el usuario con teclado fisico: el menu ya responde a las
flechas, pero cualquier opcion elegida crasheaba. Resuelto.

Reproducido con `tools/trace/inputs/to_menu_select.csv` (= `to_title_start`
+ A en el frame 1050). Era otra vez el `abort()` de `dispatch_call` ante
direcciones nunca catalogadas: **24 funciones nuevas** descubiertas y
lifteadas (470 → 494), casi todas por el loop automatico.

Una necesito tratamiento manual: `0x0802816c` ramifica hacia adelante a
la cola compartida de `0x0802822e`, asi que se lifteo con
`--range-end 08028234`. Uso LEGITIMO del mecanismo de rango, a
diferencia del caso de `0x08000698`: aca la cola compartida esta
DESPUES de la entrada, no se saltea ningun prologo. El aviso de pila
confirmo que no hay desbalance (0 avisos).

**Resultado: `test_boot` entra a la creacion de personaje** — pantalla
"Nome del Sim" con el teclado en pantalla, el selector de avatar y el
boton "Fatto". Los cinco caminos completan sin abortar y con cero
avisos de pila. 137/137 tests.

**Guarda nueva en `discover_and_lift.py`:** rechaza sembrar una
direccion que sea la **direccion de retorno de un `bl` inmediatamente
anterior** (par BL de Thumb o `bl` de ARM en los 4 bytes previos). Es
exactamente el error que causo el menu congelado. Validada contra los
casos conocidos: objeta `0x08000698` (el bug real) y deja pasar las
funciones legitimas.

**Deuda latente anotada:** la guarda tambien marca `0x0802822e`, que
esta en el CSV desde el descubrimiento anterior. Es una cola compartida
a la que `func_080280f0` cae por fallthrough. Hoy no rompe nada (0
avisos de pila, menu animado), pero es de la misma familia y conviene
revisarla cuando se toque esa zona.

## (2026-11-25) — RESUELTO: el menu principal se anima

Era la heuristica de "retorno vs despacho" de `tools/lifter/codegen.py`.
Pedia DOS señales (`saves_lr` **y** `pop` desde `sp`) para emitir un
`return`. **El `saves_lr` sobraba** — el contraejemplo que lo motivo ya
lo rechaza la otra señal, porque ahi el LOAD no viene de `sp` — **y
hacia dano**: en un punto de entrada secundario, lifteado sin el
`push {lr}` de la funcion que lo contiene, el `pop {rN}; bx rN` final
se emitia como `dispatch_call(lr)`. Eso pedia la direccion de retorno
como funcion nueva, y sembrarla generaba un C que entra salteando el
prologo pero ejecuta el epilogo: underflow de pila.

Eliminadas las dos direcciones espurias que esto habia generado:
`0x08000698` (direccion de retorno de un `bl`) y `0x08001d4e` (etiqueta
interna de `func_08001ccc`: sin prologo, comparte su epilogo).
`func_08001ccc` vuelve a sus 242 bytes.

**470/470 funciones lifteadas (100%)**, 137/137 tests, los cuatro
caminos sin abortar y con **cero avisos de pila**. **El menu se anima:**
2 pantallas distintas donde habia 1, con la paleta alternando
`0x2d9/0x3ff` ↔ `0x3ff/0x2d9`, exactamente como el hardware real.

## (2026-11-25) — El underflow de pila es AUTOINFLIGIDO: `func_08000698` no es una funcion

Con el aviso de pila recien agregado, el punto exacto salio en UNA
corrida (antes costo tres rondas): breakpoint en
`cycle_report_bad_stack` + backtrace.

**`0x08000698` NO es una funcion: es la direccion de RETORNO del `bl`
de `0x08000694`**, dentro de un loop de `func_08000618`:

```
08000694: bl   0x08001CCC
08000698: adds r4,r5,#0     <- la direccion de retorno de ese bl
0800069c: bne  -> 0x0800068e
```

**Y la fuga la introduje yo en esta misma sesion:** se sembro
`0x08000698` como funcion y se lifteo con `--range-start 08000618`, asi
que el C generado entra por `goto L_08000698` **salteando los 3 `push`
del prologo pero ejecutando los 5 `pop` del epilogo**. Underflow en
cada llamada. El menu congelado es un bug autoinfligido de hoy, no
preexistente.

**Cadena que lo pide:** `func_080280f0` → `func_08001d4e` →
`dispatch_call(0x08000698)`. `func_08001d4e` deberia RETORNAR ahi, no
llamar: recupera un `lr` equivocado.

**Intento de correccion PROBADO Y REVERTIDO:** parecia que `08001ccc`
(242 bytes) se comia a `08001d4e`. Falso — con 124 bytes el lift falla
porque `08001ccc` SI ramifica a `0x08001daa`, dentro del cuerpo de
`08001d4e`. Comparten cuerpo de verdad (cola compartida). Revertido al
estado commiteado; 137/137, comportamiento identico. Hardware real
confirma que las dos son entradas legitimas: 600 ejecuciones de
`08001ccc` con `lr=0x08000699` y 475 de `08001d4e` con `lr=0x08000A2D`.

**Proximo paso:** hacer que `func_08001d4e` retorne en vez de despachar
a su direccion de retorno (probablemente necesita
`--range-start 08001ccc` y verificacion de balance de pila con
instrumentacion directa). Despues, BORRAR `0x08000698` del CSV.

**Guarda pendiente para el descubrimiento:** antes de sembrar, chequear
si la direccion es la de retorno de un `bl` inmediatamente anterior
(mirar los 4 bytes previos: si son un par BL de Thumb, no es funcion).
Mismo espiritu que el chequeo de modo agregado hoy; habria evitado todo
esto.

## (2026-11-25) — Underflow de pila: sospechoso DESCARTADO, y la fuga es una rafaga

**`_user_irq_handler` NO es el culpable.** El +20 que lo senalaba era
artefacto de medicion: la ventana del watchpoint empezaba DENTRO del
handler, capturando sus `pop` sin sus `push`. Verificado con
instrumentacion temporal en `irq_service()`: **0 llamadas
desbalanceadas** en 1300 frames (revertida; 137/137 tests).

**Correccion sobre la forma de la fuga:** no es sostenida de 52
bytes/frame, es una **rafaga de ~11 muestras consecutivas** (+0x34 cada
una) y despues `sp` queda clavado en `0x03008098`. O sea es un **evento
acotado en la transicion al menu**, no una funcion que pierde bytes
siempre. Candidato natural: el juego resetea/reacomoda la pila al
cambiar de pantalla y nosotros ejecutamos solo parte de eso.

**Sigue en pie:** `sp` fuera de IWRAM + el wrap silencioso del bus
explican que `r6` termine valiendo una instruccion (`0xe3811902`, primer
word de `FUN_03000024`). Esa parte esta confirmada.

**Proximo paso:** capturar `sp` + backtrace en las muestras 805-820 del
`swi 0x05` y ver que cambia entre la 806 (ultima estable) y la 807. La
pregunta correcta es "que pasa UNA vez al entrar al menu", no "que
funcion pierde bytes siempre".

## (2026-11-25) — Menu pegado: la causa es un UNDERFLOW DE PILA de 52 bytes/frame

La medicion **refuto la hipotesis anterior**: el 98,7% de los IRQ de
VBlank (1232 de 1248) SI se sirven en el punto de espera correcto
(`swi 0x05`); solo 16 vienen de `scheduler_tick`.

**Causa real:** midiendo `sp` en el punto de espera, que deberia ser
constante, se ve que **sube 0x34 (52) bytes por frame** a partir del
momento en que se entra al menu, hasta **cruzar el tope de IWRAM**
(`0x03008000`). Como el bus envuelve con modulo, los pops empiezan a
leer del PRINCIPIO de IWRAM, donde vive el codigo del driver de audio:
por eso `r6` pasa a valer `0xe3811902`, que es el primer word de
`FUN_03000024`. No era un puntero corrupto: era **una instruccion leida
como dato de pila**.

**Sospechoso principal:** `func_03001ba0` (`_user_irq_handler`), unico
con balance neto distinto de cero (+20) en la ventana trazada. Ya tuvo
su tamanio corregido una vez (318 → 296) y tiene un punto de entrada
secundario conocido (`0x03001c1c`).

**Proximo paso:** trazar `cpu->sp` sobre un frame COMPLETO con fuga
(entre dos `swi 0x05` de la zona afectada) y sumar el balance por
funcion. La ventana trazada dio +20 y la fuga es +52, asi que falta
cubrir el resto.

**Defensa que conviene agregar igual:** avisar (una vez) cuando `sp`
sale del rango valido de pila. El bus hoy lo envuelve en silencio;
un aviso habria hecho evidente este bug en segundos.

## (2026-11-25) — Menu pegado: acotado hasta el registro exacto (`r6`)

Backtrace completo. **Sin resolver**, pero la divergencia esta en una
linea. Cadena: `irq_service` -> `func_03001ba0` -> `func_0801f680` ->
`func_080117e4` -> `func_08011ae8` -> DMA inmediata que intercambia las
entradas de paleta 4 y 5.

`func_08011ae8` saltea todo su cuerpo si **el bit 1 del byte apuntado
por `r6`** esta en cero. Y `r6` llega corrupto: el valor correcto
(`0x03002244`) aparece en **17 de 515** llamadas nuestras y en **todas**
las reales; el resto es basura, incluidas dos palabras de instruccion
ARM usadas como puntero.

**NO es flujo de control** — los conteos calzan con el real (`f680`
1271 vs 1249, `117e4` 1271 vs 1278, `08011ae8` 527 vs 515). **Y nadie
en la cadena setea `r6`**: los tres tienen cero escrituras a `cpu->r6`.
Se hereda del codigo interrumpido.

**Pista:** `0x03002244` es literal en la ROM solo en `0x08045xxx`, el
codigo del menu. En hardware real ese valor sigue en `r6` cuando entra
el IRQ, porque el juego esta idle en su `VBlankIntrWait`. En el nuestro
el IRQ interrumpe en otro punto. Conecta con la brecha de timing y con
que `scheduler_tick()` puede servir IRQs desde cualquier punto.

**Proximo paso:** medir cuantas IRQ de VBlank se sirven desde el `swi
0x05` real vs desde `scheduler_tick()`, y comparar `r6` en cada caso.

## (2026-11-25) — El menu principal "se queda pegado": acotado, SIN RESOLVER

El usuario reporto que `sims_play.exe` llega al menu principal y ahi se
queda pegado (no crashea ni se cierra). **No esta resuelto**, pero el
sintoma esta medido y la causa localizada.

**Medido:** nuestra pantalla del menu es byte-identica durante 800
frames; la real cambia en cada muestra. NO es un cuelgue — la logica
sigue corriendo (EWRAM/IWRAM cambian, 1674 `VBlankIntrWait` en 1800
frames).

**Que se anima:** 129 pixeles (el texto del item seleccionado)
parpadeando. El juego **intercambia las entradas de paleta 4 y 5** cada
~10 frames.

**Causa localizada:** esa animacion es una **DMA inmediata a PALRAM**
que dispara el juego escribiendo `DMAxCNT_H`. Nuestro runtime hace 77 de
esas hasta el frame 900, 128 hasta el 1000, y **cero entre el 1000 y el
1300** — deja de pedirlas justo cuando el menu se asienta.

**Descartado por medicion:** alpha blending (no se usa; el `BLDCNT` real
es efecto 3, que si implementamos), OAM (el real tambien esta estatico
despues del frame 1000), VRAM, `BLDY`, que el motor de DMA este apagado
(hay 1 DMA a video por frame), y que falten los colores en la paleta
(estan).

**Proximo paso:** breakpoint en `dma_notify_cnt_write` filtrando destino
`0x05xxxxxx`, backtrace de las ULTIMAS llamadas antes del frame 1000, y
ver que condicion deja de cumplirse.

**Tecnica anotada:** `tools/trace/iwram_range_watch.lua` sirve para
CUALQUIER rango del System Bus, no solo IWRAM — se uso sobre OAM y
PALRAM sin escribir herramienta nueva.

## (2026-11-25) — EL JUEGO LLEGA AL MENU PRINCIPAL

**Confirmado por el usuario corriendo `sims_play.exe` con teclado
fisico:** llega a la pantalla de titulo, "se veia muy fluido y sin los
errores graficos que tenia antes", y ahi crasheaba al apretar Start.
Ese crash tambien quedo resuelto.

Reproducido de forma determinista (nuevo `tools/trace/inputs/to_title_start.csv`
= `to_espanol` + START en el frame 950). Esperar en el titulo sin
apretar nada NO crashea (1800 frames limpios); el crash era al apretar
Start, y era el `abort()` de `dispatch_call` ante direcciones nunca
catalogadas.

Resueltas 8 direcciones con el flujo existente. Dos necesitaron
intervencion manual, las dos de la misma clase de siempre:
- **`0x03000728`**: el loop automatico la sembro THUMB; tiene prologo
  ARM (`e92d4ff0`). Re-sembrada ARM, 152 bytes — y `0x03000728+152`
  cae exacto donde empieza la funcion siguiente.
- **`0x08000698`**: no es un inicio de funcion sino un punto de entrada
  SECUNDARIO dentro de `FUN_08000618`. Lifteada con
  `--range-start 08000618 --range-end 080008a0`. De paso quedo probado
  que `FUN_08000618` estaba sub-dimensionada (562 → **648** bytes), por
  un `CBRANCH` en `080007ee` que salta fuera de los 562 declarados.

**Defensa nueva en `discover_and_lift.py`:** chequea el prologo real
contra el modo pedido ANTES de sembrar, y se niega si se contradicen
(`--force-mode` para saltearlo). Para direcciones de IWRAM avisa que no
pudo chequear en vez de callarse. Esta clase de bug causo el bloqueador
historico del proyecto y volvio a aparecer dos veces en el loop de hoy.

**Resultado: `test_boot` llega al MENU PRINCIPAL** ("Crea un Sim /
Carica un Sim / Opzioni / Collegamento"), renderizando correctamente.
Es el punto mas lejano del proyecto — el record anterior era el splash
de Maxis. 137/137 tests; los cuatro caminos (sin input, `to_main_menu`,
`to_espanol`, `to_title_start`) completan sin abortar; determinismo
verificado.

## (2026-11-25) — FRAME 191 RESUELTO + logo de EA correcto + pantalla de título

**El camino español completa los 900 frames, pasa el logo de EA y llega
a la pantalla de título ("Premi START") — el punto más lejano al que
llegó este proyecto.** Confirmado volcando el framebuffer: frame 450 =
logo de EA, frame 880 = título.

**1. La fuga de 4 bytes era `func_030004b4` partida en dos.** Empieza
con `str lr,[sp,#-4]!` pero estaba declarada de 12 bytes, cortando antes
del resto de su cuerpo (que vivía en Ghidra como `FUN_030004c0`). El C
generado hacía el push y se caía del final sin popear. Corregido:
12 → **184 bytes**. Eso cierra toda la cadena: `func_08049f64` vuelve a
restaurar `r11` del slot correcto y el mixer nunca más recibe `r1 = 0`.

**2. Cinco funciones más descubiertas** con el flujo existente.
`0x03000434` necesitó re-sembrado manual (quedó en 4 bytes; real 120).
**Bug corregido en `auto_discover_loop.py`:** su `rebuild()` construía
solo `test_boot` pero corría `ctest` completo, así que
`test_dispatch_table` fallaba por desactualizado y el loop se detenía
siempre en la primera iteración con un falso "regresión real".

**3. Bug de color del logo de EA: CERRADO.** Eran 1153 píxeles negros
donde el real pone blanco. Causa: la paleta tiene una entrada con valor
`0xFFFF`, que en BGR555 es blanco puro (el bit15 no se usa) pero
coincide EXACTO con nuestro `BG_PIXEL_TRANSPARENT` — el renderizador la
tomaba por "no dibujar". Corregido enmascarando toda lectura de paleta a
15 bits (`BGR555_MASK`). **Ahora el logo coincide exacto con hardware
real en BGR555**; el residuo es solo el ±1 ya documentado de la
conversión 5→8 bits del volcado.

**137/137 tests**, tres caminos completan 900 frames, determinismo
verificado.

**Precisión de alcance:** esto es el arnés determinista llegando a la
pantalla de título, verificado por screenshot del framebuffer. NO es "el
juego es jugable" — eso lo tiene que confirmar el usuario con teclado
físico.

## (2026-11-25) — Frame 191: cadena causal completa, reducida a 4 bytes de pila

**La causa está acotada a una sola frase, verificada punta a punta:**
`func_08049f64` entra con `sp = 0x03007da8` y retorna con
`sp = 0x03007da4` — **pierde 4 bytes de pila**. Como esa función guarda
`r8`-`r11` en la pila (idiom estándar de Thumb, que no puede hacer
`push {r11}` directo), los 4 bytes de corrimiento hacen que su
`pop {r3,r4,r5,r6}` lea los slots equivocados y restaure `r11` desde el
slot del `r10` guardado, que vale 0. Verificado: el prólogo guardó
`r11 = 0x03007dd0` en `0x03007d90`, esa memoria sigue intacta, y el
epílogo igual restaura 0.

De ahí en adelante todo es consecuencia: `func_03001080` usa `r11` como
frame pointer, lee sus locales desde `0xFFFFFFE4`, obtiene 0, llama al
mixer con todo en 0, el mixer pasa `r1 = 0` a la rutina de limpieza de
buffer, y esa rutina es un do-while sin guarda de cero → 2^32
iteraciones → cuelgue.

El `add sp,#12` del epílogo se traduce bien, así que la fuga está en
otro punto del cuerpo de 1046 bytes. **Próximo paso acotado:** bisecar
`cpu->sp` por bloque básico dentro de `func_08049f64` hasta ver el
salto.

Detalle completo, incluidos dos errores de medición propios corregidos
(grepear direcciones NO sirve para ver si una instrucción se lifteó; y
`finish` dentro de un bloque `commands` de gdb rompe los conteos), en
`docs/DECISIONS.md` misma fecha.

## (2026-11-25) — Auditoría de `symbols/functions.csv`

Herramienta nueva: **`tools/analysis/audit_symbols.py`** (reproducible,
solo reporta, no modifica nada).

**Corrección de premisa importante: el lifter NO lee este CSV para
decidir modo ni tamaño** — usa el cuerpo y el `TMode` del proyecto de
Ghidra. Verificado: `func_03000024` está declarada THUMB y se lifteó
como ARM (bien), y `func_08000d94` tiene un `size_bytes` que corta su
epílogo y el C generado igual lo incluye. O sea auditar el CSV detecta
contabilidad desprolija, no bugs del lifter; para auditar lo que el
lifter ve hay que correrlo sobre el export de Ghidra (`--csv`). Esto
también precisa qué arregló el fix de "voz 8": el cambio en el CSV fue
contabilidad, **lo que arregló el bug fue re-sembrar en Ghidra**.

**Cero errores de modo** en las 458 entradas ni en el export de Ghidra:
el caso de `030009b0` era único. Resultado negativo, pero cierra una
línea de sospecha entera.

Dos solapamientos, ambos **legítimos** (puntos de entrada secundarios:
`03000024` dentro de `03000004`, `03001c1c` dentro de
`_user_irq_handler`). ~105 `size_bytes` que cortan el epílogo: deuda
cosmética, no afecta el lifting; su único consumidor real es el chequeo
de seguridad de `discover_and_lift.py`.

**Limpieza:** borrados 5 artefactos `tmp_*` de sondeos viejos del
proyecto de Ghidra. No son inocuos — hoy uno de ellos hizo medir
`030009b0` en 252 en vez de 260. Hallazgo lateral sin perseguir: hay un
prólogo ARM real en `0x03000728`, en un hueco de 152 bytes sin
reclamar; probablemente una función nunca catalogada.

137/137 tests, 0 regresiones.

## (2026-11-25) — "VOZ 8" RESUELTO: era un flag de modo ARM/Thumb

**El bloqueador principal del cierre está resuelto.**
`symbols/functions.csv` declaraba `030009b0` como THUMB; **es ARM**.
Decodificar 156 bytes de ARM como Thumb producía basura que terminaba en
un tail-call incondicional a una función espuria (`030004da`, que
arrancaba 2 bytes dentro de una instrucción ARM real), cuyo `0xff1e` —
en realidad la mitad baja de `bxne lr` — se leía como un `BL` Thumb
suelto con offset `0xe3c`. De ahí salían el salto a `0x03001c1c`, el
`r12` heredado y el `dispatch_call(0)`. **Los seis eslabones eran
artefactos de ese único flag.**

Confirmado por tres vías independientes: los bytes crudos (prólogo ARM
`e92d4ff0 = push {r4-r11,lr}`), hardware real (en 900 frames ejecuta
`030009b0` 903 veces pero `0x03001c1c` **cero** veces), y los registros
de entrada de nuestro runtime, que ahora coinciden exacto con los
reales. Detalle completo en `docs/DECISIONS.md` misma fecha.

Corregido: las 3 funciones de IWRAM con el modo mal (`030009b0`,
`03002900`, `03007390`) pasan a ARM; `030009b0` además 156 → 260 bytes.
Eliminadas una entrada espuria y una duplicada (460 → 458).
`func_030009b0.c` re-lifteada de 33 a 663 líneas, **sin un solo
`dispatch_call`**. **137/137 tests, 0 regresiones**; `to_main_menu.csv`
y el arranque sin input siguen completando 900 frames.

**Herramienta nueva: `tools/trace/shared_tail_probe.lua`** — engancha
EJECUCIÓN en hardware real y vuelca registros; direcciones configurables
por `STP_ADDRS`. Es la forma de contestar "¿hardware real pasa por acá, y
con qué registros?", y fue lo que destrabó esto.

**Bug nuevo destapado — investigado a fondo, SIN RESOLVER.** Con
`to_espanol.csv` el camino español ahora **pasa la confirmación de
idioma** y llega limpio al frame 190; en el **191** se cuelga.

Causa inmediata (corregida respecto de la primera impresión): NO es un
puntero basura. En las 162 llamadas a `func_03000afc` el puntero
`r0 = 0x0300115c` es correcto; lo que falla es **`r1 = 0`** (debería ser
`0x114`). El código real es un do-while sin guarda de cero, así que
`r1=0` da 2^32 iteraciones — hardware real haría lo mismo, o sea el bug
está en quien pasa el 0. El `0x1929559C` que se veía al principio es
`r0` después de millones de iteraciones, no su valor de entrada.

Acotado a: `func_03001080` (secuenciador) llama al mixer desde su sitio
2 (`0x03001104`) con `r0=r1=r2=0`; esos argumentos son locales de pila
que llena la función de ROM `func_080497f8`.

Verificado correcto y descartado (no repetir): el límite de
`func_03001080` (204 bytes); que `func_080497f8` se llame las 164 veces;
los globales del buffer (`[0x020008a0]` rota igual que el real,
`[0x020008ac]=1`); que el sitio 2 sea un camino legítimo (el hw real lo
usa 208 veces en 400 frames); el balance de pila de `func_030009b0`; y
**la hipótesis de que `[0x02001638]` valiera 0 solo en nuestro runtime —
se midió y el hardware real también lo tiene en 0.**

Detalle completo y próximo paso concreto en `docs/DECISIONS.md` misma
fecha.

## REABIERTO (2026-11-23) — primer bug del cierre, resuelto

El usuario decidió retomar el proyecto. Se hizo primero una revisión de
marco teórico y prior art (ver `docs/DECISIONS.md` misma fecha), que
reubicó el diagnóstico, y después se atacó el más acotado de los dos
bugs pendientes del cierre.

**RESUELTO: el bug de color reportado contra GBA física.** Era la
ausencia total de efectos de color del PPU (`BLDCNT`/`BLDY`) — no
existía ni un `#define` para esos registros en todo `src/`. Medido con
una herramienta nueva (`tools/trace/ppu_feature_probe.lua`, que engancha
las ESCRITURAS a 28 registros de PPU porque muchos son write-only en
hardware real): el juego usa `BLDCNT=0x00bf` (Brightness Increase) de
forma constante y rampa `BLDY` de 16 a 0 entre los frames 30 y 46, un
fundido de entrada desde blanco. Implementado en `src/runtime/blend.{h,c}`
más un buffer de identidad de capa en el compositor. **La pantalla de
selección de idioma pasó de 98,6% de píxeles distintos del hardware real
a 12,1%**, y ese residuo es fase de animación, no color. **137/137
tests**, 0 regresiones. Alpha blending queda deferido explícitamente
(este juego no lo usa; avisa una vez en vez de inventar color).

**Tres carencias de PPU descartadas POR MEDICIÓN**, no por suposición:
en 600 frames reales el juego no usa ventanas, ni mosaico, ni fondos
afines (modo de video siempre 0), y escribe los registros en VBlank, no
por scanline.

**Subproducto útil:** que nuestro frame 38 calce con el frame 40 real
mide el desfase acumulado en exactamente **2 frames de adelanto**, de
forma reproducible y sin instrumentar nada.

**Sigue abierto:** el crash de "voz 8" (ver abajo) y el logo de EA, que
no se alcanza sin confirmar el idioma. La hipótesis más fuerte para
"voz 8" ya NO es el modelo de ciclos sino un problema de límites de
función en IWRAM — el driver m4a comparte deliberadamente el epílogo de
otra función vía `BX`, un bug de lifter conocido y ya resuelto por un
proyecto hermano (detalle en `docs/DECISIONS.md` 2026-11-23).

## CIERRE DEL PROYECTO (2026-10-30)

**El usuario decidió cerrar el proyecto el 2026-10-30, tras varias
sesiones sin lograr destrabar el bloqueador principal.** Esta sección
es el resumen honesto del estado final — reemplaza cualquier
afirmación optimista de secciones más abajo (en particular el "HITO
2026-10-22" original, que estaba mal y se corrige explícitamente aquí
abajo). No se borra el historial de abajo porque documenta trabajo
real y verificado; solo esta nota de cierre tiene la última palabra
sobre el estado del juego en sí.

**Lo que SÍ está hecho y verificado, de forma sólida:**
- Fases 0–4 cerradas: verificación de ROM, mapa de memoria, análisis
  completo con Ghidra (460 funciones catalogadas en
  `symbols/functions.csv`), lifter ARM/Thumb→C (459/459 funciones
  traducen sin error), y los 9 subsistemas de runtime (bus, IRQ, DMA,
  timers, BIOS, PPU, input, guardado, audio) con tests propios.
- `test_boot` (arranque determinista sin ventana) llega hasta el loop
  principal de `main()` sin colgarse ni abortar por bugs del lifter —
  todos los bloqueos mecánicos reales (límites de función mal puestos,
  IRQ mal servido, etc.) encontrados en el camino fueron corregidos.
- **136/136 tests pasan.**
- Modelo de ciclos de CPU: tras 6 intentos documentados de modelar
  N/S real en el fetch de ROM (ver `docs/DECISIONS.md`, entradas del
  2026-10-30), el sexto cerró correctamente — verificado contra la
  implementación real y compilada de `gbarecomp` (puerto literal del
  algoritmo de mGBA), no a mano. El modelo de ciclos es ahora
  mecánicamente correcto para fetch de ROM con y sin buffer de
  prefetch.

**Lo que NO se logró — el bloqueador real:**
- **El juego NUNCA llegó a jugarse de verdad.** Una afirmación anterior
  en este mismo archivo ("HITO 2026-10-22: el juego SE VE Y SE JUEGA")
  estaba mal — se basó en evidencia poco confiable (automatización de
  teclado reportando "sigue vivo", que no es progreso real). Lo más
  lejos que se llegó, confirmado por el usuario corriendo el binario
  él mismo, fue a la pantalla de Maxis (una sola vez, con el idioma
  español) — **antes** del menú principal.
- **El bloqueador es el crash de "voz 8"**: `dispatch_call: direccion
  no resuelta: 0x00000000`, un salto a NULL dentro del mezclador de
  audio. La cadena causal completa está mapeada con precisión
  (`docs/DECISIONS.md`, múltiples entradas desde 2026-10-21): el
  asignador de canales de audio fuerza el canal 8 en cierto contexto,
  y el despacho termina saltando a una dirección inválida heredada de
  un registro que no corresponde. Ocurre **al confirmar el idioma**
  (no tras un rato de juego, como se creía antes) — es decir, bloquea
  el acceso al juego casi por completo, no es un detalle de pulido.
- **Causa raíz del crash: un desfase acumulado de ~2 frames** entre el
  arranque simulado y el arranque real (crt0 + 29 subsistemas de
  `main()` + escaneo de EEPROM) hace que el juego llegue a la decisión
  de audio que causa el crash 2 frames ANTES de cuando lo haría el
  hardware real — confirmado con BizHawk real: el mismo input, en
  hardware real, llega al mismo punto 2 frames más tarde, sin
  crashear. **El sexto intento de modelar N/S en el fetch (2026-10-30)
  descartó definitivamente que el timing de fetch de instrucción sea
  la causa de ese desfase** — el modelo de ciclos quedó verificado
  correcto y el desfase de -2 frames no cambió ni un ciclo. La causa
  real de esos 2 frames perdidos sigue sin encontrarse.

**Bugs nuevos, reportados por el usuario el 2026-10-30, sin
investigar:**
- Errores de color/paleta en los gráficos de selección de idioma y en
  el logo de EA — **confirmados contra hardware real** (GBA física del
  usuario, comparado screenshot a screenshot). En el logo de EA
  puntualmente: el cuadrante inferior-izquierdo de la esfera metálica
  tiene un parche negro que corta el degradado real (que en hardware
  real es un gris metálico continuo con un reflejo curvo). Se ve como
  un bug LOCALIZADO (paleta, sprite afín, o blending de una zona
  puntual), no un problema generalizado de la PPU — candidato más
  prometedor para retomar si alguna vez se reabre el proyecto, ya que
  es independiente del crash de audio y podría ser más simple de
  resolver.
- Posible regresión o fragilidad ya conocida en la pantalla de
  selección de idioma: el usuario reportó que, tras varias sesiones,
  ya no pasa de esa pantalla ("se queda pegado en las letras verdes"),
  cuando antes (una vez) el español sí había llegado hasta Maxis. No
  se confirmó si es una regresión real de código o la fragilidad ya
  documentada ("extremadamente sensible al frame exacto en que se
  confirma el idioma").

**Para quien retome esto en el futuro:** empezar por
`docs/DECISIONS.md` (registro completo y fechado de cada decisión e
intento, incluyendo los 6 intentos fallidos/exitosos de N/S en el
fetch — para no repetir ninguno sin verlos primero) y por la memoria
persistente de la sesión de Claude Code asociada a este repo si está
disponible. El código compila limpio, 136/136 tests pasan, y el
estado de todo lo demás (lifter, runtime) es sólido — el trabajo que
falta es específicamente: (1) encontrar la fuente real de los 2 frames
perdidos en el arranque (ya descartado: timing de fetch de ROM), o (2)
investigar los bugs de color nuevos, que podrían ser un punto de
entrada más fácil.

## Fase actual: Fase 5 — Primer frame y jugabilidad (arrancada, 2026-10-20)

**HITO (2026-10-22) — CORREGIDO 2026-10-30, ver la seccion "CIERRE DEL
PROYECTO" arriba: esta afirmacion estaba MAL, el juego nunca se jugo
de verdad.** Texto original, dejado sin borrar por valor historico:
"el juego SE VE Y SE JUEGA." `sims_play` (nuevo
target, `src/main_play.c` + `src/platform/sdl_platform.c`, SDL2 vía
FetchContent) abre una ventana real, corre `func_08000000` de punta a
punta y muestra la pantalla real de selección de idioma, animando en
tiempo real a 59.7275 Hz reales. Esto adelanta parte de la Fase 6
(plataforma) porque "jugar" lo requería — ver `docs/DECISIONS.md`
misma fecha para el detalle completo. Sin audio ni guardado a disco
todavía; la brecha de timing residual (~5.5%, ver más abajo) sigue sin
cerrarse del todo, así que puede haber glitches sutiles.

### Hecho

- **Decisión de arquitectura resuelta** (ver `docs/DECISIONS.md` para
  el detalle completo): el código lifteado ejecuta instantáneo (sin
  costo de ciclos modelado), y el hardware real (PPU/timers/DMA) solo
  avanza en los puntos donde el juego real le cede el control a la
  BIOS para esperar algo — de toda la familia Halt/Stop/IntrWait (`swi
  0x02-0x05`), solo `VBlankIntrWait` (0x05) tiene un llamador real
  confirmado en esta ROM. Confirmado además que esto ES el mecanismo
  real por el que el juego avanza su simulación un paso por frame (el
  slot de VBlank de la tabla de 13 sub-handlers apunta a la función de
  lógica de juego real, `FUN_0801f680`), no un atajo inventado.
- **`VBlankIntrWait` (`swi 0x05`) implementado**
  (`src/runtime/scheduler.c`/`scheduler.h`, nuevo módulo — primer
  subsistema de Fase 5): avanza PPU+timers línea por línea hasta el
  próximo VBlank real, sirviendo cualquier IRQ real pendiente en el
  camino vía la cadena completa (`irq_service()` → `_user_irq_handler`
  real → sub-handler real). Conectado a `src/runtime/bios.c` vía un
  hook registrable (`bios_set_vblank_wait_hook()`) para no forzar esa
  dependencia sobre los ~90 tests de funciones lifteadas que linkean
  `bios.c` sin necesitarla.
- **Hallazgo real durante el testing** (no un bug de este runtime,
  confirmado leyendo los bytes reales de la ROM): `_user_irq_handler`
  reescribe `IE` después de cada despacho con una máscara fija
  (`0x20F4`) que no incluye `VBlank`/`HBlank`/`Timer0`/`DMA0-3`/
  `Keypad` — un juego real necesita re-armar `IE` entre un frame y el
  siguiente. Detalle completo en `docs/HARDWARE.md`, sección
  "Controlador de IRQ".
- **Test real de punta a punta** (`tests/runtime/test_bios.c`,
  extendido — ahora condicional a 3 `.c` generados, mismo patrón que
  `test_irq`): espera real hasta línea 160, IRQ real disparado por
  `ppu.c` y servido por la cadena completa, `IF` ackeado de verdad,
  repetible frame tras frame, y el caso borde sin IRQ habilitado
  (llega igual a línea 160 sin colgarse). **133/133 tests en total**
  (mismo número que al cerrar la Fase 4 — se extendió un test
  existente, no se agregó uno nuevo).
- **Tabla de dispatch autogenerada** (`tools/lifter/
  gen_dispatch_table.py`, nuevo — segunda pieza de Fase 5): lee
  `symbols/functions.csv`, confirma qué direcciones ya tienen un
  `generated/func_<dirección>.c` real, y escribe
  `generated/dispatch_table.c` (gitignored, hay que correr el script
  localmente) — una implementación COMPLETA de `dispatch_call()`
  (390/390 en esta ROM) que CONVIVE con la tabla chica a mano de
  `src/runtime/dispatch.c` sin reemplazarla (esa la siguen usando los
  ~90 tests de funciones individuales que no necesitan las 390). Nueva
  función `dispatch_is_registered(addr)` permite verificar la tabla
  sin ejecutar ninguna función. **Test nuevo**
  (`tests/runtime/test_dispatch_table.c`): confirma las 390/390
  direcciones de `symbols/functions.csv` registradas, leyendo ese CSV
  en tiempo de ejecución. **134/134 tests en total.**
- **Primer intento real de boot completo** (`tests/runtime/
  test_boot.c`, nuevo, exploratorio a propósito — tercera pieza de
  Fase 5): ejecuta `func_08000000` (entry point real) de punta a punta
  con el bus/DMA/IRQ/timers/PPU/BIOS reales y las 390 funciones
  linkeadas. **Confirma que funciona hasta una profundidad real
  considerable** (el memcpy real ROM→IWRAM/EWRAM, `main` con sus 29
  funciones de inicialización, varias funciones reales encadenadas más
  allá) antes de encontrar el primer bloqueo real.
- **Primer bloqueo RESUELTO: bug real de hardware en `save.c`.** El
  loop en el que se colgaba (`FUN_0804ca80`) resultó ser un sondeo
  DIRECTO real de "EEPROM lista" en `0x0D000000` — diagnosticado
  instrumentando el loop con `gdb` (mucho más rápido que seguir el
  p-code a mano). `save_is_eeprom_port()` solo reconocía el rango
  angosto `0x0DFFFF00`-`0x0DFFFFFF`; GBATEK confirma que carts de 16MB
  o menos (esta ROM es de exactamente 16MB) responden en TODO
  `0x0D000000`-`0x0DFFFFFF`. Corregido en `src/runtime/save.h`. **El
  boot YA NO SE CUELGA.** Detalle completo (incluida la técnica de
  diagnóstico con `gdb`) en `docs/HARDWARE.md` y `docs/DECISIONS.md`.
- **`0x03000BF0` identificada y lifteada** — resultó ser un helper
  chico del mixer Sappy/M4A (88 bytes, justo antes del mixer real de
  1048 bytes ya conocido). **Incidente real durante el proceso (ver
  `docs/DECISIONS.md` para transparencia completa, no se esconde
  nada):** el primer intento de sembrarla en Ghidra sobreescribió sin
  querer el snapshot de IWRAM real de una sesión anterior (perdiendo
  18 funciones reales), y el intento de arreglarlo con
  `run_ghidra_analysis.py --overwrite` lo empeoró (destruyó TODO el
  proyecto de Ghidra, perdiendo el refinamiento manual acumulado de
  Fases 1 y 3 — `symbols/functions.csv` llegó a sobreescribirse con
  solo 327 funciones auto-descubiertas). **Recuperado por completo**:
  `git checkout` restauró `symbols/functions.csv` (391 entradas
  curadas, commiteado); nuevo script
  `tools/analysis/ghidra_scripts/SeedAllFromCsv.java` re-sembró las
  391 funciones reales de una sola vez en el proyecto de Ghidra
  reconstruido. **Verificado con la suite completa, no se asumió que
  "compila" significara "correcto".**
- **Bug real del lifter encontrado y corregido (dos veces) durante la
  recuperación:** el heurístico de `BRANCHIND` (¿es un retorno o un
  salto indirecto real?) no distinguía bien un retorno anticipado
  legítimo de un despacho real a una tabla en una función que TAMBIÉN
  guarda `lr` para su propio epílogo (rompía `_user_irq_handler` de
  verdad — 4 tests regresaron: `bios`/`irq`/`test_func_03001ba0`/
  `test_func_0803a41c`). Corregido verificando que la instrucción
  INMEDIATAMENTE ANTERIOR al `BRANCHIND` haga un `LOAD` real desde
  `sp`, no solo que la función guarde `lr` en algún punto.
- **6 funciones reales más descubiertas y lifteadas** con
  `tools/lifter/discover_and_lift.py` (nuevo — automatiza sembrar+
  medir+agregar+liftear+regenerar en un comando, verificación manual
  aparte): `0x08027ee0`, `0x08023f34`, `0x0800d864`/`0x0800d890`,
  `0x0800dfcc`, `0x080240ac`. De paso encontró (y corrigió) un bug
  real propio: modo equivocado al sembrar `0x03003370` (ARM, no THUMB
  como el resto de la zona) — nuevo chequeo de seguridad en el script
  más `ReseedFunctionAt.java` (nuevo) para corregirlo sin dejar un
  desensamblado viejo pisado.
- **Segundo cluster real de "límites mal puestos" encontrado en
  `0x030034b0` — resuelto** (ver sesión siguiente): rutina real de
  descompresión (LZ77/RLE) con varios puntos de entrada compartidos,
  llama a los 3 lectores de bitstream Elias-gamma ya identificados
  desde Fase 3 — confirma que esas 3 funciones son las PRIMITIVAS de
  esta rutina más grande.
- **Sesión 2026-10-21 — cuatro bugs reales arreglados y verificados**
  (ver `docs/DECISIONS.md` para el diagnóstico completo de cada uno,
  investigado con BizHawk real como referencia vía
  `tools/trace/ie_probe.lua`, nuevo):
  1. `FUN_0801f970`, un segundo "esperar VBlank" paralelo al de la BIOS
     (llamado DIRECTO, no vía `dispatch_call`) — nuevo segundo punto de
     sincronización vía `dispatch_hook.c`/`scheduler_presync_if_wait_
     primitive()`, enganchado en la etiqueta del loop real (no en el
     inicio de la función).
  2. El presync corrompía registros del código interrumpido (el
     handler de IRQ real usa `r0-r3` libremente, pisando una constante
     de loop) — arreglado guardando/restaurando el `CpuState` completo
     alrededor del presync, dejando que los efectos en memoria sí
     persistan.
  3. Un `return;` espurio en el heurístico de `BRANCHIND` de
     `tools/lifter/codegen.py` (el caso de despacho genuino de
     `_user_irq_handler`) dejaba código real ya traducido como
     inalcanzable.
  4. El tamaño registrado de `_user_irq_handler` (318 bytes) estaba
     mal: su cola real (`0x03001ca0`-`0x03001cc8`) había quedado
     analizada en modo THUMB en vez de ARM desde Fase 4 — corregido a
     296 bytes, ahora incluye la restauración real de `IE`.
  `tests/runtime/test_func_03001ba0.c` corregido (esperaba `IME=1` sin
  nunca setearlo — efecto colateral correcto del fix 4, no una
  regresión). **134/134 tests, 0 regresiones.**
- **Con los 4 fixes, `test_boot` llega hasta `swi 0x05`
  (VBlankIntrWait) REAL dentro del loop principal de `main()`**,
  sirviendo VBlank de verdad a través de la cadena completa de
  dispatch. El flujo mecánico (`discover_and_lift.py`) sigue 9
  funciones más sin incidentes (`0802401c`, `080240d4`, `08037c5c`,
  `080412b0`, `080412bc`, `080498a0`, `08037ed4`, `030009b0`,
  `030004da`) hasta un bloqueo más interesante, sin resolver del todo:
  `0x030004da` SÍ se resolvió (era un simple `b`, no un `BL` sin
  fusionar — hipótesis anterior descartada) y es una rutina real de
  audio de 10 bytes, pero expone que `func_03000c48` (el mixer) llama
  por SALTO INDIRECTO (`mov lr,pc`/`bx r6`, tabla de
  function-pointers), y el `LR` heredado + un offset fijo calcula un
  destino (`0x03001C1C`) que cae en medio de `_user_irq_handler` —
  hipótesis fuerte de código compartido entre audio e IRQ, sin
  confirmar con segunda fuente todavía (ver `docs/DECISIONS.md`
  2026-10-21, segunda entrada).

- **Modelo de ciclos de CPU implementado y verificado** (ver
  `docs/DECISIONS.md` 2026-10-21, última entrada, para el detalle
  completo): contador global `g_cpu_cycles` (`src/runtime/
  cycle_hook.{h,c}`, nuevo), costo derivado del p-code en
  `estimate_cycles()` (`tools/lifter/codegen.py`), `cycle_tick(cpu)`
  tras cada label de loop, y un tercer punto de sincronización real
  `scheduler_tick()` (`src/runtime/scheduler.c`) que avanza PPU/timers/
  IRQ cuando la lógica lifteada se adelanta al hardware ya simulado —
  además de cobrar ciclos reales de CpuSet/CpuFastSet (`bios.c`) y DMA
  (`dma.c`), antes gratis. **Nuevo test dedicado**
  (`tests/runtime/test_scheduler.c`, 4 casos contra hardware real).
  Las 428 funciones se re-lifteron limpio (428/428, dos veces).
  **135/136 tests, 0 regresiones** (el único "fallo" es `boot`, ver
  siguiente punto — no es una regresión del modelo de ciclos en sí).
- **`test_boot` ya NO llega al bloqueo anterior** (`dispatch_call(0x0)`
  en `0x03001c1c`/"voz 8") **y se investigó a fondo el bloqueo nuevo
  (ver `docs/DECISIONS.md` 2026-10-21, última entrada): DOS bugs reales
  encontrados y corregidos, y la causa raíz REAL identificada (todavía
  sin resolver, es lógica de juego deferida, no un bug del modelo de
  ciclos).**
  - Bug 1 (corregido): el refill de DMA Sound por timer overflow
    ("Especial", GBATEK: SIEMPRE mueve 4 words, el `count` de CNT_L es
    irrelevante ahí) se estaba cobrando con el `count` crudo (a veces
    16384+), amplificando el costo real ~3277x en cada desborde de
    TM0 (hasta 1232/línea) — explotaba `g_cpu_cycles` a miles de
    millones en segundos.
  - Bug 2 (corregido): DMA disparado por HARDWARE (timer/VBlank/HBlank,
    desde dentro de `advance_one_line()`) cobraba ciclos de CPU además
    de los de hardware ya contados en `PPU_CYCLES_PER_LINE` —
    retroalimentación real (avanzar hardware generaba más deuda de la
    que pagaba). Corregido con un parámetro `charge_cpu_cycles` en
    `run_transfer()` (verdadero solo para disparo INMEDIATO real de
    CPU). Verificado con gdb: `g_cpu_cycles`/`g_hw_cycles` quedan
    prácticamente iguales en todo momento — el modelo converge.
  - **Causa raíz real, RESUELTA (ver `docs/DECISIONS.md` 2026-10-21,
    última entrada): bug real de límite de función en `FUN_0801f680`,
    no lógica de juego sin descubrir.** El tamaño registrado desde la
    Fase 1 (342 bytes) estaba mal — la función real sigue 112 bytes
    más (454 totales), con un epílogo real (`pop {r4}; pop {r0}; bx
    r0`) y una llamada (`bl 0x0804c874`, el secuenciador condicional de
    audio ya documentado) que el C generado nunca llegaba a emitir. Los
    112 bytes faltantes habían quedado identificados como DOS funciones
    espurias (`FUN_0801f7d6`/`FUN_0801f828`, sin ningún llamador real).
    Con el límite viejo, el C generado terminaba a mitad de camino SIN
    epílogo — nunca restauraba `sp`/`r4` al volver a
    `_user_irq_handler`, corrompiendo el valor que esa función restaura
    como `IE` al final de su propio despacho. **Esto explica
    exactamente el hallazgo de la sesión anterior ("IE nunca se
    restaura")** — confirmado con instrumentación real (no solo gdb) en
    ambas funciones. Corregido: `symbols/functions.csv` (342→454,
    eliminadas las 2 entradas espurias), nuevo
    `tools/analysis/ghidra_scripts/DeleteFunctionAt.java`. Re-lifteado:
    **426/426 funciones** (428 menos las 2 espurias absorbidas).
  **135/136 tests, 0 regresiones** (gate re-verificado tras los 3 fixes
  de la sesión).
  - **Con el bug corregido, `test_boot` YA NO CUELGA** — falla rápido
    y limpio (`dispatch_call: direccion no resuelta: 0x00000000`),
    alcanzado ahora por el camino REAL correcto: el `VBlankIntrWait`
    EXPLÍCITO del loop principal → `_user_irq_handler` →
    `FUN_0801f680` (con epílogo real, funcionando) → `FUN_03001080`
    (el secuenciador) → `FUN_03000c48` (el mixer) → ... →
    `FUN_03001c1c` → `dispatch_call(0x0)`. **Es EXACTAMENTE el mismo
    límite de timing ya identificado y verificado contra BizHawk real
    ANTES de empezar a modelar ciclos de CPU** (el juego real nunca
    ejecuta `0x03001C1C` en 300 frames — la "voz 8" del mixer decidida
    sin relación al tiempo real) — no es un bug nuevo ni del modelo de
    ciclos.
  - **Calibración contra BizHawk real hecha (paso 9 del plan, ver
    `docs/DECISIONS.md` 2026-10-21, última entrada): dos mejoras reales
    implementadas, pero NO alcanzan para cerrar la brecha de ~9x.**
    Medido: `test_boot` llegaba a la decisión de la "voz 8" en el frame
    simulado ~27.8 (el juego real nunca llega ahí en 300 frames).
    Agregado (ambos respaldados por GBATEK, no inventados):
    sobrecargo de wait-states de ROM en el fetch de instrucción
    (`CYCLE_ROM_FETCH_EXTRA`, `tools/lifter/codegen.py` — el ítem #7
    "diferido" del plan original de ciclos, confirmado que hacía
    falta) y costo real de `swi Div` (antes gratis, ahora ~150 ciclos,
    el mixer la llama hasta 32 veces por frame). Resultado: frame
    ~33.9 — mejora real (~22%) pero insuficiente por un factor de ~9x.
    **Conclusión: cerrar esa brecha con más ajustes de timing de
    memoria no es plausible sin inventar costos sin respaldo real**
    (el peor caso documentado de ROM es ~5 ciclos, no alcanza para
    multiplicar por 10 el promedio actual). **Hipótesis más probable:
    la decisión depende de QUÉ BYTES tiene la estructura del canal 8 en
    ese momento, no de CUÁNTO TIEMPO pasó** — un problema de
    estado/lógica en `FUN_03000c48` (el mixer), no de ritmo. 135/136
    tests, 0 regresiones; las dos mejoras de calibración quedan
    igual porque son correctas en sí mismas.
  - **Mecanismo EXACTO del dead-end decodificado por completo (ver
    `docs/DECISIONS.md` 2026-10-21, última entrada) — NO es un bug
    nuestro, es un truco real y deliberado de reuso de código del
    motor Sappy/M4A.** Confirmado registro por registro con gdb: (1)
    `FUN_03000094` (el alocador de canales real) tiene un
    `mov r3,#0x8` HARDCODEADO en el ROM para esta ruta de
    inicialización — "voz 8" no es un cálculo nuestro ni un índice
    corrupto; (2) el salto a `0x03001c1c` es 100% determinístico (no
    depende de ningún dato de canal): `lr` queda fijo en `0x03000de0`
    por el único sitio real de llamada del mixer a esta voz, y
    `+0xe3c` es una constante del ROM; (3) el `dispatch_call(0x0)`
    final ocurre porque `r12` (heredado del mixer, = el campo real
    `channel_struct[+0x14]` de posición de reproducción PCM, `0xc4` en
    este momento) se usa como offset en la tabla de 13 sub-handlers
    (`0x03004290+0xc4=0x03004354`), que cae FUERA de esa tabla (ya
    confirmada completa y correcta con un volcado real de memoria) en
    territorio de otra estructura de estado, actualmente en cero. **El
    único misterio que queda es si ese campo de posición PCM tendría
    un valor distinto en el punto equivalente de ejecución real** —
    verificarlo requeriría avanzar BizHawk mucho más allá de 300
    frames o decompilar a fondo la aritmética de posición/loop del
    mixer (motor Sappy/M4A, documentado públicamente en
    descompilaciones como `pokeemerald`) — un proyecto de
    investigación propio, mayor al de decodificar una función puntual.
  - **Dato nuevo con BizHawk real (ver `docs/DECISIONS.md` 2026-10-21,
    última entrada): la brecha de calibración para el "gate" que
    decide actualizar la cola de eventos es ~30% (frame 14,2 simulado
    vs frame 20 real), NO ~9x — bastante mejor de lo temido.** Nueva
    herramienta `tools/trace/gate_probe.lua` confirma: hardware real
    llama a `func_08027cac` por primera vez en el frame 20 con un
    contador de ticks acumulados de 131; nuestra simulación llega en
    el frame 14,2 con 140 — mismo orden de magnitud. `func_0802401c`
    sigue con CERO hits reales en 600 frames.
  - **CAUSA RAÍZ REAL de "voz 8" aislada a un solo byte de IWRAM (ver
    `docs/DECISIONS.md` 2026-10-21, "continuación 2") — SÍ es un bug
    real de este runtime, no una decisión de juego legítima dependiente
    del timing (revierte la conclusión anterior).** `FUN_08027d54`
    (justo después de `func_08027cac`) decide con un solo byte,
    `K = IWRAM[0x03005d9b]` (campo `+0xb` del struct de estado del
    driver Sappy/M4A en `0x03005d90`), si encola el evento tipo `0xc`
    (confirmado con lectura directa de la tabla ROM real: resuelve a
    `func_0802401c`, el camino "voz 8") o el tipo `3` (resuelve a una
    función distinta, el camino seguro). Nueva herramienta
    `tools/trace/k_byte_probe.lua` confirma en hardware real (900
    frames): `FUN_08027d54` corre UNA vez, en el frame 17, con `K=1`
    (camino seguro) — cero escrituras a ese byte detectadas en los 900
    frames (fuertemente consistente con que ya valía 1 ANTES del frame
    0). En nuestra simulación: también corre una sola vez (ciclo
    3278417, ~11,7 frames), pero con `K=0` (camino "voz 8") — el byte
    se escribe 0 tres veces muy temprano y recién pasa a 1 en el ciclo
    9467265, **182 ciclos DESPUÉS** de que `func_0802401c` ya se
    ejecutó (efecto colateral del propio bug, no su causa). Descartado
    un bug de rango de copia `CpuSet`/`CpuFastSet` sobre esa dirección
    (instrumentado directo, cero hits). **135/136 tests, 0
    regresiones** (instrumentación de diagnóstico revertida,
    `generated/` re-lifteado limpio).
  - **GIRO MAYOR (2026-10-22, ver `docs/DECISIONS.md` misma fecha):
    "voz 8" NUNCA fue un dead-end — toda la comparación contra
    BizHawk de esta investigación estaba contaminada por un
    `.SaveRAM` real de nuestras propias corridas anteriores.**
    `0x03005d90` resultó ser el buffer de guardado EEPROM ya
    documentado desde Fase 3 (pista falsa de "Sappy/M4A" descartada),
    y el byte `0x03005d9b` viene de una plantilla FIJA del ROM
    (`"ASIE0000"+0x80,0xFF,0,0,0,0`, vale 0 en offset `+0xB`).
    Corregido un bug real independiente mientras se investigaba:
    `g_eeprom_data` (`src/runtime/save.c`) se inicializaba a `0x00`
    (default de BSS) en vez de `0xFF` (estado físico real de un chip
    EEPROM nunca escrito, GBATEK) — nuevo `save_init()`, llamado desde
    `bus_init()`. Esto NO resolvió el bug, pero es una corrección real
    de fidelidad que se mantiene. Revisando por qué persistía la
    discrepancia, se encontró `BizHawk/GBA/SaveRAM/Sims, The -
    Bustin' Out....SaveRAM`: un archivo de 128 KB con fecha del mismo
    día, persistido automáticamente por BizHawk de las corridas
    anteriores de `gate_probe.lua`/`mode_byte_probe.lua`/
    `k_byte_probe.lua` en ESTA MISMA sesión. Movido a
    `GBA/SaveRAM/_backup_contaminated/` (no borrado) y re-corrido
    `k_byte_probe.lua` con cartucho genuinamente limpio: **`K=0` en
    hardware real (coincide con nuestra simulación), y
    `func_0802401c` ("voz 8") se ejecuta 427 veces en 900 frames
    reales sin crashear** — es código normal del juego, no un
    dead-end. **El bug real vuelve a ser el que se documentó ANTES de
    esta cadena de investigación:** dentro del mixer
    (`FUN_03000c48`), `channel_struct[+0x14]` (posición de
    reproducción PCM) vale `0xc4` en nuestra simulación en el momento
    de disparar la voz 8, usado como offset en la tabla de 13
    sub-handlers de IRQ, cayendo fuera de ella — pero como el juego
    real reproduce esta voz constantemente sin crashear, su cálculo
    real de esa posición NO puede dar ese mismo valor fuera de rango.
    **Lección de metodología para toda prueba futura con BizHawk:**
    confirmar que `BizHawk/GBA/SaveRAM/` no tenga un `.SaveRAM` para
    esta ROM antes de cualquier comparación de "arranque limpio" —
    el emulador lo persiste automáticamente entre ejecuciones, sin
    aviso. **135/136 tests, 0 regresiones.**
  - **CERRADO (2026-10-22, ver `docs/DECISIONS.md` misma fecha): causa
    raíz real de "voz 8" encontrada y corregida — `test_boot` YA NO
    CRASHEA, probado hasta 150 frames reales.** Retomando el rastreo de
    `channel_struct[+0x14]` pedido explícitamente, se encontró que
    `0x03004250` ("`table[M]`" de `func_0802401c`) es en realidad
    IWRAM poblada en runtime por `FUN_0801f168` a partir del registro
    real **KEYINPUT** (`0x04000130`) — NO una tabla de eventos ni nada
    relacionado con audio. Con BizHawk real (cartucho limpio):
    `FUN_0801f168` escribe **0** ahí siempre (cero teclas presionadas).
    **Nuestra simulación escribía 1023 (`0x3ff`)** porque `bus_init()`
    nunca inicializaba `KEYINPUT` — el `memset` genérico de `g_io` lo
    dejaba en `0x0000`, afirmando "las 10 teclas presionadas a la vez",
    un estado que hardware real nunca tiene (el valor de reposo real,
    ya documentado en `src/runtime/input.h`, es `0xFFFF`). Con las 10
    teclas falsamente "presionadas", toda la cadena de decisiones de
    juego que dependía de leer input durante el arranque (la que
    terminaba en la rama hardcodeada de voz=8 dentro del alocador de
    canales) tomaba un camino que el juego real, sin ningún botón
    tocado, jamás toma — **"voz 8" nunca fue un problema de audio,
    `channel_struct[+0x14]` nunca hizo falta investigarlo.** Corregido
    con una sola línea en `bus_init()` (`src/runtime/bus.c`):
    `mem_write16(0x04000130, 0xFFFF)` tras los `memset`. **136/136
    tests — primera vez que `boot` pasa en toda la Fase 5.**

  - **Primera comparación real contra la traza golden (2026-10-22, ver
    `docs/DECISIONS.md` misma fecha): `FRAME_LIMIT` extendido a 120 y
    nuevo `tests/compare_boot_trace.py`.** `test_boot.c` ahora puede
    volcar, frame por frame (si `BOOT_TRACE_OUT_DIR` está seteada),
    los mismos datos crudos que `tools/trace/record_trace.lua` vuelca
    desde BizHawk (EWRAM/IWRAM/VRAM/PALRAM/OAM + framebuffer real vía
    `compositor_render_frame()`, convertido a RGB8). **Resultado:
    `test_boot` llega limpio a 120 frames, pero el contenido de
    memoria diverge ya en el frame 0, región EWRAM** — esperable, es
    la primera vez que se compara a este nivel de detalle.
  - **Investigada y corregida: bug real de DEFINICIÓN de "frame", no
    de contenido (ver `docs/DECISIONS.md` misma fecha, continuación).**
    "Frame N" en BizHawk = el N-ésimo VBlank NATURAL de hardware desde
    el reset; `test_boot.c` volcaba en cambio en cada
    `VBlankIntrWait` REAL del juego — y la inicialización de `main()`
    sola tarda ~35 frames naturales antes de su primer
    `VBlankIntrWait`. Corregido con un nuevo hook real,
    `scheduler_set_frame_hook()` (`src/runtime/scheduler.h`/`.c`),
    llamado desde el único lugar por el que pasa TODO avance de
    hardware (`advance_one_line()`). **Con el fix: EWRAM del frame 0
    coincide EXACTO (mismo SHA1) con el golden.**
  - **Segunda divergencia real encontrada: `iwram_sha1` del frame 0**
    — 475 bytes, desde `0x03001ba0` (`_user_irq_handler`, ya copiado a
    IWRAM en nuestra simulación para este punto, todavía en `0x00` en
    hardware real) hasta el tope de IWRAM (stack). **Consistente con
    la brecha de calibración de ciclos de CPU ya documentada y
    aceptada** (el modelo de ciclos NO es cycle-exact a propósito) —
    no es un bug nuevo, es la manifestación concreta de esa brecha ya
    conocida. No se investigó más a fondo en esta entrada.
  - **136/136 tests, 0 regresiones.**
  - **Calibración real intentada (2026-10-22, ver `docs/DECISIONS.md`
    misma fecha): dos mejoras genuinas aplicadas, insuficientes.**
    Medido con BizHawk (`tools/trace/irq_handler_copy_probe.lua`,
    nuevo): la copia real de `_user_irq_handler` ocurre en el ciclo
    `686071`; nuestra simulación llegaba en el ciclo `291137` (~2.36x
    de brecha). Causa real: el costo fijo de wait-state de ROM
    (`CYCLE_ROM_FETCH_EXTRA`) estaba calibrado para `WAITCNT` YA
    reconfigurado, pero `main()` lo configura como su PRIMER acto —
    todo el crt0 corre antes bajo el default lento de reset (GBATEK).
    Corregido con `cycle_rom_wait_extra()` (lee `WAITCNT` real en
    runtime, `src/runtime/cycle_hook.h`), aplicado tanto al fetch de
    instrucción (`tools/lifter/codegen.py`, re-lifteado 426/426) como
    a transferencias DMA/CpuSet con origen ROM (`dma.c`/`bios.c`).
    **Mejora medida: solo ~11%** (291137→323295) — investigado por
    qué: el 99% del tiempo en este tramo es UN SOLO DMA real grande
    (fill de un buffer, origen no-ROM, ya calibrado correctamente
    antes). **Hallazgo más profundo, sin resolver:** el mecanismo de
    sincronización (`cycle_tick()`) solo corre en labels/loops —
    tramos largos sin loops (como este) dejan que el CPU se adelante
    masivamente antes de que el hardware se ponga al día, por lo que
    un snapshot de "frame N" puede no ser fiel en esos tramos. Esto
    es una limitación arquitectónica, no un costo mal calibrado — no
    se cerró en esta sesión. Las dos mejoras se mantienen (correctas
    en sí mismas, GBATEK). **136/136 tests, 0 regresiones** — la
    divergencia de `iwram_sha1` del frame 0 sigue exactamente igual.

  - **Puntos de sincronización periódicos agregados (2026-10-22, ver
    `docs/DECISIONS.md` misma fecha): mejora real, parcial, y un
    límite TEÓRICO identificado con precisión.**
    `PERIODIC_SYNC_INTERVAL=16` (`tools/lifter/codegen.py`):
    `cycle_tick(cpu)` ahora corre cada 16 instrucciones, no solo en
    labels/loops. Mejora medida: 475→424 bytes distintos en IWRAM del
    frame 0 (real, pero no cierra la divergencia). **Por qué no
    alcanza:** un chequeo cada N instrucciones siempre deja una
    ventana de hasta N-1 instrucciones ejecutadas de forma
    irreversible sin chequeo — la ÚNICA forma de garantizar fidelidad
    100% por frame es chequear antes de CADA instrucción
    (intervalo=1), que es, en la práctica, el modelo "cycle-exact" que
    este proyecto decidió deliberadamente NO perseguir. No es un
    límite de esfuerzo, es una tensión real entre fidelidad de
    snapshot y la filosofía de "pacing aproximado" ya documentada.
    `PERIODIC_SYNC_INTERVAL` queda como perilla real (bajarlo mejora
    fidelidad, sube el costo) — 16 es un punto intermedio, no cerrado.
    **136/136 tests, 0 regresiones.**
  - **HITO (2026-10-22, ver `docs/DECISIONS.md` misma fecha): el
    frame 0 coincide EXACTO con la traza golden real — primera vez en
    toda la Fase 5.** El usuario delegó la decisión sobre
    `PERIODIC_SYNC_INTERVAL`; se bajó a **1** (cada instrucción) —
    overhead medido insignificante (`ctest` completo ~7s, `test_boot`
    120 frames ~0.6s; no hay todavía nada corriendo en tiempo real que
    este cambio pudiera arriesgar). Esto hizo coincidir EWRAM/IWRAM/
    VRAM/PALRAM/OAM del frame 0 exacto. La única divergencia restante
    (pantalla) resultó ser un bug real nuevo, no relacionado con
    ciclos: `DISPCNT` bit7 ("Forced Blank", GBATEK) debe estar
    ACTIVADO por el BIOS real antes de que el juego tome control
    (pantalla blanca hasta que el juego configure los gráficos) —
    mismo patrón de bug que `KEYINPUT`. Corregido con dos cambios:
    `compositor.c` ahora implementa Forced Blank (pantalla blanca
    pura, ignora todas las capas), y `bus_init()` inicializa
    `DISPCNT=0x0080` igual que ya hace con `KEYINPUT`. **Resultado:
    las 6 regiones del frame 0 coinciden EXACTO con la traza golden.**
    La primera divergencia real ahora aparece en el **frame 1**
    (EWRAM) — próximo paso. **136/136 tests, 0 regresiones.**

  - **Investigada la divergencia de EWRAM del frame 1 (2026-10-22, ver
    `docs/DECISIONS.md` misma fecha): misma brecha de timing (~2.12x,
    pista real identificada — wait-states de EWRAM, GBATEK — pero
    implementación revertida por un defecto de diseño encontrado a
    tiempo.** Con `gdb`: `func_08027b88` (parte de la init de
    `main()`) escribe un puntero real a `0x02002810`, en el ciclo
    `324874` nuestro vs `688412` real (BizHawk,
    `tools/trace/ewram_f1_probe.lua`, nuevo) — misma magnitud de
    brecha que la copia de `_user_irq_handler`. GBATEK: EWRAM tiene
    bus de 16 bits, 3/6 ciclos para 8-16/32-bit (vs el 1 ciclo
    "gratis" que el modelo asume) — subestimar esto sistemáticamente
    explicaría la brecha repetida. **Se implementó el costo
    directamente en `mem_read*`/`mem_write*` (`bus.c`) y se encontró
    un defecto de diseño real: esas funciones las usa CUALQUIERA, no
    solo "código de CPU"** — el compositor de PPU (hardware paralelo,
    nunca debería cobrar ciclos de CPU) y el propio mecanismo de
    volcado de diagnóstico (`dump_region()`, que ahora alteraba el
    estado por el solo hecho de observarlo para comparar) quedaron
    contaminados. **Revertido por completo** (no es un bug puntual,
    es un problema de arquitectura: el bus necesita una API separada
    "con costo" vs "sin costo" antes de poder modelar esto bien).
    **136/136 tests, 0 regresiones**, estado idéntico a antes de esta
    investigación.

  - **Segundo intento de wait-states de EWRAM, esta vez arquitectónicamente
    correcto (2026-10-22, ver `docs/DECISIONS.md` misma fecha): resuelve
    el defecto de diseño, pero NO cierra la brecha del frame 1 por sí
    solo.** En vez de separar la API del bus (`bus_peek*()`), se aplicó
    al costo del DATO el mismo patrón que ya usa `cycle_rom_wait_extra()`
    para el costo del FETCH: que lo emita quien genera el acceso
    (`tools/lifter/codegen.py`, en la traducción de los ops `LOAD`/`STORE`),
    no la función genérica del bus. Nueva `cycle_mem_access_extra(addr,
    size)` en `cycle_hook.h` (GBATEK: EWRAM es bus de 16 bits, wait-states
    FIJOS de fábrica, no configurables por WAITCNT — 2/5 ciclos extra para
    8-16/32-bit). `dma.c`/`compositor.c`/`test_boot.c` sin cambios — nunca
    pasan por código generado, cero riesgo de repetir la contaminación
    anterior. **Verificado: 426/426 funciones re-lifteadas sin error,
    136/136 tests, frame 0 sigue exacto (0 regresiones). Pero el hash de
    EWRAM del frame 1 NO CAMBIÓ** (idéntico al de antes del cambio) — el
    wait-state de EWRAM es una corrección real pero NO es la causa
    dominante de la brecha de ~2.12x; esa causa sigue sin identificarse
    (probablemente concentrada en costo de instrucciones ALU en loops,
    nunca calibradas contra hardware real más allá de 15 patrones a
    mano). **Se mantiene el cambio** (correcto, no regresiona, no hace
    falta revertir nada esta vez) y se documenta como insuficiente por sí
    solo, sin inventar ningún ajuste para forzar que el hash calzara.

  - **Causa dominante del ~2.12x LOCALIZADA Y CORREGIDA (2026-10-22,
    ver `docs/DECISIONS.md` misma fecha): era `dma.c`, no costo de CPU.**
    Con un `fprintf` temporal (revertido) se encontró que el arranque
    hace 4 DMA grandes de "limpieza" (IWRAM/EWRAM/VRAM/paleta) y que el
    fill hacia EWRAM (~246 KB, 62978 unidades de 32 bit) por sí solo es
    el 99% del costo acumulado hasta la primera divergencia — y `dma.c`
    solo cobraba wait-state extra cuando el ORIGEN era ROM, nunca cuando
    el DESTINO (o un origen no-ROM) caía en una región con wait-state
    real como EWRAM. Se generalizó el mismo mecanismo de
    `cycle_mem_access_extra()` (ya usado para LOAD/STORE lifteados) al
    costo de DMA (`dst_extra_per_unit`/`src_extra_per_unit` en
    `run_transfer()`). **Resultado: la escritura divergente de
    `func_08027b88` (`0x02002810`) ahora ocurre en el ciclo `652599`
    (antes `324874`) contra el real `688412` — brecha reducida de
    ~2.12x a ~1.055x (~5.5%).** 136/136 tests, 0 regresiones, frame 0
    sigue exacto. **Efecto colateral esperado:** frame 1 ahora diverge
    en `iwram_sha1` en vez de `ewram_sha1` — investigado con
    `record_trace.lua` (diff byte a byte real): es 1 solo byte
    (`0x03007dec`) de contenido TRANSITORIO de pila (cae a `0x00` en el
    frame 2 real también) — no un contador persistente, no se persigue
    más. La divergencia real siguiente (`0x03001980`, ~680 bytes en el
    frame 1→2 real, probable tabla del motor de sonido) queda como
    próximo paso, sin investigar todavía.

  - **Investigada la ráfaga de IWRAM del frame 2 (2026-10-22, ver
    `docs/DECISIONS.md` misma fecha): son DOS cosas distintas.** La
    tabla de 680 bytes en `0x03001980` **ya coincide exacto** con
    hardware real (el fix de DMA de la entrada anterior la corrigió de
    paso). Lo que queda: (1) `0x03007ce7`-`0x03007de0` — **confirmado
    ruido real de pila sin inicializar, no un bug**: dos capturas
    reales separadas de BizHawk discrepan ENTRE SÍ en esta misma zona
    a partir del frame 2 (0 diffs en frame 0/1), probando que ni el
    propio emulador de referencia es reproducible ahí — limitación
    conocida de la metodología de hash byte-exacto para pila sin
    inicializar, no se persigue más, no se tocó `tests/golden/`. (2)
    **`0x03005d80` (contador de slots de guardado, 4 bytes antes del
    buffer EEPROM): divergencia REAL localizada con `gdb`** — cadena
    completa `main` → `func_08037c0c` → `func_08037b90` (loop de 4
    slots) → `func_08037e9c` → `func_08037fec` → `func_0803804c`
    (ninguna hace DMA ni `VBlankIntrWait`, descarta latencia de EEPROM
    como causa). Nuestro modelo llega a valor `4` en el frame 3; el
    real recién llega a `1` en el frame 9 y a `2` en el frame 12 — **no
    es que tardemos de más en limpiar la bandera, es que ENTRAMOS a
    este loop mucho antes que el hardware real**, con un costo por
    incremento de magnitud similar (981456 vs ~842688 ciclos) pero un
    punto de arranque muy distinto — la causa real está en algo
    ANTERIOR a este loop, todavía sin identificar. **No corregido.**
    136/136 tests, 0 regresiones (pura instrumentación temporal,
    revertida).

  - **Corregido el malentendido anterior + localizada la cadena exacta
    de la sobrecarga de ~188000 ciclos (2026-10-22, ver
    `docs/DECISIONS.md` misma fecha).** La conclusión previa estaba
    invertida: NO entramos antes al loop (`func_08037c0c`: real=689174,
    nuestro=653514 — vamos adelante, consistente con el ~5.5% ya
    medido). El salto grande está DESPUÉS: de `func_08037c0c` a
    `func_08037b90`, el real gasta solo 15981 ciclos pero nosotros
    187903 (~12x). Con `gdb` (solo scripts `.gdb` en scratchpad, sin
    tocar fuente) se trazó la cadena completa: `func_08037c0c` (loop
    de 4) → `func_0803801c` (loop interno de 5, `r1=5` CONSTANTE) →
    `func_0804ccb0` → `func_0804cbe0` → dos caminos: `func_0804c9bc`
    (rápido, lookup de tabla) y `func_0804cc78` → **`func_0804ca80`
    (1485 líneas generadas, la función más grande de la cadena —
    múltiples loops anidados leyendo `mem_read8`/escribiendo
    `mem_write16`, patrón de renderizado de texto carácter-por-carácter
    a un tilemap, probablemente el resumen de cada slot de guardado)**.
    Se descartó explícitamente una hipótesis (`func_0804c93c` hace un
    busy-wait sobre `DMA3CNT_H`/`0x040000DE` bit15) con un breakpoint
    puesto DENTRO de ese loop que nunca se disparó en toda la corrida —
    esa rama jamás se toma. **No corregido — la sobrecarga se concentra
    en `func_0804ca80`, cuyos loops tienen límites dependientes de
    datos (longitud de texto), sin medir todavía si el problema es
    "iteramos de más" o "cada instrucción de este patrón nos cuesta de
    más".** 136/136 tests, 0 regresiones. Nueva herramienta reutilizable:
    `tools/trace/exec_cycles_probe.lua`.

  - **Primer input real del usuario encuentra 4 funciones nunca
    catalogadas por el análisis estático (2026-10-22, ver
    `docs/DECISIONS.md` misma fecha) — resueltas con el flujo ya
    existente, `tools/lifter/discover_and_lift.py`, usado en producción
    por primera vez.** El usuario reportó que `sims_play` se cerraba al
    apretar las flechas — era el `abort()` intencional de
    `dispatch_call()` ante una dirección nunca vista (nadie había
    presionado una tecla real hasta ahora en toda la Fase 5). Cadena de
    4 direcciones resueltas una por una (cada una revelada al resolver
    la anterior y reintentar): `0x08024138` (dispatcher real de
    "tecla de dirección en el menú": sonido + mover cursor),
    `0x0801f5c8` (el efecto de sonido), `0x080241ec` (el movimiento del
    cursor), `0x03000024` (en IWRAM, alcanzada recién al apretar A,
    dentro del mezclador Sappy/M4A ya conocido). `symbols/functions.csv`
    427→431. **Verificado: 136/136 tests, 0 regresiones, mismo hash
    exacto en `compare_boot_trace.py` (las funciones nuevas no afectan
    el camino sin input) — y verificado VISUALMENTE que el cursor del
    menú de idioma ahora se mueve de verdad con las flechas.** Patrón
    esperable hacia adelante: cada botón/menú nuevo que se explore
    probablemente revele más direcciones así — no es un bug, es el
    análisis estático siendo necesariamente incompleto para saltos
    indirectos data-dependientes (mismo caso que `0x080000ec`/
    `0x03001BA0` en Fase 1/3) — resolver sobre la marcha jugando es
    ahora el método de descubrimiento más directo.

### Próximos pasos (CLAUDE.md)

1. **RESUELTO 2026-10-23 (ver `docs/DECISIONS.md` misma fecha, entrada
   final): "voz 8" ya NO crashea.** Causa raíz real, al final de toda
   la cadena de investigación de hoy: `save_eeprom_dma_write()`
   (`src/runtime/save.c`) nunca cobraba el costo real de una escritura
   de EEPROM (GBATEK: ~108368 ciclos/~6.5ms por escritura) — con
   ~500+ escrituras reales durante el escaneo de los 4 slots de
   guardado al arranque, esto era la pieza más grande de la brecha de
   calibración de ciclos de toda la sesión. Corregido
   (`g_cpu_cycles += UINT32_C(108368);` en la rama de escritura real).
   Checkpoint de `IME=1` (`func_0801f8a8`): frame 21→30 (real: 29).
   **`BOOT_FRAME_LIMIT=900 BOOT_INPUT_CSV=tools/trace/inputs/to_main_menu.csv
   ./build/test_boot.exe` ya completa los 900 frames sin abortar**
   (antes crasheaba con `dispatch_call(): 0x00000000`). 136/136 tests,
   0 regresiones, determinismo verificado (dos corridas, salida
   byte-idéntica). **Verificado también interactivamente con
   `sims_play.exe` real** (no solo el arnés determinista): más de 90
   segundos de input real de teclado (A/Start/flechas, incluyendo
   confirmar idioma, la secuencia exacta que antes crasheaba) sin que
   el proceso se cerrara ni abortara una sola vez. **Batería completa
   de 15 checkpoints corrida contra BizHawk (ver `docs/DECISIONS.md`
   misma fecha, última entrada): ninguna divergencia explosiva nueva**
   — brecha final acotada (1 frame, ~3.6% de ciclos en el punto de
   IME=1). Hallazgo menor no bloqueante para una futura sesión de
   calibración: swing de ~127.000 ciclos entre `func_0800109c` y
   `func_0800d564` (de adelantados a atrasados respecto a hardware
   real) — mismo patrón de brecha concentrada ya visto antes, sin
   investigar todavía.

   **ACTUALIZADO 2026-10-24 — el usuario reportó que, aun con el fix,
   "llega a la pantalla de maxis y se cierra".** Investigación completa
   (ver `docs/DECISIONS.md` 2026-10-24, dos entradas): encontró y
   corrigió un SEGUNDO bug real, genuinamente distinto —
   **9 funciones de `symbols/functions.csv` catalogadas como THUMB
   cuando en realidad son ARM** (`030004b4`, `03000578`, `03000604`,
   `03000684`, `030006a4`, `030007c0`, `030008a4`, `030008c8`
   corregidas; `030004c0` queda fuera del catálogo, límite real sin
   resolver) — bloqueaba específicamente el camino de "seleccionar un
   idioma distinto a inglés" (nunca antes ejercitado; el CSV de
   regresión existente solo prueba inglés por defecto). Con el fix, el
   camino de Español avanza de VBlankIntrWait #29 a **#80** antes de
   fallar — pero el fallo final es **el mismo mecanismo de "voz 8" ya
   documentado** (mixer → `dispatch_call(0)`), simplemente disparado
   más tarde porque el jingle de EA + la fanfarria de Maxis exigen
   mucho más trabajo de audio sostenido que el camino en inglés,
   dándole tiempo a la brecha de calibración residual (el swing
   `0800109c`/`0800d564` de arriba) para volver a agotar el pool de
   canales libres. **No es una regresión ni un misterio nuevo** —
   cerrarlo del todo requiere continuar la bisección de calibración ya
   identificada como pendiente arriba. Nuevo
   `tools/trace/inputs/to_espanol.csv` (reproduce la secuencia real del
   usuario: 5×Abajo + A). 136/136 tests, 0 regresiones.

   **ACTUALIZADO 2026-10-24 (continuación, misma fecha) — el usuario
   confirmó con teclado físico real que el crash en INGLÉS (el camino
   default) pasa SIEMPRE, no de forma intermitente** (corrige una
   conclusión anterior basada en una muestra sintética insuficiente).
   Esto confirma que es el caso normal de juego, no un edge case — se
   retomó la recalibración completa N/S (ver `docs/DECISIONS.md`
   2026-10-24, última entrada, para el detalle técnico completo).
   **Localizado con precisión el próximo paso real:** `func_0804c9bc`
   (el manejador real del protocolo EEPROM, confirmado decodificando
   con `DecompileOne.java`) hace un escaneo LEGÍTIMO de la EEPROM
   completa (1024 unidades = `EEPROM_STORAGE_SIZE/8`) al arrancar —
   esto SÍ corre en hardware real también, no es un bug de lógica.
   Pero el costo POR ITERACIÓN que cobra `estimate_cycles()`
   (`tools/lifter/codegen.py`) está subestimado por ~2x (medido:
   ~1929 ciclos/iteración nuestro vs ~4104 real) — la misma
   imprecisión genérica de código denso en cálculos de flags
   carry/overflow ya identificada para `func_080278e4`, ahora
   amplificada ×1024 por la repetición. **Próximo paso bien acotado:**
   auditar `estimate_cycles()` instrucción por instrucción contra
   GBATEK para patrones ADD/SUB/CMP-con-flags — trabajo de auditoría
   meticulosa, distinto (más lento) que la bisección por checkpoints.
   El modelo N/S se revirtió de nuevo (sin esta corrección, crashea
   SIEMPRE en vez de intermitente — peor que el estado commiteado) —
   el prototipo actualizado sigue en
   `docs/experiments/ns_s_cycle_model_2026-10-24.diff`. 136/136 tests,
   0 regresiones, repo igual que antes de retomar el experimento.

   **RESUELTO 2026-10-24 (continuación, misma fecha, entrada final de
   `docs/DECISIONS.md`) — la hipótesis de "auditar `estimate_cycles()`
   instrucción por instrucción" resultó innecesaria: la causa real del
   ~2x de sub-costo era ARQUITECTÓNICA, no de calibración de
   instrucciones.** El motor de DMA (`src/runtime/dma.c`) completaba
   transferencias disparadas por CPU de forma SINCRÓNICA (el bit de
   "enable" se limpiaba al instante) — un busy-wait real del juego
   sobre ese bit (confirmado en `func_0804c93c`, parte del protocolo
   de EEPROM) por lo tanto SIEMPRE salía en la primera vuelta en
   nuestro modelo, mientras que en hardware real el DMA es asíncrono
   y el busy-wait itera de verdad mientras la transferencia está en
   curso. **Fix real, sin inventar ningún número:** se difiere el
   auto-clear del bit + el IRQ hasta que una lectura real del
   registro ocurra con `g_cpu_cycles` ya más allá del costo YA
   calculado con GBATEK (`g_dma_busy_until[4]` por canal,
   `dma_settle_pending_reads()` en `src/runtime/bus.c`) — el propio
   busy-wait del juego, con el costo normal de sus instrucciones, es
   quien "paga" la espera, igual que en hardware real. **Verificado
   con precisión:** medido DIRECTO contra BizHawk (nuevo
   `tools/trace/verify_c9bc_probe.lua`), `func_0804c9bc` cuesta
   ~3785 ciclos/llamada real; nuestro modelo pasó de ~1929 (antes) a
   **~3746 (después, <1% de diferencia)**. `tests/runtime/test_dma.c`
   actualizado para reflejar el comportamiento asíncrono correcto
   (cambio de comportamiento real, no un parche). **La prueba que
   importa: 8 corridas reales de `sims_play.exe` (inglés, A) — 8/8
   vivas, cero crashes** (antes del fix, misma metodología: 2/5
   crasheaban). 136/136 tests, 0 regresiones. Queda un gap residual
   menor en sentido contrario (IME=1: frame 28 en vez de 29, -3.5% en
   vez del +3.6% anterior) — no cerrado, candidato para una futura
   sesión, pero no bloqueante.

   **CORRECCIÓN 2026-10-29 — la entrada anterior sobre-afirmó cuánto
   resolvía el fix; el crash real de "voz 8" SIGUE OCURRIENDO para
   prácticamente cualquier timing real de input.** Dos hallazgos
   nuevos, ambos verificados (ver `docs/DECISIONS.md` misma fecha):
   (1) **el fix de arriba tenía un bug propio:** diferir la
   finalización se aplicó a TODA transferencia disparada por CPU, no
   solo al puerto de EEPROM — una transferencia "disparar y olvidar"
   sin busy-wait posterior (`func_080350a4`→`func_080350b4`, limpieza
   de VRAM) dejaba su costo colgado indefinidamente, abriendo una
   brecha nueva de ~562000 ciclos que no existía antes del fix.
   Corregido acotando el diferido SOLO al puerto de EEPROM (único caso
   real de DMA asíncrono de verdad — el chip vive en el bus propio del
   cartucho, clockeado en serie a su propio ritmo; toda otra
   transferencia usa el bus interno compartido, que GBATEK confirma
   que SÍ detiene la CPU de forma sincrónica) — verificado con la
   batería de 15 checkpoints: los primeros 8 (antes de cualquier
   acceso a EEPROM) vuelven a calzar EXACTO con los valores
   pre-fix/pre-regresión. (2) **Más importante — barrido de frames
   (`tools/trace/inputs/sweep/a_at_{40,60,80,100,130,160,200,250,300}.csv`,
   cada uno presiona A en un frame distinto) muestra que SOLO frame=40
   (el valor específico ya grabado en `to_main_menu.csv`) evita el
   crash — los otros 8 frames probados crashean IDÉNTICO, con o sin
   el fix de DMA.** El fix de DMA es real y queda (corrige una
   calibración genuina de EEPROM, verificada <1% contra BizHawk), pero
   NO es la causa del crash de "voz 8" bajo input real — esa causa
   sigue sin encontrarse. 136/136 tests, 0 regresiones.

   **Bisección retomada (misma fecha, continuación): re-confirmado el
   mecanismo completo contra el código ACTUAL (usando el decompilador
   de Ghidra, no p-code a mano) y localizado un eslabón nuevo nunca
   documentado con esta precisión.** El byte global que fuerza
   "voz=8" en `func_03000094` se escribe UNA sola vez por toda la
   corrida, desde `func_080498e0(2)` ← `func_08041258` ←
   `func_08041244` ← `main()` — el disparador real de "reproducir un
   SFX" (modo 2 = SFX player). Para `a_at_40.csv` (sobrevive) esta
   escritura NUNCA ocurre en 900 frames; para `a_at_60.csv` (crashea)
   ocurre en la 7ª de 426+ llamadas al procesador de eventos de
   audio. Más importante: el `r12` que termina indexando NULL en
   `_user_irq_handler` NO viene de `canal[+0x14]` (conclusión vieja de
   2026-10-21, ahora superada) — viene de `r2 & ~3` donde
   `r2 = mem_read32(canal_ptr - 0x2c)`, un cálculo de posición de
   reproducción hecho más arriba en la MISMA llamada al mixer
   (`func_03000c48.c:804/854`), sin relación directa con ningún campo
   fijo del struct de canal. El bug exacto sigue sin encontrarse —
   requiere decodificar el resto del mixer (1048 bytes) o
   cross-referenciar el motor Sappy/M4A real (pokeemerald). Ver
   `docs/DECISIONS.md` misma fecha para el detalle completo. 136/136
   tests, 0 regresiones — solo investigación, ningún cambio de código.

   **Continuación (misma fecha): descartada la hipótesis de "slot de
   tabla inválido" — leyendo la tabla real de 16 entradas directo de
   los bytes de la ROM, el slot 8 ES un entry real y deliberado
   (`func_030009b0`, compartido con el slot 10) — no es basura.**
   `func_030009b0` hace un `b` (no `bl`) que, por diseño, SIEMPRE
   salta a la MISMA dirección fija (`0x03001c1c`, dentro de la cola
   de `_user_irq_handler`) sin importar el canal — confirma que el
   juego real pasa por esta cadena constantemente, sin crashear. La
   pregunta se redujo a: qué valor tiene `r12` en el instante exacto
   del salto (heredado sin cambios desde el mixer). Rastreado con
   gdb: viene de una comparación posición-vs-largo de reproducción
   del canal SFX, y hay DOS sitios de llamada distintos a este mismo
   mecanismo dentro del mixer con distinta cantidad de argumentos
   (nunca identificado en 15+ entradas anteriores) — hipótesis fuerte
   sin confirmar: hardware real podría retirar este canal por el
   otro camino (3 argumentos en vez de 2), dejando un registro
   distinto. Cross-referencia con pokeemerald (`m4a_internal.h`) no
   fue concluyente — su `struct SoundChannel` es de 0x40 bytes, no
   0x2c como el de esta ROM (motores/compilaciones distintas) — pero
   su reimplementación independiente en Rust (`pokeemerald-rs`) tiene
   bugs reales documentados en esta misma área (retiro de voces
   DirectSound), señal de que la dirección es plausible. Bug exacto
   SIN encontrar — próximo paso: verificar con BizHawk cuál de los
   dos caminos toma hardware real. Ver `docs/DECISIONS.md` misma
   fecha. 136/136 tests, 0 regresiones.

   **Continuación (misma fecha): hallazgo más profundo de toda la
   investigación — el camino reusado de `_user_irq_handler` ESCRIBE
   un valor basura al registro `IE` real, derivado de aritmética de
   posición del mixer.** Decodificado el código entre
   `0x03001c1c`→`0x03001c64`→`0x03001cb0` (nunca antes con este
   detalle): como el salto entra DIRECTO a `L_03001c1c` (saltándose
   el preámbulo que lee IE/IF reales), `r1` queda con una dirección
   heredada (`0x0300115c`) cuyo propio patrón de bits simula el
   chequeo de prioridad real por coincidencia, y el código termina
   escribiendo `REG_IE` (hardware real) con un valor derivado de
   `r2` — pura aritmética de posición de reproducción del mixer, no
   un bit real de interrupción. Verificado DIRECTO contra hardware
   real con un probe nuevo (`tools/trace/mixer_retire_probe.lua`,
   `event.onmemoryexecute` en `0x03000ddc`, input real ya validado,
   SaveRAM limpio): **en 19 ejecuciones reales de este camino,
   `r2` vale EXACTAMENTE 0x0 las 19 veces — en nuestro modelo, la
   corrida que crashea tiene `r2=0xc8` en el mismo punto exacto.**
   Esto descarta definitivamente la idea de que el camino sea
   exclusivo de un SFX corto — lo atraviesan MÚLTIPLES canales
   distintos en hardware real (BGM incluido), reencuadrando una
   asunción de sesiones anteriores. Queda sin resolver la aritmética
   exacta (líneas ~700-886 de `func_03000c48.c`, el ajuste de
   posición cuando el canal cruza el límite de su largo) que
   determina por qué `r2` es consistentemente 0 en hardware real —
   un intento de aislar el canal exacto encontró uno de tipo
   "resampling/BGM", no el de SFX esperado, mostrando que la
   correlación "qué canal → qué corrida" necesita más cuidado. Ver
   `docs/DECISIONS.md` misma fecha para el detalle completo. 136/136
   tests, 0 regresiones — solo investigación.

   **Continuación final (misma fecha): CADENA CAUSAL COMPLETA
   encontrada — es, después de todo, la brecha de calibración de
   ciclos residual ya documentada desde 2026-10-23 (~1%).**
   Decodificada a mano (verificado con gdb en cada paso) la
   aritmética completa de `func_03000c48.c` líneas ~690-890 para el
   canal exacto (`0x020008b4`, aislado sin ambigüedad con un
   breakpoint condicional por ciclo): el mixer calcula cuántos bytes
   le quedan al canal (`local_30`, vía una división real `swi 0x06`
   — nuestra implementación de `swi_div()` da el resultado
   aritméticamente correcto, no es un bug ahí) y ese valor termina
   en `r2` en el instante de `bx r6`. Extendido
   `tools/trace/mixer_retire_probe.lua` para volcar los campos
   reales del canal (`+8`/`+0xc`/`+0x14`) además de los registros:
   **hardware real, para la MISMA muestra de sonido (mismo puntero
   de fin exacto, confirmado), siempre llega a este código con la
   posición a 0-3 bytes del final — nuestro modelo llega con 198
   bytes de margen todavía.** Es la brecha de calibración ya conocida
   manifestándose en un punto muy sensible: un remanente grande
   (200) en vez de chico (0-3) se interpreta, más adelante en la
   cadena ya documentada, como máscara de bits que corrompe `REG_IE`
   de verdad. No es un bug de traducción ni del lifter — cerrarlo de
   raíz requiere seguir cerrando la brecha general de calibración de
   ciclos (trabajo de varias sesiones, ya identificado antes, ahora
   con el porqué exacto documentado). Ver `docs/DECISIONS.md` misma
   fecha. 136/136 tests, 0 regresiones — solo investigación y una
   herramienta de BizHawk extendida.

   **Cierre de esta sesión de bisección (misma fecha): re-medida la
   brecha general (sigue ~1.07%, sin cambios por los fixes de hoy) y
   localizado el verdadero mecanismo — no es el RITMO de reproducción
   de un canal, es a QUÉ SLOT (de 32) se asigna un SFX nuevo al
   apretar A.** Confirmado con gdb (sin input, 70 frames): el canal
   que crashea (`0x020008b4`) está INACTIVO siempre hasta que se
   aprieta A — y para `a_at_40.csv` (sobrevive) tampoco se activa en
   900 frames, se asigna a otro slot. Cuál slot queda libre en el
   momento exacto del input depende del estado de los otros 31
   canales (música de fondo en curso), que SÍ es sensible a la brecha
   de calibración general — mismo origen ya identificado en sesiones
   2026-10-21 a 23, nunca cerrado del todo. **Punto de corte real
   para esta sesión:** el próximo paso concreto es reintentar el
   modelo N/S de wait-states de ROM (revertido dos veces antes por
   regresiones que resultaron ser por el bug de DMA ya corregido hoy)
   midiendo contra `func_08027b88` y el escenario `a_at_60.csv` en
   cada paso. Ver `docs/DECISIONS.md` misma fecha. 136/136 tests, 0
   regresiones.

   **2026-10-30, auditoría instrucción por instrucción (a pedido del
   usuario): la sugerencia del modelo N/S resultó estar mal
   orientada (reduciría el costo total, ensanchando la brecha) --
   descartada por aritmética antes de implementarla.** Un fix real
   sí se encontró: Thumb `BL` (llamada con link) costaba 3 ciclos en
   nuestro modelo, GBATEK dice 4 (`B`=2S+1N=3, `BL`=3S+1N=4,
   verificado con WebSearch). Corregido (`CYCLE_CALL_EXTRA` en
   `tools/lifter/codegen.py`), re-lifteadas las 459 funciones,
   136/136 tests. **Impacto real medido: +21 de los 7354 ciclos de
   brecha** (`bl` a un target estático es poco frecuente en crt0).
   Dos candidatos más (wait-states de video, ya en 0 correctamente)
   descartados con evidencia. **Punto de corte honesto:** cerrar el
   ~1% restante por completo requiere auditar docenas más de
   patrones de instrucción, con retornos cada vez más chicos — mismo
   resultado que los intentos de 2026-10-21 a 24. Ver
   `docs/DECISIONS.md` misma fecha. 136/136 tests, 0 regresiones.

   **RESUELTO EN GRAN PARTE (misma fecha, continuación): cerrado el
   87.6% de la brecha (de ~1.07% a ~0.13%) -- a pedido explícito del
   usuario de investigar otros recomps de GBA en vez de seguir a
   ciegas.** Se clonó `github.com/mstan/gbarecomp` (prior art real,
   nunca antes leído a fondo) solo como referencia de lectura --
   confirmó que nuestro modelo de EWRAM/ROM-como-dato es sano, y
   descartó con evidencia (no sospecha) el buffer de prefetch del
   GamePak (haría el acceso MÁS barato, ensanchando la brecha, y
   además está inactivo durante el crt0 real) y el "DMA
   cycle-stealing" de gbarecomp (sigue siendo un gap ABIERTO en SU
   propio proyecto, no un modelo maduro). **El fix real vino de
   cambiar de método**, inspirado en cómo gbarecomp valida su propio
   modelo: en vez de perseguir el total acumulado de un checkpoint
   lejano, se construyó un microbenchmark aislado sobre un loop real
   y simple (`func_08000288`, la copia `.data` de crt0) y se midió
   DIRECTO contra BizHawk, delta por iteración: **el loop real cuesta
   EXACTO 30/35 ciclos (IWRAM/EWRAM); nuestro modelo predecía 28/33
   -- un déficit de +2 idéntico en ambos casos.** Causa raíz
   verificada con el texto PRIMARIO de GBATEK (WebFetch, no un
   resumen): la tabla de WAITCNT (`4,3,2,8`) son los wait-states
   EXTRA, no el total -- `cycle_mem_access_extra()` reutilizaba
   `cycle_rom_wait_extra()` (que ya resta 1 para el FETCH,
   correctamente) para su propia fórmula de acceso a DATOS de 32
   bits en ROM, restando 1 una segunda vez indebidamente. Fix:
   `cycle_rom_wait_raw()` nueva, sin la resta, usada solo dentro de
   `cycle_mem_access_extra()`. **Verificado: el microbenchmark ahora
   da EXACTO 30/35; el checkpoint general pasó de 681048 (brecha
   -1.065%) a 689313 (brecha +0.132%, real=688402).** 136/136 tests,
   0 regresiones, sin cambio de comportamiento en el crash conocido
   (`a_at_40`/`a_at_60`). Ver `docs/DECISIONS.md` misma fecha para el
   detalle completo y la lección metodológica (microbenchmarks
   aislados, no totales acumulados, para seguir cerrando el 0.13%
   restante).

   **Continuación (misma fecha): dos fixes más -- uno real (doble
   cobro de ROM en DMA), uno intentado y revertido a propósito
   (N/S en el fetch, rompía el fix de crt0 ya verificado).** La
   batería de 15 checkpoints reveló un salto de +127781 ciclos en un
   tramo específico (un `memset` real de 40960 bytes dentro del
   asignador de memoria). Encontrado y corregido: `dma.c` sumaba el
   wait-state de ROM DOS veces (un término viejo de 2026-10-22,
   redundante desde que `cycle_mem_access_extra()` aprendió a cubrir
   ROM el 2026-10-23) -- impacto real: -282 ciclos, no la fuente del
   salto grande. Un microbenchmark nuevo sobre el `memset` (mismo
   método que crt0) mostró que distinguir N/S en el fetch de
   instrucción SÍ da el resultado exacto ahí (14 ciclos, igual que
   real) -- pero implementarlo ROMPIÓ el microbenchmark de crt0 ya
   verificado (de 30/35 exacto a 22/29), confirmando (TERCERA vez en
   dos sesiones distintas) que el acceso a datos y el fetch comparten
   el mismo rastreador de secuencialidad real, y modelarlos por
   separado produce resultados que calzan en un lugar y rompen otro.
   **Revertido a propósito, documentado con precisión** (no en
   silencio) para que una futura sesión no reintente la misma idea
   sin ver este historial. Checkpoint general final: **689031 ciclos
   (real=688402, brecha +629, ~0.091%)**. Sin cambio de
   comportamiento en el crash conocido. Ver `docs/DECISIONS.md`
   misma fecha. 136/136 tests, 0 regresiones.

   **Hallazgo decisivo (continuación final, misma fecha): el crash
   SÍ es una divergencia real -- hardware real, con el MISMO input
   exacto (`a_at_60.csv`, sintético, nunca antes probado contra
   hardware), llega al mismo canal SIN crashear, 2 frames más tarde
   que nuestro modelo.** Verificado directo con BizHawk: real llega
   al mismo canal (mismo puntero de fin de muestra, confirma que es
   la misma situación) con remanente chico en el **frame 63**;
   nuestro modelo llega al evento equivalente (remanente 200, crash)
   en el **frame 61** -- confirmado con `g_hw_frames_done`, no
   estimado. El remanente (`r2=0xc8`) NO cambió ni un ciclo con los
   dos fixes de hoy -- la mezcla de audio avanza en lockstep con el
   reloj de HARDWARE (una vez por VBlank), no con el conteo de
   ciclos de CPU, así que la calibración instrucción-por-instrucción
   no es el lever directo. **El problema real es un desfasaje
   ACUMULADO de 2 FRAMES completos durante el arranque** (crt0 + 29
   subsistemas + escaneo EEPROM), no un error puntual en una
   instrucción -- consistente con por qué cerrar la brecha general a
   <0.1% no alcanzó, y por qué los 3 intentos de modelar N/S
   fallaron: ese nivel de precisión es exactamente lo que se
   necesitaría para cerrar un desfasaje de frames así. Ninguno de
   los fixes reales de hoy queda invalidado -- ambos acercan el
   modelo genuinamente, solo que no alcanzan para ESTE síntoma
   específico. Ver `docs/DECISIONS.md` misma fecha para el detalle y
   el próximo paso real (medir si el desfasaje se acumula gradual o
   de golpe). 136/136 tests, 0 regresiones -- solo medición.

   **Localizado DÓNDE se acumula (misma fecha, continuación final):
   NO es monótono -- oscila en 4 tramos distintos.** Extendido
   `tools/trace/multi_step_probe.lua` con input real + el checkpoint
   de "voz 8", corrido con el mismo `a_at_60.csv` contra BizHawk real
   y contra nuestro modelo. El desfasaje: **+1 frame ya desde
   `main_entry`** (viene de `crt0`, antes de `main()`) → **se
   cancela a 0 durante el escaneo de EEPROM** (`08037c0c`→`08027d54`,
   el mismo tramo del fix de doble-cobro de DMA de hoy) → **cambia
   de signo a -1 entre `08016a48` e `IME_enable`** (nuestro modelo
   le saca ventaja a real) → **salto de +3 (el más grande) DESPUÉS
   de `IME_enable`, en ~32 frames de juego normal, antes del crash**
   -- termina en +2 neto. Conclusión: son VARIOS errores en
   subsistemas distintos que a veces se cancelan y a veces se suman,
   no un solo bug -- confirma que esto es calibración cycle-exact de
   varias sesiones, no una corrección puntual. Candidatos para
   retomar: el tramo `IME_enable`→`voice8_chan0` (el salto individual
   más grande, en juego normal) o el tramo de `crt0` (acotado, antes
   de `main()`). Ver `docs/DECISIONS.md` misma fecha. 136/136 tests,
   0 regresiones.

   **CUARTO intento de N/S en el fetch (misma fecha, continuación):
   gateado por el bit REAL de WAITCNT (prefetch, bit14) en vez de por
   heurística -- pasó AMBOS microbenchmarks aislados exacto por
   primera vez (crt0 30/35, memset 14), pero reventó la batería
   completa de 6 checkpoints: -8 frames (~2.08M ciclos) entre
   `08037c0c` y `08027d54`, mucho peor que el ±1 a +3 frames
   oscilante ya documentado arriba.** Causa: con prefetch ON, casi
   toda instrucción Thumb en código lineal es address-secuencial —
   el descuento se generaliza casi universalmente en vez de aplicar
   solo a loops cortos, y el GamePak real no sostiene ese descuento
   sin modelar profundidad finita de buffer (mismo problema que
   `rwt_prefetch_stall` de gbarecomp). **Revertido en su totalidad**
   (`cycle_hook.c`/`codegen.py` byte-idénticos al commit previo;
   `cycle_hook.h` solo documenta el intento). Re-lifteado, rebuild,
   136/136, 0 regresiones — sin cambio neto en la brecha de
   calibración. Lección: un microbenchmark corto valida la dirección
   de un mecanismo, no su magnitud al generalizar — cualquier intento
   futuro de N/S real necesita modelar profundidad de buffer, no un
   gate binario. Ver `docs/DECISIONS.md` misma fecha para la tabla
   completa.

   **QUINTO intento (misma fecha, a pedido explicito del usuario de
   buscar referencias externas): se encontro y porto el algoritmo REAL
   de mGBA (`GBAMemoryStall`, via `gbarecomp`, cross-validado 495/495
   contra mGBA real) -- implementado, verificado empiricamente,
   TAMBIEN revertido.** Insight real: el descuento depende de si el
   ACCESO A DATO toca el bus del GamePak (>=0x08000000), no de si el
   fetch es secuencial -- explica mecanicamente por que crt0 (lee de
   ROM) y memset (escribe a IWRAM) se comportan distinto. `crt0` dio
   exacto (30) de inmediato; `memset` dio 6-8 en vez de 14 -- se
   encontro y corrigio un bug de orden real (el credito se emitia
   antes de marcar el flag, asi que el marcado lo pisaba), y se
   encontro un caso degenerado (`ws0seq=1`, el valor real que esta ROM
   configura, hace que la formula de credito casi no dependa de cuanto
   dura el acceso) sin resolver la causa raiz final. Se encontro el
   arnes de pruebas real de gbarecomp con anclas GBATEK-verificadas
   (`tests/timing/timing_fixture.S`) que podria resolver esto de forma
   definitiva, pero decodificarlo a mano habria sido una CUARTA
   reconciliacion manual dentro de la misma respuesta -- se decidio
   parar y documentar en vez de arriesgar otro error silencioso.
   Revertido en su totalidad, 136/136, 0 regresiones, sin cambio neto
   en la calibracion. Proximo paso concreto (no repetir desde cero):
   compilar y correr el `timing_test` DE GBARECOMP directamente para
   obtener valores de referencia exactos de un kernel IWRAM-store
   equivalente, en vez de re-derivar su formula a mano. Ver
   `docs/DECISIONS.md` misma fecha.

   **SEXTO intento (misma fecha, a pedido explicito del usuario "dale
   una ultima vuelta: compilar el timing_test de gbarecomp y comparar
   directo"): CERRADO -- por primera vez AMBOS microbenchmarks calzan
   exacto, verificado contra las funciones REALES de gbarecomp (no a
   mano) -- pero esto NO resuelve el crash de "voz 8".**
   `devkitARM` no esta instalado; en vez del pipeline completo del
   fixture ASM se escribio un driver C++ standalone que enlaza directo
   `gba_waitstates.cpp` de gbarecomp (su implementacion real). Se
   confirmo que el credito de prefetch del QUINTO intento YA era
   exacto contra la funcion real (-3) -- el bug real estaba en la
   convencion del fetch: el valor crudo de WAITCNT es la extra
   correcta SIN restar 1, pero SOLO con el prefetch habilitado; con el
   prefetch apagado (crt0) SI hace falta restar 1. Esta regla unica
   da exacto en los 3 casos conocidos (crt0 IWRAM=30, EWRAM=35,
   memset=14). Implementado en el proyecto real, se encontro un
   segundo bug (el credito limpiaba un flag que no deberia tocar --
   en el modelo real el credito es puramente aditivo) y, corregido,
   **`crt0`=30 y `memset`=14 exactos, verificado con gdb real, 136/136
   tests**. Contra la bateria completa de 6 checkpoints: no revienta
   como el 4to intento, pero en el punto exacto del crash
   (`voice8_chan0`) el desfase sigue siendo **-2 frames, IDENTICO al
   ya documentado antes de este trabajo**. Conclusion: el fix es real
   y se mantiene (modelo de fetch ahora mecanicamente correcto,
   verificado contra la fuente de mGBA), pero el N/S del fetch NUNCA
   fue la causa del crash -- esa linea de investigacion queda CERRADA
   (resuelta en si misma, insuficiente para el objetivo final). La
   causa real del crash sigue sin encontrarse. Ver `docs/DECISIONS.md`
   misma fecha para la tabla completa y el procedimiento de
   verificacion.

   Historial completo de la investigación (ya resuelta, dejado como
   referencia de método):

1. **(HISTÓRICO) BLOQUEADOR ANTERIOR: "voz 8" se dispara en nuestro modelo (hardcodeo
   en `generated/func_03000094.c:643-655`) de forma AUTÓNOMA — NO
   depende del input del usuario** — ver `docs/DECISIONS.md` 2026-10-22,
   entrada "GIRO IMPORTANTE". La hipótesis del "pool de canales ya
   divergido" quedó DESCARTADA con evidencia real (el slot 0 en
   hardware real es tan libre como en nuestro modelo). Hipótesis
   vigente: algún evento de audio autónomo (probable jingle de menú) se
   dispara en un momento donde nuestro modelo no encuentra voces
   libres REALES, mientras hardware real sí. **Ya NO hace falta
   `sims_play`+`gdb` (no determinista) para investigar esto** — ver
   la entrada siguiente de `docs/DECISIONS.md` (misma fecha,
   "arnés determinista con input construido y verificado"):
   `tests/runtime/test_boot.c` ahora acepta `BOOT_FRAME_LIMIT` y
   `BOOT_INPUT_CSV` (mismo formato CSV que los probes de BizHawk),
   100% determinista (verificado: dos corridas idénticas producen
   salida byte-idéntica), y **reproduce el bug de punta a punta**
   (`dispatch_call(): 0x00000000`, salto a NULL, con
   `BOOT_FRAME_LIMIT=60 BOOT_INPUT_CSV=tools/trace/inputs/to_main_menu.csv`).
   **ACTUALIZADO (misma fecha, entrada siguiente en DECISIONS.md):** ya
   se usó el arnés para esa comparación — el pool de 32 slots da LIBRE
   en ambos lados (no era el problema). El hallazgo real: hardware real
   **NUNCA ejecuta `func_03000094` ni la cadena que lleva ahí**
   (`func_08040ffc`/`func_0804c878`/`func_030002ec`, 0 llamadas en 900
   frames reales, confirmado con `tools/trace/voice_alloc_probe.lua`).
   La divergencia está DENTRO de `func_0802401c`: lee un bitmask de
   eventos de IWRAM `0x03004250` que en hardware real vale `0x0000`
   pero en nuestro modelo vale `0xfc01` (bit0 set → dispara la cadena
   del crash) — confirmado con `tools/trace/event_selector_probe.lua`.
   Ese `0xfc01` lo escribe `func_0801f168` (línea 978), llamada desde
   `func_08027cac` (el loop principal) con `event_id=1`.
   **GIRO MAYOR 2026-10-23: `func_0801f168` NO tiene ningún bug.**
   Decompilado con Ghidra (`DecompileOne.java`, nuevo) + los 10
   punteros de su literal pool leídos directo del ROM: es el detector
   real de flancos del teclado (lee `REG_KEYINPUT=0x04000130`, calcula
   `pressed = KEYINPUT^0x3FF`, escribe qué bit se apretó RECIÉN este
   frame en `0x03004250`). `0xfc01` (bit0=KEY_A) es la detección
   CORRECTA de que A se apretó — exactamente lo que pide
   `to_main_menu.csv`. **El problema real nunca estuvo en esta cadena**
   (`func_0801f168`/`func_0802401c`/`func_08040ffc`/etc. — todos
   correctos): es que el ASIGNADOR DE VOCES (`func_03000094`, el
   hallazgo ORIGINAL, de antes de toda esta cadena de investigación) no
   encuentra canal libre en el momento exacto en que esto se procesa.
   Como el input llega al mismo frame natural en ambos lados, esto
   apunta de nuevo a la brecha de calibración de ciclos de ~5.5% ya
   documentada (2026-10-21, "modelar ciclos de CPU") — **no hay ningún
   bug de lifting nuevo que corregir en esta cadena puntual.**
   **RESUELTO EN GRAN PARTE 2026-10-23:** bisección (checkpoint por
   EJECUCIÓN de dirección de código fija, no por escritura a datos —
   la vieja quedó obsoleta, el free-list se corrió de lugar en
   memoria) localizó la causa real: `cycle_mem_access_extra()`
   (`src/runtime/cycle_hook.h`) nunca cobraba wait-states de ROM como
   ORIGEN/DESTINO de un `LDR`/`STR` de datos (solo como fetch de
   instrucción) — el crt0 copia `.data` real de ROM a IWRAM/EWRAM con
   un loop de software (no DMA) que lee miles de words de ROM sin
   pagar nada extra por eso. **Corregido** (reusa
   `cycle_rom_wait_extra()`, misma tabla de `WAITCNT`, para datos en
   ROM). **Brecha: de ~5.5% a ~1.08%** (`func_08027b88`: real=688402,
   antes=652558, ahora=681048). 136/136 tests, 0 regresiones.
   **"Voz 8" rastreado hasta el mecanismo final (misma fecha,
   entrada siguiente de DECISIONS.md):** `r12=0xc4` NO es estado de
   canal persistente — es un acumulador LOCAL de pila, interno a UNA
   sola llamada del mixer, que vale ~0xc4 y está perfectamente DENTRO
   de su límite real (`r8=0x114=276`). Confirma al 100% la conclusión
   original (2026-10-21): es un truco real y deliberado del motor de
   audio (reusa este registro para un índice no relacionado de la cola
   de IRQ) — no un bug de lifting ni de calibración general.
   **LOCALIZADO CON PRECISIÓN MILIMÉTRICA (misma fecha, entrada
   siguiente de DECISIONS.md):** nuestro modelo llama al secuenciador
   de audio (`func_03001080`) **21 veces** antes de que
   `func_0802401c` dispare por primera vez; hardware real, **20**
   (`tools/trace/seq_call_count_probe.lua`, SaveRAM limpio) — una de
   más alcanza para explicar el crash (buffer de canal de ~198
   muestras, cada llamada activa consume hasta 276). Dato que complica
   la lectura simple: hardware real ARRANCA el secuenciador 9 frames
   más tarde que nosotros (frame 30 vs 21,
   `tools/trace/seq_first_call_probe.lua`) pero el conteo final da
   casi igual — confirma que el secuenciador no hace trabajo real en
   cada frame que corre, tiene su propio gating interno.
   **MECANISMO COMPLETO DECODIFICADO (misma fecha, entrada final de
   DECISIONS.md):** el gate de `func_080497f8` es un patrón cíclico de
   4 fases ligado a un "índice de buffer DMA" (EWRAM `0x020008b0`,
   incrementado por la IRQ real de recarga del FIFO de DMA Sound vía
   Timer1 — NO por VBlank, a diferencia del secuenciador). Confirmado
   con `gdb`: 2 de cada ~20 llamadas caen en fase "2" y se saltan
   (`gate=0`, cero muestras).
   **CORRECCIÓN FINAL (misma fecha, última entrada de DECISIONS.md):
   `timer.c` auditado — Timer1/DMA Sound YA es cycle-accurate** (corre
   sobre `g_hw_cycles`, el reloj real de hardware vía
   `PPU_CYCLES_PER_LINE`, no sobre nuestra estimación de costo de
   instrucciones) — **no hace falta un proyecto de audio aparte.** La
   causa real es que el secuenciador arranca 9 frames naturales antes
   de lo debido (frame 21 vs 30 real) — como el conteo de frames
   naturales también es reloj-de-hardware-puro, esto ES la brecha
   general de calibración de ciclos actuando sobre el código de
   inicialización que corre ANTES de habilitar el secuenciador.
   **VERIFICADO (misma fecha, última entrada de DECISIONS.md):** la
   cifra de "9 frames" es real y consistente, no un error de medición
   — `func_08027b88` ocurre en frame natural 2 (nuestro) vs 3 (real),
   un desfase de apenas 1 frame ahí (consistente con ~1.08%) que
   **CRECE a 9 frames** hacia el arranque del secuenciador. Confirma
   que hay OTRA fuente de brecha concentrada (misma familia que las
   copias DMA ya arregladas hoy), en algún punto entre esos dos
   checkpoints, todavía sin localizar. **Próximo paso real, bien
   acotado:** repetir la bisección con `exec_cycles_probe.lua`/`gdb`
   dentro de esa ventana específica (frame ~2-3 hasta ~21-30), mismo
   método que ya funcionó hoy.
2. Una vez resuelto lo anterior: seguir jugando y resolviendo
   direcciones nuevas sobre la marcha (`python tools/lifter/
   discover_and_lift.py <dirección>`, reportada por `dispatch_call()`
   en stderr/gdb al explorar `sims_play`). **Herramientas nuevas
   2026-10-23** para acelerar esto: `tools/lifter/
   auto_discover_loop.py` (automatiza el loop reactivo con el arnés
   determinista — hoy no encuentra nada nuevo porque "voz 8" bloquea
   cualquier camino que presione A) y `tools/lifter/
   find_jump_tables.py` (detector estático del idioma de tabla de
   salto, inspirado en la lección de MinishCapRecomp). **Las 13
   entradas de la tabla del mixer (`0x08d6f4a4`) ya están 100%
   catalogadas** (`symbols/functions.csv` 453→460 — las 6 de IWRAM no
   necesitaron reimportar ningún snapshot, el proyecto de Ghidra ya
   tenía el contenido real de la Fase 1).
3. Audio real (`SDL_AudioDeviceID` en `sdl_platform.c`, `audio.c` ya
   tiene la lógica de mezcla implementada desde Fase 4, solo falta la
   salida real) y persistencia de guardado a disco (`save.c` vive solo
   en RAM hoy).
4. **PISTA MUERTA (confirmado 2026-10-23):** `func_0804ca80` ya NO
   cuesta ~188000 ciclos — decodificada por completo (dispara un DMA3
   síncrono + pausa de ritmo vía VCOUNT, no "renderiza texto"), medida
   con instrumentación temporal: 22 llamadas en 900 frames, el loop de
   espera nunca itera, ~2978 ciclos/llamada (~65.500 total). Alguna
   corrección de calibración posterior (wait-states de DMA/EWRAM,
   2026-10-22) debe haberlo resuelto de rebote. **Si se sigue cerrando
   la brecha general, el próximo paso real es RE-MEDIR desde cero
   contra BizHawk** (no seguir este rastro viejo, puede estar obsoleto
   en más de un lugar).
5. Avanzar con las secuencias de input grabadas (`tools/trace/inputs/`),
   corrigiendo la primera divergencia cada vez.

## Fase 4 — Runtime (CERRADA, 2026-10-20)

**Criterio de salida cumplido: los 9 subsistemas del orden sugerido por
el CLAUDE.md (bus de memoria → IRQ y VBlank → DMA → timers → BIOS (SWI)
→ PPU → input → guardado → audio) están implementados, cada uno con
test funcional propio basado en documentación real de hardware
(GBATEK) — 133/133 tests en total.** Avanzar a Fase 5 (primer frame y
jugabilidad) es el siguiente paso natural, pero no se arrancó todavía
(ver arriba).

### Hecho

- **Bus de memoria real implementado** (`src/runtime/bus.c`,
  `bus_init()`/`bus_shutdown()` nuevos en `bus.h`). Mapa de direcciones y
  espejados según GBATEK (EWRAM/IWRAM/paleta/OAM espejados, VRAM con el
  pliegue real de 96 KB no potencia de 2, ROM real cargada del archivo de
  usuario y espejada en las 3 ventanas de wait-state, de solo lectura).
  3 cosas deferidas a propósito, cada una documentada con su paso
  correspondiente más adelante: BIOS (en cero, HLE de SWI pendiente),
  SRAM/EEPROM (protocolo serie real pendiente del paso "guardado"),
  rotación de lecturas no alineadas (sin caso real que la necesite
  todavía). Detalle completo en `docs/HARDWARE.md` y `docs/DECISIONS.md`
  (2026-10-19). Test real: `tests/runtime/test_bus.c` (122/122 tests en
  total, suite completa sigue en verde).
  - `tests/runtime/mem_test_double.c` (el doble que usan los tests de
    funciones lifteadas de la Fase 3) NO se tocó — sigue siendo
    deliberadamente más simple (aborta ante direcciones no soportadas).
    Migrar esos ~120 tests al bus real queda como tarea aparte, no
    decidida todavía.

- **Controlador de IRQ implementado** (`src/runtime/irq.c`/`irq.h`:
  `irq_raise()`/`irq_pending()`/`irq_service()`). `IE`/`IME` son
  almacenamiento plano; `IF` tiene la semántica real de hardware
  (escribir 1 limpia el bit) implementada en `bus.c`. `irq_service()`
  reusa directo `func_03001ba0` (`_user_irq_handler`, ya lifteada y
  probada en Fase 3) — no reimplementa la prioridad de los 13 tipos ni
  el indexado de la tabla de sub-handlers, eso ya existe y funciona.
  **Bug real encontrado y corregido:** `irq_raise()` casi usa
  `mem_write16()` para marcar el bit de IF, pero esa función YA implementa
  el ack (limpia en vez de poner en 1) — se agregó `bus_raise_if()`,
  una primitiva de bus aparte para que los periféricos levanten su
  propio bit sin pasar por la lógica de ack (ver `docs/DECISIONS.md`).
  **Test real end-to-end** (`tests/runtime/test_irq.c`): por el bus
  real, dispara la cadena completa `irq_raise`→`irq_service`→
  `_user_irq_handler`→`dispatch_call` real→VCount real→ack real de IF.
  123/123 tests en total.
  - **`FUN_0801f680` (el handler REAL de VBlank): investigado pero
    DEFERIDO — mucho más grande de lo esperado (342 bytes, gestión de
    "sims"/timers + 8 subsistemas sin investigar, claramente lógica de
    juego, no infraestructura de hardware).** El test de integración
    usa el camino de VCount (ya confirmado de punta a punta) como
    vehículo — alcanza para probar el controlador de IRQ en sí, que es
    el alcance real de esta tarea. Detalle completo en
    `docs/HARDWARE.md`.
  - Disparo automático de VBlank/HBlank/VCount atado al timing real de
    scanline, y `DISPSTAT`: deferidos a propósito al paso "PPU" (no
    existe ningún contador de ciclos/scanlines todavía).

- **Motor de DMA implementado** (`src/runtime/dma.c`/`dma.h`, 4
  canales). **Anclado contra datos reales ya confirmados en Fase 3**
  (`FUN_0803513c`/`08035164`/`08035188`, "ClearGpuMemory"): se
  decodificaron a mano los 3 valores reales de `CNT`
  (`0x8100C000`/`0x85000100`/`0x81000200`) y los 3 dieron EXACTO el
  tamaño real de VRAM/OAM/Paleta con los bits de control coincidiendo
  con GBATEK — el motor se escribió ya verificado contra esos 3 casos
  antes de correr un solo test. `bus.c` dispara el motor desde
  `mem_write16`/`mem_write32` cuando una escritura completa el `CNT` de
  un canal en modo inmediato: mueve los datos de verdad, auto-limpia el
  enable sin repeat, levanta IRQ si corresponde.
  **Deferido a propósito:** modos de inicio no inmediatos
  (VBlank/HBlank/Especial, sin driver de timing todavía), Game Pak DRQ,
  "incrementar y recargar" en modo repeat.
  **Problema de diseño evitado por inspección (no por un test que
  fallara):** el auto-clear del enable no puede usar
  `mem_write16`/`32` (re-entraría al motor) — se escribe directo con
  `mem_write8` sobre el byte alto. Esto forzó separar `irq_service()` en
  `src/runtime/irq_service.c` (aparte de `irq.c`), porque `bus.c` ahora
  necesita `dma.c` necesita `irq_raise()` incondicionalmente, y
  `irq_service()` es la única pieza que arrastra `_user_irq_handler` —
  ver `docs/DECISIONS.md`.
  **Test real** (`tests/runtime/test_dma.c`): escenario sintético +
  **`FUN_0803513c` real ejecutándose por el bus real**, dejando los 96 KB
  de VRAM genuinamente en cero (primera vez que una función lifteada que
  dispara hardware tiene un efecto observable más allá de sus propios
  registros). **124/124 tests en total.**

- **Motor de timers implementado** (`src/runtime/timer.c`/`timer.h`, 4
  canales). **Confirmado contra datos reales del juego**:
  `FUN_08049870` (26 bytes, antes documentada genéricamente como
  "Configuración de Timer0") en realidad arranca `TM0` (`TM0CNT_H=0x80`)
  pero habilita en `IE` el bit de **Timer1** (`0x10`), no Timer0 — el
  patrón real de cascada TM0→TM1 para un tick de baja frecuencia (típico
  de secuenciadores de audio GBA). `bus.c` dispara el motor desde
  `mem_write16`/`32` cuando se completa `CNT_L` (redirige entero al
  motor, nunca almacenamiento plano) o `CNT_H` (plano + aviso). El motor
  mantiene estado interno (`reload` latcheado, `subticks` fraccionario
  del prescaler) que NO vive en ningún registro visible — fiel al latch
  real de hardware documentado en GBATEK.
  **Bug real de TEST (no del motor) encontrado y corregido:** el reset
  entre escenarios del test no limpiaba `CNT_L`, dejando un `reload`
  viejo (`0xFFFF`, elegido para forzar un desborde inmediato) filtrarse
  al escenario siguiente — ver `docs/DECISIONS.md`.
  **Test real** (`tests/runtime/test_timer.c`): desborde/recarga/IRQ,
  prescaler fraccionado entre llamadas, cascada TM0→TM1, y
  `FUN_08049870` real arrancando TM0 por el bus real. **125/125 tests en
  total.**
  **Deferido a propósito** (igual que VBlank/HBlank en DMA/IRQ):
  `timer_step()` no lo dispara nada automático todavía — no existe
  ningún main loop que cuente ciclos reales de ejecución (Fase 5).

- **HLE de BIOS implementado** (`src/runtime/bios.c`/`bios.h` + soporte
  nuevo en `tools/lifter/codegen.py` para traducir `swi`/`svc` de
  verdad, antes ignoradas como cualquier otro `CALLOTHER`).
  **Inventario real de SWI usadas: 11 sitios, no 2** — el primer
  buscador (`FindSwiCalls.java`) solo filtraba por el mnemónico `swi`
  (ARM) y se perdió todas las `svc` (como Ghidra llama a la misma
  instrucción en Thumb). Corregido, aparecieron un cluster de wrappers
  triviales en `0x0804c8c0`-`0x0804c8f0`: CpuSet, CpuFastSet, Div (x3),
  LZ77UnCompVram, ObjAffineSet, RLUnCompVram, VBlankIntrWait.
  **Hallazgo real importante:** `FUN_0804c8c4`/`FUN_0804c8ec`, que
  Fase 3 documentó como "no-ops", en realidad llaman a BIOS real
  (CpuSet y VBlankIntrWait) — parecían no-ops porque el lifter viejo
  ignoraba la SWI en silencio. **3 tests de Fase 3 corregidos**
  (`test_func_08047724`, `test_func_08016a48`, `test_func_08039e78`):
  verificaban solo registros, nunca el contenido de memoria, así que
  "pasaban" sin detectar que ahora disparan copias `CpuSet` reales de
  ROM a IWRAM — se actualizaron para confirmar el contenido real
  copiado (decodificado de los argumentos reales del literal pool).
  **Bug real del lifter encontrado y corregido, antes de que afectara
  ningún test:** el campo de SWI tiene ancho distinto según el modo
  (ARM 24 bits con `>>16`; Thumb 8 bits directo) — el primer intento
  asumió siempre ARM, dando SWI 0 en vez de 11 para toda instrucción
  Thumb. Ver `docs/DECISIONS.md` (2026-10-19) para el detalle completo
  de ambos bugs.
  **Implementadas:** Div, CpuSet, CpuFastSet (deterministas).
  **Deferidas a propósito:** VBlankIntrWait/Halt-family (necesitan el
  loop real de Fase 5), ObjAffineSet (necesita la tabla de seno real
  de la BIOS, no shippeada), LZ77/RL decompression (algoritmos reales,
  sin llamador confirmado más allá del wrapper trivial).
  **126/126 tests en total** (incluidos los 3 de Fase 3 corregidos).

- **Timing real de la PPU implementado — primer corte** (de un
  subsistema mucho más grande, ver `docs/DECISIONS.md` para la
  justificación del recorte): `src/runtime/ppu.c`/`ppu.h`, el contador
  real de scanline/dot (`VCOUNT`/`DISPSTAT`) y el disparo de
  VBlank/HBlank/VCount-match. Cierra dos cosas deferidas en pasos
  anteriores sin trabajo extra: IRQ real de esos 3 tipos, y los modos
  de inicio VBlank/HBlank del motor de DMA (`dma_trigger_timing()`
  nueva, reusa el motor inmediato ya existente).
  **Bug real de diseño encontrado por el primer test:** `advance_line()`
  sumaba una línea de más (doble incremento) — el síntoma fue sutil,
  algunos asserts pasaban por casualidad. Corregido. Ver
  `docs/DECISIONS.md` (2026-10-19) para el detalle completo.
  **Deferido a propósito:** renderización real de píxeles (fondos,
  sprites, blend, ventanas — la parte grande de "PPU"), `DISPCNT`, modo
  "Especial" de DMA.
  **127/127 tests en total.**

- **Renderizador de fondos en modo texto implementado**
  (`src/runtime/bg_render.c`/`bg_render.h`). **Investigar dónde el
  juego configura `DISPCNT` no dio resultado concreto** (4 intentos
  distintos, ver `docs/DECISIONS.md`) — probablemente vive en código
  sin catalogar todavía. Pivot: implementado como infraestructura
  genérica fiel a GBATEK, probada con datos sintéticos (mismo criterio
  que `CpuSet`/`CpuFastSet` en BIOS). Renderiza UNA capa de fondo (4bpp/
  8bpp, los 4 tamaños de mapa con selección real de bloque por
  cuadrante, flip H/V, scroll con wraparound, transparencia real del
  índice de paleta 0) sin mezclar con otras capas ni sprites todavía.
  **128/128 tests en total.**

- **Renderizador de sprites (OAM) implementado**
  (`src/runtime/obj_render.c`/`obj_render.h`). **Verificado contra
  documentación real antes de implementar** (3 fuentes vía
  WebSearch/WebFetch, ver `docs/DECISIONS.md`): confirmó un quirk real
  no obvio (direccionamiento de tiles de sprites SIEMPRE en granos de
  32 bytes, incluso en 8bpp — al revés que los fondos) y corrigió una
  suposición inicial equivocada (bits de flip en `attr1` son 9/10, no
  12/13) ANTES de escribir código. `obj_render_sprite()` renderiza un
  sprite con transparencia real (no pisa lo ya dibujado, para poder
  componer varios), las 3 formas × 4 tamaños reales, 4bpp/8bpp, flip
  H/V sobre el sprite completo, mapeo 1D/2D, y recorte real contra el
  borde de pantalla. **Deferido a propósito:** sprites afines, mosaico,
  modo semi-transparente/ventana, compositado de prioridad.
  **129/129 tests en total.**

- **Compositor multi-capa implementado**
  (`src/runtime/compositor.c`/`compositor.h`) — **cierra el bloque de
  "PPU" de esta fase** (timing real + fondos + sprites + compositado,
  las 4 piezas funcionando juntas). Reglas de empate verificadas
  contra documentación real (ver `docs/DECISIONS.md`): a igual
  prioridad, el sprite gana sobre cualquier fondo; entre fondos,
  BG0>BG1>BG2>BG3; entre sprites, gana el índice OAM más bajo. Color
  de "backdrop" = entrada 0 de la paleta de fondos. Algoritmo: pintor
  de atrás (prioridad3) hacia adelante (prioridad0), reusando
  `bg_render_text_layer()`/`obj_render_sprite()` SIN modificar su
  comportamiento ya probado. Soporta modos de video 0 y 1 completos;
  modos 2 (fondos afines) y 3-5 (bitmap) solo dibujan sprites sobre el
  backdrop todavía. **130/130 tests en total.**

- **Input real implementado** (`src/runtime/input.c`/`input.h`).
  `KEYINPUT` tiene la semántica real de hardware (bit en 0 = tecla
  presionada, al revés de lo intuitivo): `input_set_keys()` recibe una
  máscara "humana" (1=presionado) y la invierte antes de escribirla.
  `input_check_irq()` implementa las dos condiciones reales de
  `KEYCNT` (OR: cualquiera de las teclas seleccionadas; AND: todas a la
  vez) y levanta `IRQ_KEYPAD` cuando corresponde. **Deferido a
  propósito:** nada llama a estas funciones todavía de forma automática
  -- eso es el loop real de input del usuario, trabajo de Fase 5. Test
  real: `tests/runtime/test_input.c`. **131/131 tests en total.**

- **Controlador de EEPROM implementado** (`src/runtime/save.c`/
  `save.h`, octavo subsistema -- "guardado"). Protocolo serie real
  (GBATEK "GBA Cart Backup EEPROM") verificado contra documentación
  antes de implementar: 1 bit por cada unidad de 16 bits transferida
  por DMA hacia/desde el puerto fijo `0x0DFFFF00`-`0x0DFFFFFF`.
  **No se pudo confirmar si el chip real de este juego es de 512 bytes
  (direcciones de 6 bits) o 8 KB (14 bits)** (ni por búsqueda ni por el
  único repo de referencia encontrado, que se descartó por no ser
  confiable -- ver `docs/DECISIONS.md`): el controlador se diseñó
  agnóstico al tamaño, infiriendo el ancho real de dirección de la
  cantidad real de bits de cada pedido (9/17=lectura, 73/81=escritura),
  igual que hace hardware real. Intercepta `dma.c` en vez de pasar por
  almacenamiento plano (mismo patrón que usaría después el FIFO de
  audio). Test real de punta a punta vía DMA real (arma el bitstream en
  RAM, dispara un canal de DMA real apuntando al puerto fijo):
  `tests/runtime/test_save.c`. **132/132 tests en total.**

- **Motor de audio (DMA Sound) implementado** (`src/runtime/audio.c`/
  `audio.h`) -- **noveno y último subsistema, cierra la Fase 4
  completa.** Acotado a propósito a los canales A/B de DMA Sound (los
  4 canales PSG clásicos no tienen evidencia de uso en este juego,
  deferidos -- ver `docs/DECISIONS.md`). FIFO circular real de 32 bytes
  por canal, reset vía los bits de `SOUNDCNT_H`, consumo de una muestra
  por desborde de Timer0/Timer1 (elegible independientemente por
  canal, confirma el mecanismo de hardware ya documentado en Fase 1:
  "VBlank->secuenciador->mixer->DMA-Timer1"), mezcla final centrada en
  `SOUNDBIAS` con clamp real a 10 bits sin signo. `dma.c` intercepta
  `FIFO_A`/`FIFO_B` igual que el puerto de EEPROM.
  **Bug real de diseño encontrado y corregido ANTES de escribir el
  test** (no por un test fallando): GBATEK documenta que el pedido
  real de recarga por Timer/FIFO ("Especial") SIEMPRE mueve exactamente
  4 words (16 bytes), ignorando `CNT_L` por completo, y que la
  dirección fuente tiene que persistir entre pedidos sucesivos -- sin
  eso, un buffer de sonido más largo que 16 bytes nunca terminaría de
  reproducirse completo. Corregido en `dma.c`, pero **solo para el
  camino de disparo real "Especial"**: un llenado inmediato fuera de
  ese modo (ej. el que hace un driver real al arrancar el streaming)
  sigue respetando `CNT_L` como cualquier otra transferencia normal.
  `timer.c` ahora llama `audio_on_timer_overflow()` en el desborde real
  de TM0/TM1. Test real de punta a punta vía DMA real + consumo real
  (incluye el disparo real de dos recargas sucesivas, confirmando que
  la segunda no relee el buffer de la primera): `tests/runtime/test_audio.c`.
  **133/133 tests en total -- con esto los 9 subsistemas de la Fase 4
  están implementados y probados.**

### Siguiente paso (al retomar)

Fase 4 cerrada -- ver la sección "Fase actual: Fase 5" más arriba.

<!-- Puntos todavia abiertos dentro del bloque PPU/misc de Fase 4, no
bloquean el cierre (no eran parte del criterio de salida) pero quedan
anotados para cuando se retomen en Fase 5 o en una sesion aparte: -->

1. Ampliar el compositor existente (sin rehacerlo): sprites afines,
   fondos afines (modos 1/2), modos bitmap (3-5), mosaico, ventanas,
   blend.
2. Decidir cómo inicializar los literal pools de funciones copiadas a
   IWRAM (ver el hallazgo en `docs/DECISIONS.md`) — relevante para cuando
   el runtime real tenga que reproducir el copy-to-IWRAM del arranque.
3. Candidatas para sesión aparte, no bloquean nada de lo de arriba:
   decodificar `FUN_0801f680` (el handler real de VBlank) y sus 8
   dependencias; investigar el código sin catalogar donde
   probablemente vive la configuración real de `DISPCNT` (el hueco
   `0x08000400`-`0x08000618`, o el SWI huérfano en `0x0804be06`).

## Fase 3 — Lifter (CERRADA, 2026-10-19)

**Criterio de salida cumplido al pie de la letra: el lifter traduce el
100% de las funciones conocidas (390/390, `symbols/lift_status.csv`) a C
que compila.** Las últimas 6 (el lector de bitstream multi-entrada con
cola compartida, ver abajo) se resolvieron implementando
`ExportPcodeRange.java` + `--range-end` en `lift.py`/`lift_all.py` —
p-code por rango de direcciones en vez de por `Function` de Ghidra,
evitando el `OverlappingFunctionException` que bloqueaba el enfoque
anterior. 120 funciones tienen además test funcional real (no solo
"compila"), incluyendo las 6 recién cerradas (121 tests en total con
`test_pcode_ops`). Avanzar a Fase 4 (Runtime) es el siguiente paso
natural; seguir sumando tests funcionales a las ~270 funciones
restantes que todavía solo "compilan" sigue siendo válido en paralelo
pero ya no es requisito de fase.

**Fase 1 cerrada (2026-10-17).** Criterio de salida cumplido: lista de
funciones con modo y límites revisada (`symbols/functions.csv`, 389
funciones — validadas estadísticamente y por lectura manual de
pseudocódigo/desensamblado real de una muestra representativa, incluyendo
el pipeline completo de audio) y `docs/HARDWARE.md` con los hallazgos.
Los dos ítems que quedaban como pendientes permanentes (marca exacta del
motor de sonido y compilador original) se resolvieron en la Fase 3,
usando evidencia real de desensamblado (ver "Hecho" más abajo y
`docs/HARDWARE.md`): motor = **Sappy/M4A (MP2K)**; compilador = **GCC
para el código del juego, ARM-ADS/RVCT para la librería Sappy enlazada**.

La Fase 2 (BizHawk, trazas golden) queda como infraestructura disponible
para seguir ampliando la Fase 1 cuando haga falta (ver "Código copiado a
IWRAM" en `docs/HARDWARE.md` — ese flujo combinado sigue siendo válido y
reutilizable, no es exclusivo de una fase).

### Hecho (Fase 3 — arranque)

- **Arquitectura del lifter definida y validada end-to-end.** Traduce
  desde el **P-code de Ghidra** (no texto de ensamblador) — uniforme entre
  ARM/Thumb, y los flags de CPSR ya vienen resueltos instrucción por
  instrucción como pseudo-registros separados (`CY`/`ZR`/`NG`/`OV`), así
  que no hace falta reimplementar la semántica de cada instrucción ARM a
  mano. Detalle completo y alternativas descartadas en `docs/DECISIONS.md`.
- `src/runtime/cpu.h`: struct `CpuState`, un campo por cada registro base
  del lenguaje ARM de Ghidra (r0-r12, sp/lr/pc, flags, pseudo-registros de
  SLEIGH).
- `src/runtime/bus.h`, `src/runtime/dispatch.h`: contratos del bus de
  memoria y del dispatcher de saltos indirectos (implementaciones reales
  pendientes para Fase 4; por ahora solo declaraciones + dobles de prueba
  en `tests/runtime/`).
- `src/runtime/pcode_ops.h`: helpers de acarreo/overflow
  (`pcode_carry32`, `pcode_scarry32`, `pcode_sborrow32`), con tests
  unitarios de casos borde (`tests/runtime/test_pcode_ops.c`, pasa).
- `tools/lifter/ghidra_scripts/ExportPcode.java`: exporta el P-code de una
  función a un formato de texto simple. `tools/lifter/pcode_parser.py` +
  `tools/lifter/codegen.py`: lo parsean y traducen a C. `tools/lifter/
  lift.py`: orquesta todo (corre Ghidra headless, genera el `.c` en
  `generated/`, que nunca se commitea).
- **Primera función lifteada y probada de punta a punta:** `FUN_08000288`
  (la rutina tipo memcpy que copia palabras de 32 bits — loop, dos
  branches condicionales, cómputo de flags completo). Compila, y
  `tests/runtime/test_func_08000288.c` confirma que reproduce el
  comportamiento real del hardware, incluyendo el redondeo hacia arriba a
  múltiplo de 4 (fidelidad, no "corrección" — ver CLAUDE.md principio 2).
- **Segunda y tercera función lifteadas y probadas: `FUN_0801fa28`
  (el handler de interrupción VCount, Thumb) + su dependencia
  `FUN_0804ccf0`** (trampolín `bx r0` de una instrucción). Confirma que el
  P-code es realmente uniforme entre ARM y Thumb (misma lista de opcodes),
  ejercita push/pop multi-paso (`mult_addr`) y la lectura de constantes
  reales del literal pool en ROM. `tests/runtime/mem_test_double.c` se
  amplió para servir EWRAM/IWRAM/I/O de escritura + ROM real de solo
  lectura (cargada de `rom/baserom.gba` en tiempo de test, vía
  `ROM_PATH` inyectado desde CMake — la ROM no se commitea).
- **Bug real encontrado y corregido con el heurístico de `BRANCHIND`:**
  la primera versión trataba cualquier `BRANCHIND` al final de una función
  como `return;` (asumiendo el idiom de retorno `pop {rN}; bx rN` de
  Thumb-1/ARMv4T). Rompía con `FUN_0804ccf0`, que es un trampolín genuino
  de una sola instrucción (`bx r0`) — nunca guardó `lr`, así que no puede
  ser un "retorno". Corregido exigiendo también que la función haya
  guardado `lr` en memoria en algún punto (`push {..., lr}`). Detalle y
  limitación conocida del heurístico en `docs/DECISIONS.md`.
- Se agregó soporte para dereferencia implícita de literal pool: un
  varnode `RAM` usado como operando (no como destino de salto) se traduce
  como `mem_read` — necesario para `ldr rX,[dirección_fija_en_ROM]`.
  También se agregaron declaraciones forward automáticas para cualquier
  función llamada directo (cada `.c` generado es su propia unidad de
  compilación).
- `CMakeLists.txt`: función `add_lifted_function_test()` reutilizable para
  no repetir boilerplate por cada función nueva que se prueba.
- **Cuarta función lifteada y probada: `FUN_03000afc`** (rutina de
  limpieza rápida, 4 palabras por vuelta vía `stmia` de verdad — no
  push/pop de a uno). Confirma que el mecanismo `mult_addr` generaliza
  sin cambios de **1 a N registros en una sola instrucción**. El test
  también confirma el truncamiento (no redondeo) del contador de vueltas
  (`r1 >> 2`) — fidelidad al hardware, no "corrección".
- **Quinta función lifteada y probada, y primer uso real del dispatcher:
  `FUN_03001ba0`** — el manejador maestro de interrupciones del GBA (ver
  `docs/HARDWARE.md`). Hace un `BRANCHIND` genuino (no el idiom de
  retorno) para despachar a uno de sus 13 sub-handlers. `src/runtime/
  dispatch.c` reemplazó al doble de prueba: tabla `{dirección, función}`
  armada a mano, probada de punta a punta despachando realmente a
  `FUN_0801fa28` (la VCount, ya lifteada antes) — sus efectos (contador
  incrementado) se confirman del lado del test. Detalle completo,
  incluido un hallazgo de arquitectura importante para la Fase 4 (los
  literal pools de funciones copiadas a IWRAM necesitan que esa memoria
  se pre-pueble en algún momento; por ahora el test lo hace a mano) en
  `docs/DECISIONS.md`.
- Cobertura de opcodes de P-code soportados hasta ahora: `COPY`,
  `INT_ADD`, `INT_SUB`, `INT_AND`, `INT_OR`, `INT_XOR`, `INT_NEGATE`,
  `INT_2COMP`, `INT_LEFT`, `INT_RIGHT`, `INT_SRIGHT`, `INT_ZEXT`,
  `INT_SEXT`, `SUBPIECE`, `INT_EQUAL`, `INT_NOTEQUAL`, `INT_LESS`,
  `INT_SLESS`, `INT_LESSEQUAL`, `INT_SLESSEQUAL`, `INT_CARRY`,
  `INT_SCARRY`, `INT_SBORROW`, `BOOL_NEGATE`, `BOOL_AND`, `BOOL_OR`,
  `BOOL_XOR`, `LOAD`, `STORE`, `CBRANCH`, `BRANCH`, `CALL`, `CALLIND`,
  `BRANCHIND`, `CALLOTHER` (no-op), `RETURN`, `INT_MULT`. Cubre funciones
  ARM y Thumb con loops, condicionales, push/pop/LDM/STM multi-registro,
  aritmética de 32 bits (incluida multiplicación) y despacho indirecto
  real; **no probado todavía**: tamaños de 8/16 bits en
  `INT_CARRY`/`INT_SCARRY`/`INT_SBORROW` (rechazados explícitamente por
  ahora), `MRS`/`MSR` sobre campos de CPSR fuera de `_cf` (aparecieron en
  `FUN_03001ba0` y ya funcionaron sin cambios, pero no se probó una
  variante distinta a mano).
- **Lift masivo: 383/389 funciones (98%) traducen, compilan y linkean
  limpio, todas juntas, en un solo intento.** `tools/lifter/lift_all.py` +
  `tools/lifter/ghidra_scripts/ExportAllPcode.java` (una sola corrida de
  Ghidra para las 389, en vez de 389 invocaciones separadas). Solo hizo
  falta agregar un opcode (`INT_MULT`, trivial). Reporte completo en
  `symbols/lift_status.csv` (commiteado: es metadata de cobertura de la
  herramienta, no contenido de la ROM). **Las otras 6 (1.5%) se detectan y
  rechazan explícitamente** (`MalformedFunctionBoundaryError`, nueva) en
  vez de forzar una traducción cuestionable: son el clúster de "helpers de
  shift con entrada implícita" ya identificado en Fase 1, con límites de
  función mal puestos por Ghidra (una rama condicional salta de una
  "función" a otra — el CLAUDE.md pide parar y corregir `symbols/` en este
  caso, no adivinar). De paso se encontró y resolvió un caso relacionado
  pero distinto: un `BRANCH` incondicional fuera de la función (un thunk
  de 4 bytes, `thunk_FUN_080000c0`) sí es representable limpio como
  tail-call.
- **Importante: "compila" no es "correcto".** El 98% es un termómetro de
  cobertura del traductor (reconoce la sintaxis), no una garantía de
  comportamiento. Detalle completo en `docs/DECISIONS.md`.
- **Sexto y séptimo test funcional: el arranque real de la ROM, de punta
  a punta.** `FUN_080000c0` (justo después del header de 192 bytes) y
  `FUN_08000000` (la única instrucción en la dirección `0x08000000` — el
  verdadero primer punto de entrada de toda la ROM, un tail-call a
  `FUN_080000c0`). Ambos tests confirman la secuencia exacta que ejecuta
  el hardware real al bootear: stack de modo IRQ (`0x03007FA0`) → modo
  System (`0x03007E00`) → vector de interrupción inicial instalado en
  `0x03007FFC` (conecta directo con la investigación de Fase 1 del
  manejador de interrupciones real) → salto a `0x080000ec` para seguir en
  Thumb. **Primera vez que se verifica explícitamente el resultado de un
  cambio de modo (`MSR`)**, no solo que el código compile. Nuevo doble de
  prueba reutilizable: `tests/runtime/dispatch_record_stub.c` (registra el
  destino del salto en vez de llamarlo o abortar — útil quando el destino
  todavía no es una función catalogada, como acá con `0x080000ec`).
- **Octava función sembrada, lifteada y probada: `FUN_080000ec`** — el
  último tramo del arranque antes de `main`. Estaba desensamblada por
  Ghidra pero sin límites de función propios (alcanzada solo por un salto
  indirecto resuelto estáticamente desde `FUN_080000c0`); se sembró con un
  script nuevo y reutilizable, `tools/analysis/ghidra_scripts/
  SeedFunctionAt.java` (dado un address + modo ARM/Thumb, crea la función
  sin romper el contexto ya resuelto por Ghidra — ver el fix de
  `ContextChangeException` en `docs/DECISIONS.md`). `symbols/functions.csv`
  pasó de 389 a 390. Hace dos copias ROM→RAM reales vía `FUN_08000288`
  (ROM `0x08FDA478` → IWRAM `0x03000000`, 5552 bytes; ROM `0x08FDBA28` →
  EWRAM `0x02000000`, 10232 bytes — el mecanismo real detrás de "código
  copiado a IWRAM en runtime", ver `docs/HARDWARE.md`) y después salta a
  la dirección real de `main` (`0x08025C0C`) vía `CALLIND` genuino
  (`mov lr,pc; bx r1`). El test funcional (`tests/runtime/
  test_func_080000ec.c`) compara las dos copias byte a byte contra la ROM
  real y verifica ambos destinos de `dispatch_call` con
  `dispatch_record_stub.c` (ampliado para registrar hasta 8 llamadas, no
  solo la última, porque el loop-back de `FUN_080000c0` dispara un segundo
  despacho si `main` "vuelve"). De paso confirmó que el lifter ya limpia
  correctamente el bit de Thumb del puntero crudo del literal pool antes
  de pasarlo a `dispatch_call` (bug inicial estaba en el test, no en el
  código generado — se verificó la causa raíz antes de "corregir" nada).
  Mass-lift re-verificado tras el cambio: 384/390 (98%), mismo clúster de
  6 fallas conocidas.
- **Novena función con test funcional real: `FUN_08025c0c`, que es
  `main`** (la dirección real a la que salta `FUN_080000ec`). Es mucho
  más grande que las anteriores: llama a 31 funciones por `CALL` directo
  (29 en una fase de inicialización + 2 dentro de un bucle infinito que
  nunca retorna — correcto, así es el `main` real de un juego de GBA).
  Dos técnicas de test nuevas para no bloquear esta tarea detrás de 31
  tareas no planeadas (entender cada subsistema) ni renunciar a probarla
  por "nunca retorna": `tests/runtime/main_subsystem_stubs.c` (dobles que
  solo registran orden/argumentos de las 31 llamadas directas; nueva
  opción `EXTRA_SOURCES` en `add_lifted_function_test()` de
  `CMakeLists.txt` para poder linkearlos) y una salida de arnés de prueba
  con `setjmp`/`longjmp` en el stub de la función llamada en cada vuelta
  del bucle. El test verifica: la configuración de `REG_WAITCNT`
  (wait-states + prefetch, estándar del AGB SDK), el orden exacto de las
  29 llamadas de inicialización con sus argumentos reales donde aplica, y
  la aritmética completa del bucle de "catch-up" (un escenario inicial
  elegido para que el camino sea 100% determinista, derivado del p-code
  real, no ajustado para que el test pasara). Hallazgo real de paso:
  `FUN_0804c8ec` (llamada sin condición en cada vuelta) es un no-op
  genuino en este build (no toca memoria ni I/O). Detalle completo,
  incluidas las alternativas descartadas, en `docs/DECISIONS.md` y
  `docs/HARDWARE.md`.
- **Décima función con test funcional real: `FUN_08027cac`** (la función
  que `main` llama condicionalmente dentro de su bucle de catch-up).
  Confirma que `0x03004280`, `0x03004290` (tabla de IRQ), `0x0300430c` y
  `0x03004310` **no son direcciones sueltas: son todas parte de un único
  bloque de estado global en IWRAM** que arranca en `0x03004280` (tabla
  completa de offsets en `docs/HARDWARE.md`). Mismo patrón de stubs para
  llamadas directas que `main` (`tests/runtime/
  frame_update_subsystem_stubs.c`, reusando la técnica `EXTRA_SOURCES`).
  **Bug real de TEST encontrado y corregido** (no de codegen): el p-code
  usa `0 - X` (negación aritmética de dos complementos) para varias
  máscaras de bits, que da un resultado DISTINTO de `~X` (NOT bitwise)
  para literales con más de un bit puesto (`0x11`, `0x81`) — se confundió
  esto al derivar el valor esperado a mano; el test falló, se investigó
  la causa raíz con prints temporales en el `.c` generado (nunca se
  commitea, se revirtieron después) antes de corregir la aserción.
  Detalle completo, incluida la regla práctica para no repetir el error
  leyendo p-code futuro, en `docs/HARDWARE.md`.
- **Herramienta nueva de triage: `tools/analysis/scan_io_register_hits.py`.**
  Lee, para cualquier función ya lifteada, los valores reales que sus
  literal pools apuntan en ROM y los cruza contra una tabla de registros
  de I/O de GBATEK — detecta a qué subsistema pertenece una función sin
  decompilarla a mano. Corrido sobre las 384 funciones que compilan:
  confirma lo ya conocido (`FUN_0801f680`=VBlank, `FUN_0801fa28`=VCount)
  y da **hipótesis con evidencia concreta** (sin confirmar con test
  todavía) para varios de los subsistemas sin nombrar que llaman
  `main`/`FUN_08027cac` — habilitar IRQ de VBlank, lectura de pad,
  blend/fade, driver de Direct Sound, un cluster de comunicación serie
  que coincide con "GCN Link" del menú, init de fondos, windowing, y 4
  candidatos para los sub-handlers de IRQ de Timer0/HBlank/Timer3|Serial
  que quedaban pendientes desde Fase 1. Ningún nombre se escribió en
  `symbols/functions.csv` todavía (son candidatos, no verificación).
  Tabla completa en `docs/HARDWARE.md`.
- **Pendiente histórico de Fase 1 RESUELTO: los 13 slots de la tabla de
  IRQ en `0x03004290` quedaron identificados.** Se re-grabó la traza al
  menú principal con `--keep-scratch` y se leyeron los 13 dwords directo
  del `frame1049_iwram.bin` (lectura cruda con Python, sin pasar por
  Ghidra). La posición de cada slot coincide con el orden de prioridad ya
  reconstruido por desensamblado en Fase 1, Y cada handler candidato
  escribe como constante inmediata el bit de IE/IF real de GBATEK para su
  tipo de interrupción (doble evidencia independiente) — `HBlank` =
  `FUN_0801f9f0` (bit `0x02`), `Timer0` = `FUN_0801fa60` (bit `0x08`),
  `Timer3|Serial` = `FUN_0801fa88` (bit `0x40`). Los 7 slots restantes
  (`Timer2`/`DMA0-3`/`Keypad`+1) comparten `FUN_0801fab0`, un handler
  genérico de 2 bytes (`bx lr`) para tipos de IRQ sin uso en este juego.
  Se descartó `FUN_0801f998` como candidato (mismo patrón de registros,
  pero no aparece en la tabla real — queda sin explicación). Detalle
  completo en `docs/HARDWARE.md`.
- **Tests funcionales reales de los 4 sub-handlers de IRQ recién
  identificados (11ª a 14ª función con test): `FUN_0801f9f0` (HBlank),
  `FUN_0801fa60` (Timer0), `FUN_0801fa88` (Timer3|Serial),
  `FUN_0801fab0` (el genérico de 2 bytes compartido por los tipos sin
  uso).** Los tres primeros comparten exactamente las mismas tres
  direcciones de literal pool que la VCount ya confirmada (puntero de
  estado `0x03004280`, `REG_IF`, IE shadow en IWRAM `0x03001da0`), y cada
  uno incrementa su propio contador en un offset distinto del mismo
  struct de estado global (HBlank `+0x24`, Timer0 `+0xC`, Timer3|Serial
  `+0x18` — más offsets confirmados de ese bloque, sumados a los de
  `FUN_08027cac`). Los 4 tests pasaron en el primer intento (14/14 en
  total). Detalle en `docs/HARDWARE.md`.
- **`FUN_0801f8a8` confirmada con test real (15ª función): habilita la
  interrupción de VBlank.** Pone `IME=1` PRIMERO, después `IE=0x11`
  (`VBlank`+`Timer1`) y `DISPSTAT=0x08` — orden inverso al "canónico" del
  AGB SDK, fidelidad al p-code real, no se corrigió.
- **Tres funciones más de las 29 que llama `main` sin nombrar, con test
  real (16ª a 18ª): `FUN_08047724`, `FUN_08041244`, `FUN_0803530c`.**
  - `FUN_08047724`: arma 3 argumentos y llama a `FUN_0804c8c4`, que
    resultó ser otro no-op real (`bx lr`, 4 bytes) — toda la llamada no
    tiene efecto observable en este build. Bug real de TEST encontrado y
    corregido: la primera versión esperaba que `r0` siguiera con el
    primer argumento después de volver, pero el epílogo de esta función
    hace `pop {r0}; bx r0` (idiom de retorno de Thumb-1) y pisa `r0` con
    la dirección de retorno — comportamiento correcto del código
    generado, la aserción del test estaba mal.
  - `FUN_08041244` y `FUN_0803530c`: cada una llama a una función todavía
    sin investigar (`FUN_08041258` de 62 bytes, `FUN_08027864` de 120
    bytes) — se stubearon individualmente (`tests/runtime/
    stub_func_08041258.c`, `stub_func_08027864.c`) para probar la lógica
    propia de cada wrapper sin tener que entender esas dependencias
    todavía.
  - `FUN_0801f168` (candidato a "lectura de pad") se investigó pero
    quedó **deferida**: 342 bytes, con un loop que procesa 3 fuentes de
    pad — demasiado grande para este lote, necesita su propia sesión
    enfocada.
  - 18/18 tests pasan en total.
- **Cuatro funciones más de las 29 de `main` (19ª a 22ª): `FUN_0801f304`,
  `FUN_080350a4`, `FUN_0803e448`, `FUN_0803e460`.**
  - `FUN_0801f304` y `FUN_080350a4`: trampolines puros de 14 bytes (push
    `lr`, llamar a dos dependencias sin argumentos, pop, volver) —
    mismo patrón, se stubearon las 4 dependencias (`FUN_0801f314`+
    `FUN_0801f0e4`, `FUN_080350b4`+`FUN_08035128`) solo para confirmar
    el orden de llamada.
  - `FUN_0803e448` (llamada por `main` con `r0=5`): trivial, escribe el
    argumento directo en `0x0300217C`.
  - `FUN_0803e460` (llamada por `main` con `r0=1`): función "set/clear
    bit" sobre `0x03002180` — `r0!=0` limpia el bit 0, `r0==0` lo
    prende (sentido inverso al que uno asumiría a primera vista,
    fidelidad al p-code real). Probada con ambas ramas.
  - 22/22 tests pasan en total.
- **Tres funciones más de las 29 de `main` (23ª a 25ª): `FUN_0800ad04`,
  `FUN_08039184`, `FUN_0800d564`.**
  - `FUN_0800ad04` y `FUN_08039184`: exactamente el mismo patrón que
    `FUN_0803530c` (pasan `0x2000` a `FUN_08027864`, sin investigar, y
    guardan el retorno en una dirección fija distinta cada una —
    `0x03002EE8` y `0x03005E5C`). Se reusó el mismo stub
    (`stub_func_08027864.c`) para las tres.
  - `FUN_0800d564`: apaga la pantalla escribiendo `0` en `REG_DISPCNT`
    (dirección calculada por aritmética de shift en el propio código,
    `0x80<<19`, no leída del literal pool) y llama a `FUN_0800d600`
    (36 bytes, sin investigar — se stubea) con `r0=0`.
  - 25/25 tests pasan en total.
- **Dos funciones más de las 29 de `main` (26ª y 27ª): `FUN_0801bafc`,
  `FUN_080458b8`.**
  - `FUN_0801bafc`: trampolín puro de 22 bytes, 4 llamadas en secuencia
    fija sin argumentos — se stubearon las 4 dependencias para
    confirmar el orden.
  - `FUN_080458b8`: bucle que llama a `FUN_080458d0` (sin investigar,
    se stubea) con un índice que va de 0 a 3 — **4 vueltas, no 3**: la
    condición del p-code es "unsigned menor-o-igual" (`LS` de ARM), no
    "menor que", así que el límite `3` se incluye. Se verificó leyendo
    el p-code exacto en vez de asumir la cuenta más obvia.
  - 27/27 tests pasan en total.
- **Dos funciones más de las 29 de `main` (28ª y 29ª): `FUN_0802ce7c`,
  `FUN_08044fa0`.**
  - `FUN_0802ce7c`: instala dos PUNTEROS (no copia valores) en dos
    "slots" fijos de IWRAM (`0x03004D20`, `0x03004510`), con dos
    llamadas en el medio a funciones sin investigar (`FUN_0802d0b8`,
    98 bytes, toca `REG_DMA3SAD`; `FUN_0802d130`, 28 bytes) — se
    stubearon ambas. **Bug real de TEST encontrado y corregido:** la
    primera versión asumía que los literales eran valores a copiar
    DESDE las direcciones que apuntan, pero el p-code no dereferencia
    nada — el literal YA ES el dato que se escribe (se instala el
    puntero mismo, no lo que apunta). Se confirmó leyendo el `.c`
    generado línea por línea antes de corregir la aserción.
  - `FUN_08044fa0`: llama a `FUN_08044fc0` (sin investigar, se stubea)
    con `r0=0`, después pasa `0x400` (`0x80<<3`) a `FUN_08027864`
    (reusa el stub ya existente) y guarda el retorno en `0x030021F4`.
  - 29/29 tests pasan en total.
- **Dos funciones más de las 29 de `main` (30ª y 31ª): `FUN_0801f8ec`,
  `FUN_08027830`.**
  - `FUN_0801f8ec`: confirmado el "SetCallback" sobre `struct+0x00` del
    bloque de estado global (instala el puntero si es no-nulo, lo
    resetea al handler default `FUN_0801fab0` si es 0) — probado con
    ambas ramas.
  - **`FUN_08027830`: hallazgo real importante.** Calcula el inicio del
    heap dinámico del juego en EWRAM a partir del tamaño EXACTO de la
    copia ROM→EWRAM ya confirmada en `FUN_080000ec` (10232 bytes),
    redondeado a 16 bytes, y llama a `FUN_08027b20` (sin investigar,
    se stubea) con `(0, inicio_heap, fin_EWRAM)` — primera evidencia
    concreta de un heap dinámico tipo `InitHeap` del AGB SDK. Detalle
    completo en `docs/HARDWARE.md`.
  - 31/31 tests pasan en total.
- **Dos funciones más de las 29 de `main` (32ª y 33ª): `FUN_08016a48`,
  `FUN_0801adf8`.**
  - `FUN_08016a48`: instala dos punteros más (mismo patrón que
    `FUN_0802ce7c`) y llama dos veces a `FUN_0804c8c4` (el no-op ya
    confirmado, se linkea real). Calcula de paso `REG_SOUNDCNT_X` y
    `REG_DMA3SAD` como posibles argumentos, pero como el callee no
    hace nada con ningún registro, ese cómputo queda sin efecto
    observable en este build.
  - `FUN_0801adf8`: loop de **4 vueltas** (índice 0..3, mismo gotcha de
    "unsigned menor-o-igual" que `FUN_080458b8`) llamando a
    `FUN_0801ad2c` (90 bytes, sin investigar, se stubea), después llama
    a `FUN_08027a48` (106 bytes, sin investigar, se stubea) con
    `(0x03001A20, 0, 0x3C)`, y por último reusa el patrón de
    `FUN_08027864` con argumento `0x800`.
  - 33/33 tests pasan en total.
- **`FUN_0801f854` (34ª función): hallazgo real muy importante, cierra
  dos pendientes históricos de Fase 1/3 de una sola vez.** Sin
  dependencias (100% auto-contenida, solo escrituras de memoria).
  Instala el puntero del bloque de estado global (`*(0x03004280) =
  0x030042D0`) y dispara DOS transferencias DMA3 reales: una que copia
  `_user_irq_handler` a `0x03001BA0` (512 bytes desde el vector
  temporal `0x08000160`, y después re-instala el vector de IRQ para
  apuntar directo ahí) y otra que copia la tabla de 13 sub-handlers de
  IRQ a `0x03004290` (52 bytes desde ROM `0x08053558`). **Corrige
  además un hallazgo impreciso de una sesión anterior** que asumía que
  la copia grande de `FUN_080000ec` (5552 bytes) cubría esas dos
  direcciones — no las cubre, caen justo después de ese rango. Detalle
  completo en `docs/HARDWARE.md`.
  - 34/34 tests pasan en total.
- **Dos funciones más de las 29 de `main` (35ª y 36ª): `FUN_080393d4`,
  `FUN_08039e78`.**
  - `FUN_080393d4`: confirmado `SetFade(bldcnt_bits, bldy_value)` —
    `REG_BLDCNT = (r0 & 0xFFFF) | 0x80`, `REG_BLDY = r1 & 0xFFFF`
    clampeado a máximo 16 (el coeficiente de brillo real del GBA va de
    0 a 16). Probado con ambas ramas del clamp.
  - `FUN_08039e78`: mismo patrón de instalar-dos-punteros que
    `FUN_0802ce7c`/`FUN_08016a48`, llamando dos veces al no-op ya
    confirmado `FUN_0804c8c4` (se linkea real).
  - 36/36 tests pasan en total.
- **`FUN_08046eb0` (37ª función), una de las 29 de `main`.** Llama a 5
  funciones en secuencia, todas sin investigar todavía (se stubearon
  las 5): escribe `0` en `0x03007388` y llama a `FUN_08047084`;
  `FUN_08046ef0(0x0807FC1C, 1)`; `FUN_08027ab4(0x03002254,
  0x03002254+0xB0, 0xB0)`; `FUN_0801f944(0x08046E51)` — otro puntero a
  función Thumb, probablemente un "RegisterCallback" más; y
  `FUN_08046fb0`. Con esta, quedan 23 de las 29 funciones de `main`
  con test real; faltan `FUN_080116b4`, `FUN_08027d54`,
  `FUN_0802b11c`, `FUN_08030338`, `FUN_08037c0c` y el deferido
  `FUN_0801f168`.
  - 37/37 tests pasan en total.
- **`FUN_0802b11c` (38ª función), una de las 29 de `main`.** Llama tres
  veces a `FUN_08027864` (120 bytes, sin investigar) con argumentos
  `0x2000`/`0x2800`/`0x4000`, guardando cada retorno en una dirección
  fija distinta, y después lee de vuelta el resultado de la SEGUNDA
  llamada, le suma 4, y lo guarda en otra dirección — hizo falta un
  nuevo doble de `FUN_08027864` con retorno distinto por llamada
  (`stub_func_08027864_multi.c`, el doble existente solo soporta un
  valor fijo) ya que este test depende de que las tres respuestas sean
  distinguibles.
  - 38/38 tests pasan en total.
- **`FUN_080116b4` (39ª función), una de las 29 de `main`: inicialización
  de paleta.** Toca directo PALRAM BG (`0x05000000`) y OBJ
  (`0x05000200`, confirmado por aritmética de shift en el propio
  código) pasándolos como argumentos a `FUN_080119b0` (24 bytes, sin
  investigar, llamada dos veces con offsets `+0`/`+8` de una tabla
  fuente). También llama a `FUN_0801155c` (208 bytes) y `FUN_080117bc`
  (20 bytes), ambas sin investigar — las 3 se stubearon.
  - 39/39 tests pasan en total. Con esta, quedan 3 de las 29 funciones
    de `main` sin test: `FUN_08027d54`, `FUN_08030338`, `FUN_08037c0c`
    (más el deferido `FUN_0801f168`).
- **`FUN_08027d54` (40ª función), una de las 29 de `main`: siembra los
  tres buffers de 24 bytes del bloque de estado global antes de que
  `FUN_08027cac` los empiece a rotar.** Toca las MISMAS tres
  direcciones ya documentadas para `FUN_08027cac` (`0x03004350`,
  `0x03004390`, `0x03004370`) — limpia el primer word de la fuente y
  copia los 24 bytes a los OTROS DOS slots, dejándolos con contenido
  idéntico (explica por qué el rotador de `FUN_08027cac` tiene sentido
  desde el primer frame). También llama a dos funciones sin investigar
  (`FUN_08026908`, `FUN_08027dc0` con argumento `0xC` o `3` según un
  byte de flags) — se probaron ambas ramas. Detalle en
  `docs/HARDWARE.md`.
  - 40/40 tests pasan en total.
- **`FUN_08037c0c` (41ª función), retomada de la lista de deferidas con
  7 dependencias stubeadas.** Confirmado con ambas ramas:
  - Llama a `FUN_080278e4(0x7F8)` y guarda el retorno en
    `*(0x03005D90+0x10)`, después a `FUN_08037f94` — el byte bajo de su
    retorno decide la rama.
  - Si es no-cero: salta directo al final.
  - Si es cero: llama a `FUN_08037f54`, `FUN_08037c74`, y un loop de
    **4 vueltas** (mismo gotcha "LS" de ARM) llamando a `FUN_0803801c`
    con `(contador, 5, *(0x03005D90+0x10))` — el contador arranca en 2
    y SUMA `0xFF` cada vuelta (secuencia 2, 257, 512, 767; se probó tal
    cual, sin inventar una explicación semántica que no está
    confirmada).
  - En ambas ramas: lee `*(0x03005D90+0xA)`, llama a `FUN_08044fc0`
    (reusa el stub existente) y a `FUN_08037b90`.
  - 41/41 tests pasan en total. Con esto, solo queda `FUN_08030338`
    (112 bytes, la más grande de las 29) y `FUN_0801f168` deferidas.
- **`FUN_08030338` (42ª función): la función más grande de las 29 (112
  bytes), retomada de la lista de deferidas con 2 dependencias
  stubeadas (`FUN_080278e4` — ya vista en `FUN_08037c0c` — y
  `FUN_08024d18`, 56 bytes).** Estructura confirmada: dos llamadas a
  `FUN_080278e4` con argumentos fijos (`0x1500`, `0x438`) cuyos
  resultados se guardan y se vuelven a leer como entrada de dos
  llamadas a `FUN_08024d18` (con más argumentos fijos: `0x40/0x54` y
  `0xF/0x48`); un loop de **4 vueltas** (mismo gotcha "LS" de ARM) que
  llena un array de 4 words llamando a `FUN_080278e4(0x100)` cada vez;
  y siete escrituras fijas de cero (dos de 32 bits, cuatro de 16, una
  de 8) sobre direcciones distintas. Pasó en el primer intento.
  - **42/42 tests pasan en total. Con esto, 28 de las 29 funciones que
    llama `main` directamente tienen test real — solo queda
    `FUN_0801f168` (el candidato a lectura de pad, 342 bytes, loop de 3
    fuentes) sin probar.**
- **`FUN_0801f168` investigada pero sigue DEFERIDA, con avance parcial
  documentado.** Se leyó el p-code completo (342 bytes): confirma la
  estructura de alto nivel (un flag de "pad deshabilitado", una
  bifurcación entre un camino multi-fuente tipo GCN Link y un camino
  simple que lee `REG_KEYINPUT` con el patrón clásico
  `pressed=(prev^cur)&cur`), pero no se verificó cada una de las ~15
  escrituras contra el p-code exacto como en el resto de esta sesión —
  se prefirió documentar el avance y dejarla para una sesión dedicada
  en vez de publicar un test de menor confianza. Detalle en
  `docs/HARDWARE.md`.
- **Tres de los 7+1 subsistemas sin nombrar que llama `FUN_08027cac`
  (43ª a 45ª función): `FUN_080117d4`, `FUN_080489c4`, `FUN_08001168`.**
  - `FUN_080117d4`: trampolín puro de 14 bytes, 2 llamadas en secuencia.
  - `FUN_080489c4`: loop de 2 vueltas (límite de comparación `1`, mismo
    patrón "LS" de ARM) llamando a una dependencia sin investigar con
    índice 0 y 1.
  - `FUN_08001168`: escribe un flag, llama a una dependencia de 562
    bytes sin investigar, y devuelve el **byte BAJO** (no el alto) del
    resultado — **bug real de test corregido**: la primera versión
    asumió que `<<24` seguido de `>>24` extraía el byte alto; es el
    mismo idiom de "zero-extender el byte/mitad baja" ya visto en
    `FUN_0801f8ec` (ahí con 16 bits), y el error se repitió por no
    revisar la aritmética exacta antes de escribir la aserción.
  - **45/45 tests pasan en total.** Quedan sin probar `FUN_08027e7c`
    (32 bytes) y `FUN_0802d054` (88 bytes) de los 7+1, más
    `FUN_0800d17c` (558 bytes, deferida junto con `FUN_0801f168` por
    tamaño).
- **Los últimos dos subsistemas de `FUN_08027cac` (46ª y 47ª función):
  `FUN_08027e7c`, `FUN_0802d054`.**
  - **`FUN_08027e7c`: hallazgo real — dispatcher de tabla de punteros a
    función.** Usa el MISMO word0 del buffer que rota `FUN_08027cac`
    (`0x03004350`) como índice hacia una tabla real en ROM
    (`0x08057980`), y si la entrada no es cero, llama a
    `FUN_0804ccf0` (el trampolín genérico ya visto en VCount/HBlank)
    con ese puntero. Probado con índice `0` y el valor REAL leído de
    la ROM (`0x08027EE1`, no inventado).
  - `FUN_0802d054`: sin dependencias, 100% auto-contenida. Toca el
    mismo struct global (escribe `+0x38`) y el mismo slot de puntero de
    `0x03004D20` (`FUN_0802ce7c`). Recorre dos arrays paralelos desde
    un índice inicial hasta 127, actualizando 2 bits de un byte por
    entrada.
  - **47/47 tests pasan en total. Con esto, 6 de los 7+1 subsistemas
    de `FUN_08027cac` tienen test real — solo queda `FUN_0800d17c`
    (558 bytes) sin probar, junto con `FUN_0801f168` como las dos
    funciones grandes deferidas de esta sesión.**
- **`FUN_0801f168` (lectura de pad, 48ª función): retomada con éxito,
  cierra el último pendiente grande de esta sesión salvo
  `FUN_0800d17c`.** Confirmado completo el camino "deshabilitado" (solo
  llama a `FUN_0801f0e4`, sin investigar, se stubea) y el camino
  "simple" (sin link): invierte `REG_KEYINPUT` con `XOR 0x3FF`
  (activo-bajo a activo-alto), calcula `pressed`/`released` con el
  idiom clásico `cur & (cur^prev)` / `prev & (cur^prev)` contra DOS
  historiales independientes (slots A y C, que pueden divergir), y
  mantiene un contador de inactividad que resetea a 0 si hay algún
  botón activo o incrementa si no — probado con ambas ramas del
  contador (botón presionado / nada presionado), pasó en el primer
  intento. El camino "multi-pad" (tipo GCN Link) sigue sin probar,
  documentado en `docs/HARDWARE.md`.
  - **48/48 tests pasan en total. Solo queda `FUN_0800d17c` (558 bytes)
    como única función grande deferida en toda la Fase 3.**
- **`FUN_0800d17c` (49ª función): la función más grande de toda la
  Fase 3 (558 bytes, ~1670 líneas de C generado), CONFIRMADA con test
  funcional parcial — cierra la última función deferida.** Recorre un
  array de **4 entradas de 108 bytes** (base real en ROM
  `0x03002EF8`), coherente con hasta 4 "sims" activos a la vez. Cada
  entrada tiene un campo `flags` que decide si está activa y qué
  sub-rama ejecuta.
  - **Probado completo:** el camino de entrada inactiva (3 de 4
    entradas) y un mecanismo real de "tween" — interpola la posición
    actual hacia un objetivo en N frames, usando una dependencia sin
    investigar (`FUN_0804cd2c`) para calcular el paso por eje, y copia
    el resultado a un segundo par de campos (probablemente la posición
    "visible" vs. la "lógica").
  - **Bug real de polaridad encontrado y corregido:** un bit de
    `flags` que se fija al final del tween resultó DISPARAR (no
    saltar) una llamada a otra dependencia sin investigar
    (`FUN_0800d4f0`) — la primera versión del test asumió lo
    contrario, falló, y se corrigió la aserción tras releer el p-code.
  - **NO probadas:** 3 sub-ramas considerablemente más grandes (bits
    1/2/3 de `flags`) con aritmética de clamping/trigonometría sobre
    tablas de 16 bits con signo y 4 dependencias más, documentadas en
    `docs/HARDWARE.md` con el detalle que se pudo extraer de una
    lectura completa (pero no verificación línea por línea).
  - **49/49 tests pasan en total. Con esto, NO quedan funciones
    grandes deferidas en toda la Fase 3** — todo lo que se investigó
    tiene test funcional real, y lo que no se probó por completo
    (sub-ramas de `FUN_0800d17c`, camino multi-pad de `FUN_0801f168`,
    los 7+1 subsistemas restantes de menor prioridad) está
    explícitamente documentado como tal.
- **Los 4 subsistemas chicos de `FUN_08027cac` que quedaban sin
  nombre, con test funcional real (50ª a 53ª función): `FUN_08027e20`,
  `FUN_08027e44`, `FUN_08027ea4`, `FUN_0803d6c0`.** Esto cierra
  TODOS los 7+1 subsistemas que llama `FUN_08027cac` directo.
  - **`FUN_08027e20` (la condición de la rama "pesada", pendiente
    desde que se documentó `FUN_08027cac`): resuelta.** Compara
    `*(0x03004350)` contra `*(0x03004390)` (las mismas dos
    direcciones del rotador de 24 bytes) — retorna `1` si son
    distintas, `0` si son iguales. Un "dirty flag por comparación".
    Sin dependencias, pasó en el primer intento.
  - **`FUN_08027e44` y `FUN_08027ea4`: dos dispatchers MÁS hacia la
    MISMA tabla de punteros en ROM que ya usaba `FUN_08027e7c`
    (`0x08057980`), mismo índice (`0x03004350`), pero cada uno lee un
    word distinto de la entrada de 12 bytes (word0 y word2
    respectivamente) con su propia condición de guarda (un contador
    en `0x03004370` para el primero, un flag en `0x03004390`
    enmascarado con `AND (0-0x81)` para el segundo — mismo gotcha de
    negación aritmética que ya se documentó para `FUN_08027cac`).
    Ambos despachan a través de trampolines genéricos reales
    (`FUN_0804ccf4`/`FUN_0804ccf8`) que SÍ usan `dispatch_call` de
    verdad (a diferencia de `FUN_0804ccf0`) — se probaron con
    `RECORD_DISPATCH` y el valor REAL de la ROM para la entrada de
    índice 0. Pasaron en el primer intento.
  - **`FUN_0803d6c0`: secuencia de "reset" del link de GameCube,
    llamada sin condición al principio de cada vuelta "pesada" de
    `FUN_08027cac`.** Gateada por el bit5 de `0x03004310`; si está
    puesto, llama a `FUN_0803d850` (sin investigar) y usa el byte bajo
    de su retorno para decidir entre la rama de reset real (probada:
    escrituras reales a `REG_IE`, `REG_SIODATA8`, y varios words de
    estado en IWRAM) y una rama "link no activo" que depende de un
    slot de stack no inicializado por el caller en este camino —
    demasiado ambigua para testear sin más investigación, queda sin
    probar documentada como tal. **Bug real de TEST encontrado y
    corregido:** la polaridad de la condición sobre `REG_SIOCNT` que
    decide si se limpia el bit6 de `REG_IE` se asumió invertida en el
    primer intento (se probó primero con el bit2 de `SIOCNT` puesto
    esperando que limpiara el bit6; el p-code hace lo contrario —
    limpia el bit6 solo si el bit2 de `SIOCNT` está LIMPIO); se
    corrigió releyendo el p-code con cuidado antes de tocar el
    código generado.
  - **53/53 tests pasan en total. Con esto, los 7+1 subsistemas que
    llama `FUN_08027cac` sin nombrar tienen TODOS test funcional
    real** (los que llaman a dependencias propias sin investigar las
    dejan documentadas y stubeadas, no bloqueantes).
- **`FUN_0803a41c` (54ª función), investigada por separado de
  `FUN_0803d6c0`.** Recibe un "índice de acción" 1..13: si es válido,
  hace tail-dispatch directo (sin restaurar `sp`) a una tabla real de
  13 punteros a función en ROM (`0x803a454`); si es inválido (`0` o
  `>13`), copia un struct local de 12 bytes a un buffer fijo
  (`0x030072f0`) vía `FUN_08027ab4` (memcpy) y hace `OR 0x40` sobre el
  flag compartido `0x03004310` (bit nuevo, no confirmado antes). Ambas
  ramas probadas con datos reales de la ROM. **Bug real de TEST
  encontrado y corregido:** asumí que el `pop` final de la rama de
  fallback terminaba en otro `dispatch_call` genuino (patrón repetido
  en la sesión); en realidad el heurístico de "idiom de retorno" SÍ lo
  reconoció bien esta vez y es un `return;` C directo — se corrigió la
  aserción tras releer el `.c` generado.
  - **54/54 tests pasan en total.**
- **`FUN_08027ab4` (55ª función): CONFIRMADO que es un `memcpy` real,
  optimizado y 100% auto-contenido.** Varios tests anteriores de esta
  sesión (`FUN_08046eb0`, `FUN_0803a41c`) habían asumido esta firma
  sin leer el cuerpo — ahora confirmada: copia por words de 32 bits
  si `dest` Y `src` están ambos alineados a 4, o byte a byte si
  cualquiera de los dos no lo está (evita accesos desalineados).
  Probados ambos caminos más el caso `cantidad=0`, con guardas de
  memoria para confirmar que no copia de más ni de menos. Pasó en el
  primer intento.
  - **55/55 tests pasan en total.**
- **`FUN_08027a48` (56ª función): CONFIRMADO que es un `memset` real,
  optimizado y 100% auto-contenido (con una restricción real).**
  Misma situación que `FUN_08027ab4`: dos tests anteriores
  (`FUN_0801adf8`, `FUN_0803a41c`) habían asumido esta firma sin leer
  el cuerpo. Confirmada: prefijo de alineación byte a byte, words de
  32 bits para el resto, cola de bytes sueltos. **Bug real de TEST
  encontrado y corregido:** el truco de ARM para armar la palabra de
  relleno solo funciona si los bytes altos del valor ya vienen en
  cero (no es un memset de C genérico que ignora bytes altos) — el
  primer intento pasó un valor con basura en los bytes altos y el
  resultado no fue el esperado; los dos callers reales conocidos
  siempre pasan `r1=0`, así que esta restricción nunca se manifiesta
  en uso real. Se corrigió el test, no el código generado.
  - **56/56 tests pasan en total.**
- **`FUN_0801f0e4` (57ª función): CONFIRMADA — limpia TODO el bloque
  de estado del pad de una vez.** Era la única dependencia del
  camino "deshabilitado" de `FUN_0801f168`, hasta ahora solo
  stubeada. No recibe argumentos (100% auto-contenida); limpia 8
  buffers de 4 words cada uno, en EXACTAMENTE las mismas 8
  direcciones que el camino "simple" de `FUN_0801f168` lee/escribe
  cada frame — confirma que es el mismo bloque de estado. Queda sin
  explicar por qué limpia 4 words por campo cuando `FUN_0801f168`
  solo escribe 1 (documentado, no investigado más). **Bug real de
  TEST encontrado y corregido:** mismo gotcha "LS" de ARM ya visto
  varias veces (límite `3` → 4 iteraciones reales, no 3); el primer
  test con guardas ±2 fallaba porque los buffers están espalda con
  espalda y la "guarda" coincidía con el buffer siguiente — se
  reescribió rellenando todo el rango con un centinela.
  - **57/57 tests pasan en total.**
- **`FUN_0804cd2c` (58ª función): CONFIRMADA — es la rutina de
  división entera CON SIGNO del runtime del compilador.** Hasta
  ahora solo estaba stubeada como "paso del tween" para probar
  `FUN_0800d17c`. El ARM7TDMI no tiene instrucción de división en
  hardware, así que esto es un helper de runtime clásico (división
  binaria larga, signo por XOR antes de tomar valores absolutos,
  truncamiento hacia cero). Si el divisor es `0`, llama a
  `FUN_0804cdc0` — otro no-op real de 2 bytes — y retorna `0`.
  Confirma que el "paso del tween" es literalmente
  `distancia_restante / frames_restantes`. Probados 12 casos. **Bug
  real de TEST (error aritmético mío, no de código):** calculé mal a
  mano `123456/17` (esperaba 7261, es 7262) — corregido el valor
  esperado.
  - **58/58 tests pasan en total.**
- **`FUN_0800d4f0` (59ª función): CONFIRMADA — NO es parte del tween,
  es un mecanismo DISTINTO de movimiento a velocidad constante por
  eje.** Era la función que `FUN_0800d17c` dispara al terminar un
  tween, hasta ahora solo stubeada. Opera sobre el MISMO array de
  108 bytes/entrada que el tween (`0x03002EF8`), con un acumulador
  de fase de punto fijo por eje (X: `+0x60/+0x64/+0x68`, Y:
  `+0x62/+0x66/+0x6a`, simétricos): suma velocidad a la fase
  (truncada a 16 bits), extrae el byte alto sin signo como "pasos
  enteros", lo multiplica por una dirección con signo, y suma el
  resultado a la posición (`+0x1c`/`+0x20`, los mismos campos que el
  tween). Probados 5 escenarios (ambos ejes en 0, solo X, solo Y con
  dirección negativa, ambos juntos, y un caso de desborde de 16 bits
  en el acumulador de fase) — pasaron todos en el primer intento.
  - **59/59 tests pasan en total.**
- **Kit de trigonometría/vectores en punto fijo (60ª a 65ª función),
  las 6 dependencias que usan las 3 sub-ramas sin probar de
  `FUN_0800d17c` (bits 1/2/3): `FUN_08027218` (seno Q16),
  `FUN_0802725c` (coseno Q16), `FUN_080272a8` (seno Q8, wrapper de
  la anterior con `>>8` aritmético), `FUN_080272bc` (coseno Q8,
  idem), `FUN_080272d0` (multiplicación Q8 con signo, truncada hacia
  cero), `FUN_080273a0` (suma de vectores 2D de 32 bits).** Todas
  confirmadas contra la fórmula de referencia (seno/coseno via
  `<math.h>` en el propio test, multiplicación/suma via aritmética
  directa) — 26 ángulos probados para cada tabla trigonométrica, con
  coincidencia exacta. Las 6 pasaron en el primer intento.
  - **65/65 tests pasan en total.**
- **Las 3 sub-ramas sin probar de `FUN_0800d17c` (bits 1/2/3 de
  `flags`), CONFIRMADAS con test funcional real (66ª y 67ª
  función).** El usuario pidió explícitamente seguir con "las 3
  sub-ramas completas". Mapeado el control de flujo completo por
  labels antes de tocar cada rama: los 4 bits de `flags` son
  chequeos INDEPENDIENTES en secuencia (no mutuamente excluyentes).
  - **bit1+bit3 implementan `ObjAffineSet`** (algoritmo clásico del
    SDK de GBA: matriz de rotación 2x2 de sprite afín, usando el kit
    de trig ya confirmado + la fórmula estándar de centro de
    rotación con las constantes reales de pantalla GBA 240×160,
    confirmadas exactas en el p-code). bit1 dispara bit3 en la
    misma llamada (como el tween dispara `FUN_0800d4f0`). Fórmula
    completa derivada leyendo cada instrucción a mano, sin
    atajos — pasó en el primer intento.
  - **bit2 es un acumulador con clamp entre dos límites** según el
    signo del paso. Confirmado empíricamente (arnés descartable
    ejecutando el código real) en vez de derivar cada comparación —
    no hay fórmula de referencia contra la cual verificar un clamp
    ad-hoc como este.
  - Confirmado que `FUN_0800d4f0` NO se llama en ninguno de los 3
    caminos (solo lo dispara el tween, bit0). `FUN_080273a0` resultó
    ser del tween, no de bit1/3.
  - **67/67 tests pasan en total. Con esto, NO queda ninguna
    sub-rama de `FUN_0800d17c` sin investigar o sin test** (las 3
    que quedaban deferidas desde la sesión anterior).
- **El camino "multi-pad" (`>=2`) de `FUN_0801f168`, CONFIRMADO con
  test funcional real (68ª función) — cierra el último pendiente de
  esa función.** Resuelve una duda documentada desde antes: los
  "slots" A y C NO son valores únicos, son arrays de 4 entradas de
  16 bits cada uno. El array A se actualiza completo cada frame (4
  vueltas de loop, mismo gotcha "LS" de ARM) desde una fuente cruda
  nueva (`0x03004268`, sin investigar quién la puebla); el array C
  usa `REG_KEYINPUT^0x3FF` pero solo toca la entrada que indica el
  byte selector (`0x03004111`), dejando las otras 3 intactas. El
  contador de inactividad depende solo de `A[selector]`, nunca de C.
  Confirmado ejecutando el código real con un arnés a lo largo de
  varios frames — el primer intento asumió que C era un valor único
  compartido (como en el camino simple) y se contradijo con los
  resultados; se corrigió releyendo el p-code con cuidado.
  - **68/68 tests pasan en total.**
- **`FUN_0803d850` (69ª función): CONFIRMADA — es el manejador del
  protocolo Joybus (link GBA↔GameCube), la última función grande
  pendiente de toda la Fase 3.** 328 bytes (~738 líneas de C
  generado). Confirmado por direcciones reales de `REG_JOYCNT`/
  `REG_SIOCNT`/`REG_SIODATA8` y los números mágicos de handshake
  `0xC0DE`/`0xBEEF`. Es una máquina de estados con 3 loops de espera
  activa que dependen de una IRQ externa (no probados
  deliberadamente, no se pueden simular sin inventar comportamiento)
  y varios caminos que SÍ terminan sin esperar (probados todos).
  **Tres bugs reales de TEST encontrados y corregidos, los tres por
  la misma causa (asumí la polaridad de un chequeo `ZR` sin
  verificar el salto exacto):** el chequeo de distancia (`delta<=300`
  entra al loop, no `>300` como parecía natural — el primer intento
  **colgó el proceso de prueba**, detectado con un arnés con
  `timeout` antes de asumir que era un bug real), el chequeo de
  `addrC.byte5` para disparar el handshake, y el chequeo de bit
  `0x20` para entrar al bloque de envío. Los tres se corrigieron
  repitiendo la prueba con la polaridad correcta, nunca tocando el
  código generado.
  - **69/69 tests pasan en total. Con esto, NO queda ninguna función
    grande pendiente en Fase 3.**
- **Primer lote de 18 dependencias chicas confirmadas (87/87 tests),
  parte del pedido explícito del usuario de "terminar con todo lo que
  falte" (incluye los pendientes permanentes).** `FUN_0803c58c` (limpia
  un flag de 4 bytes), `FUN_08027dd0`/`FUN_08027dc0` (init de un slot
  rotativo con flag `0x80|índice`), `FUN_0801178c`/`FUN_08011bf8`
  (memset de 8/0x14 bytes vía la `FUN_08027a48` real), `FUN_08011a20`/
  `FUN_08011bd0` (loops de 12 vueltas — gotcha "LS" de nuevo, límite
  `0xb`→12 — sobre los arrays `0x030032F0`/`0x03003170`), `FUN_080117bc`
  (trampolín de las dos anteriores), `FUN_0801f314` (limpia 4 words en
  `0x03004258`), `FUN_08037c74` (memset de 2040 bytes vía `08027a48`
  real), `FUN_0801f998` (`SetVCountIRQ` confirmada) + `FUN_08046fb0`
  (su llamador), `FUN_0801f944` (`SetCallback2`, misma idiom que
  `FUN_0801f8ec` — **bug real de test corregido**: el primer intento
  asumió `r0` booleano en vez de puntero de callback, con los dos
  resultados exactamente intercambiados), `FUN_0802d130` (limpia 33
  bytes), y `FUN_0803513c`/`FUN_08035164`/`FUN_08035188`/`FUN_08035128`
  (el `ClearGpuMemory` real del arranque: 3 DMA3 de fuente fija que
  limpian VRAM+OAM+Palette RAM, con los registros `DMA3SAD/DAD/CNT`
  verificados exactos — cierra la última dependencia que quedaba
  stubeada de `FUN_080350a4`, una de las 29 funciones de `main`).
- **Segundo lote, 11 funciones más confirmadas (98/98 tests).**
  `FUN_0801f004` ("BeginRead(buffer)": arma un iterador de 3 punteros —
  actual/siguiente/fin — sobre un buffer con prefijo de longitud en
  `0x03001b94/98/9c`), `FUN_0803807c` (copia 16 bits de `0x03005d80` a
  `REG_DISPSTAT`, un "ApplySavedDispstat"), `FUN_080458d0` (inicializa
  una entrada de 16 bytes de un array en `0x03002200`: word0=índice,
  word1=0, limpia bit0x1 de un byte, word3=0), `FUN_0804ccf0` (el
  trampolín genérico `bx r0`/`dispatch_call` — ya se usaba como
  dependencia de varios handlers, ahora tiene su propio test),
  `FUN_0800dda4` (llama 4x — gotcha "LS" otra vez, límite 3→4 — a
  `FUN_0800ddcc` sin investigar, e inicializa una cabecera en
  `0x03002ef0`) y `FUN_0800d600` (trunca su parámetro a 16 bits, llama
  a la `FUN_0800dda4` real, y completa esa MISMA cabecera con OR —
  confirma que ambas comparten struct), `FUN_08011a48` (recorre las 12
  entradas del array `0x030032F0` — el mismo de `FUN_08011a20` — y
  llama a `FUN_08011a74` sin investigar para cada entrada con bit0x1
  activo), `FUN_08044fc0` (guarda un "modo" byte, hace lookup en una
  tabla REAL de la ROM en `0x08D7419C` y llama a la `FUN_0801f004` real
  sobre el puntero encontrado, y fija un byte final según el modo),
  `FUN_0802ead8` (combina los retornos de dos dependencias sin
  investigar — `FUN_080278e4`/`FUN_08024d18` — y limpia 8 bytes en
  `0x03005868`), `FUN_08046ef0` (espera activa sobre un flag en
  `0x03002250`, llama a `FUN_08047084` sin investigar, hace un
  `memcpy` real de `count*16` bytes a `0x03002304` vía la `FUN_08027ab4`
  ya confirmada, y **vuelve a poner el MISMO flag de espera en 1** —
  `0x03002304-0xB4 == 0x03002250`, confirma que ambos literales
  apuntan a la misma cabecera de struct), y `FUN_0803801c` (itera
  `count` veces llamando a `FUN_0804ccb0` sin investigar, y siempre
  cierra llamando a la `FUN_0803807c` real).
  - **Dos bugs reales de TEST encontrados y corregidos:** en
    `FUN_0802ead8`, el stub de `FUN_08024d18` registraba `r0` como si
    fuera un argumento real, pero el pcode nunca reasigna `r0` antes de
    esa llamada — queda con el valor de retorno que dejó la llamada
    anterior a `FUN_080278e4` (reutilización de registro, no un
    argumento) — corregido para registrar `r1`/`r2`, los que sí se
    arman explícitamente. En `FUN_08046ef0`, el primer intento preseteó
    el flag de espera activa en 0 y LUEGO lo volvió a escribir en
    `0xFFFF` pensando que `dest-0xB4` era una dirección distinta a
    `0x03002250` — como es la MISMA dirección, eso deshacía el preset y
    **colgó el proceso de prueba** (detectado con `timeout` antes de
    asumir que era un bug real del código generado).
  - Quedan sin investigar (stubeadas, nuevas dependencias
    transitivas descubiertas en este lote): `FUN_0800ddcc` (56B),
    `FUN_08011a74` (114B), `FUN_080278e4` (154B), `FUN_08024d18` (56B),
    `FUN_08047084` (50B), `FUN_0803804c` (32B), `FUN_0804ccb0` (62B).

- **Tercer lote, 8 funciones más confirmadas (106/106 tests), todas
  del barrido "todo lo que falte".** `FUN_0801ad2c` (resuelve offsets
  relativos de 16 bits guardados en una tabla REAL de la ROM
  `0x08052e08` hacia punteros absolutos en un struct destino en
  `0x03001980`, con stride doble `i*40 + j*20` — probado con los datos
  reales de la ROM, sin fabricar fixtures). `FUN_08027b20` (arma una
  entrada de 16 bytes de un sub-allocator en `0x03001dc0`: reserva un
  header de 16 bytes y calcula la región libre restante, limpia el
  header, e incrementa un contador global en `0x03001dd0` que NO está
  indexado — vive justo después del slot 0). `FUN_08041258` (secuencia
  fija de 7 llamadas a dependencias nuevas sin investigar, con
  argumentos derivados de memoria real). `FUN_0802d0b8` (sin
  parámetros: arma un **doble buffer sombra de OAM** con la plantilla
  real de la ROM, 128 iteraciones — el número exacto de sprites de
  hardware — y dispara un DMA3 real hacia OAM, `0x07000000`).
  **Hallazgo real importante: `FUN_08037f54`/`FUN_08037f94` son el par
  formato/validación de un sector de 16 bytes del buffer de guardado
  en `0x03005d90`**, usando una plantilla+firma REAL de la ROM en
  `0x0806a17c` (bytes ASCII tipo "ASIE0000") y un checksum de
  complemento-a-16-bits sobre 8 halfwords — probado reusando la
  función de formato real como setup del validador, con 3 casos
  (válido, firma corrupta con checksum compensado para aislar esa
  rama, checksum corrupto). `FUN_0803bfc4` (inicializa 2 pools de
  recursos llamando a 2 dependencias de alloc ya stubeadas). `FUN_08037b90`
  recorre los 4 slots del mismo buffer de guardado, decidiendo por
  slot si procesarlo o limpiarlo según un byte-flag — **hallazgo real:
  contiene un "loop interno" que lee el retorno de una dependencia sin
  investigar pero JAMÁS itera de verdad (su contador arranca en 0),
  así que ambas ramas convergen al mismo destino sin importar el
  valor de retorno** — confirmado forzando distintos retornos del
  stub y verificando que el control de flujo no cambia.

### Siguiente paso (al retomar)

El usuario pidió explícitamente ("termina con todo lo que falte
entonces" → "Todo, incluidos los pendientes permanentes") cerrar TODO
lo que el proyecto tiene documentado como pendiente en cualquier fase.
Orden sugerido para lo que queda:

- **`FUN_080272ec` (22B) y `FUN_0801155c` (208B, ~940 líneas) confirmadas
  — tabla de aceleración de 2 tramos con overflow real.** `FUN_080272ec`
  es división Q8 con signo vía la `FUN_0804cd2c` real ya confirmada.
  `FUN_0801155c` fue la función más compleja investigada en la sesión:
  resuelta 100% empíricamente con un arnés C instrumentado con printf
  temporales (nunca commiteado) porque el trazado a mano de los pares
  de shift `<<16/>>N` ya había producido un error real en `FUN_080272ec`
  antes de llegar acá. Construye una tabla de 32 bytes de aceleración
  (ease-in/ease-out) en dos tramos lineales usando las 2 funciones Q8
  reales, y actualiza un valor clampeado a máximo 512 (nunca clampea
  negativos). **Hallazgo real:** el valor de cada entrada usa un shift
  aritmético de 8 bits (floor hacia -infinito), no división truncada
  hacia cero — y con parámetros muy negativos, el primer tramo puede
  superar las 31 entradas nominales y escribir más allá del tamaño real
  de la tabla: un overflow genuino del hardware original, reproducido
  fielmente (confirmado escribiendo 67 bytes en vez de 32 en un caso de
  prueba real).
- **`FUN_08000618` (562B, ~1427 líneas) confirmada — el orquestador más
  grande de toda la fase, cierra el último pendiente grande del barrido
  de "todo lo que falte".** Orquesta 9 subsistemas sin investigar
  (algunos de 1200+ bytes) y 2 trampolines "bx r9"/"bx r10" ya
  confirmados como reales (mismo patrón que `FUN_0804ccf0`). Resuelta
  con el mismo arnés instrumentado más sondeo empírico directo del
  binario real compilado, dado que no es una fórmula matemática única
  sino control de flujo con ~20 condiciones independientes. Un flag
  compartido en `0x03004310` (el MISMO struct global de
  `FUN_08027cac`/`FUN_0803d6c0`/`FUN_0803a41c`) selecciona cuál de 2
  listas enlazadas recorrer, llamando a `FUN_08001ccc` (dispatcher por
  tipo de nodo, sin investigar) por cada nodo; después recorre la misma
  lista 2 veces más para activar otros 2 subsistemas según flags por
  nodo, llama siempre a un subsistema fijo, y si modo==1 recorre un
  arreglo global activando 2 subsistemas más según bits por entrada.
  **Hallazgo real:** 2 contadores globales compartidos se ponen en 0
  por esta misma función al arrancar y gatean 4 llamadas más —
  confirmado leyendo las 685 líneas completas de `FUN_08001ccc` que
  NINGUNA escritura a esas direcciones ocurre ahí (el valor real se
  puebla dentro de uno de sus ~10 sub-handlers sin investigar, otro
  nivel de anidamiento fuera de alcance razonable); esas 4 llamadas
  quedan documentadas como no activables sin inventar un efecto
  secundario no verificado.
  - **110/110 tests pasan en total. Con esto, NO queda ninguna función
    grande pendiente de "todo lo que falte" — ambas funciones de mayor
    escala (0801155c y 08000618) están cerradas.**

### Siguiente paso (al retomar)

1. Investigar o stubear las dependencias transitivas nuevas que van
   apareciendo (`FUN_08037e9c`, `FUN_08037e6c`, `FUN_0801bb68` del lote
   anterior; `FUN_08001ccc` y sus ~10 sub-handlers si se retoma
   `FUN_08000618` en profundidad).
2. Seguir con el resto de las funciones chicas sin tocar del barrido
   original de "todo lo que falte": `08027864`(120B) y `080278e4`(154B)
   — además de los 3 wrappers deferidos (`080119b0`, `08026908`,
   `0802c6b0`) que dependen de esas dos últimas.
- **`FUN_08027864`/`FUN_080278e4` confirmadas — hallazgo real importante:
  son un allocador dinámico real (malloc/calloc).** Construido sobre el
  mismo sub-pool ya confirmado de `FUN_08027b20` (arreglo en
  `0x03001dc0`, contador en `0x03001dd0`) — cierra una duda abierta
  desde Fase 1 sobre el "heap dinámico" que `FUN_08027830` ya conectaba
  con la copia ROM→EWRAM, pero cuyo allocador propiamente dicho no
  estaba identificado. `FUN_08027864` (120B) = malloc: redondea el
  tamaño a múltiplo de 16, recorre los pools buscando un chunk con
  espacio suficiente, lo divide si sobra espacio (empalmando el resto
  en 2 listas enlazadas dobles intrusivas), lo marca como usado y
  retorna el puntero útil (saltando un header de 16 bytes).
  `FUN_080278e4` (154B) = calloc: misma lógica + `memset(0)` real del
  bloque. Las 4 dependencias chicas de manejo de listas enlazadas
  (20–42 bytes) quedan stubeadas — se probó la orquestación propia del
  allocador, no su mecánica interna exacta.
- **Los 3 wrappers deferidos (`FUN_080119b0`, `FUN_08026908`,
  `FUN_0802c6b0`) confirmados — triviales ahora que el allocador real
  existe.** Dos hacen `calloc(512)` y uno hace `malloc(440)` sin
  limpiar.
  - **115/115 tests pasan en total. Con esto se cierra COMPLETO todo
    el barrido original de "todo lo que falte" pedido por el usuario**
    (pasó de 69 funciones confirmadas al arranque de este tramo de la
    sesión a 115) — **excepto** las 6 funciones mal delimitadas en
    `symbols/` y los 2 pendientes permanentes de Fase 1 (motor de
    sonido exacto, compilador), que siguen abiertos.
- **Las 6 funciones mal delimitadas: investigadas a fondo, identificadas
  con precisión, pero el fix real queda deferido — no es un cambio de
  `symbols/`, es una capacidad nueva de lifting.** Son una rutina de
  lectura de bitstream MSB-primero con múltiples puntos de entrada y
  una "cola" compartida (patrón clásico de decodificador Huffman/RLE
  hecho a mano en ensamblador) — sus cuerpos reales se SOLAPAN con otra
  función ya bien delimitada (`FUN_080003e0`). Se probó empíricamente
  extender el cuerpo de la función en Ghidra para cubrir el rango
  compartido: Ghidra lo rechaza con `OverlappingFunctionException`
  (confirmado con un script de un solo uso, no commiteado). El camino
  correcto — exportar P-code por rango de direcciones en vez de por
  `Function` de Ghidra, igual que ya hace
  `tools/analysis/ghidra_scripts/ExportRawRange.java` (nueva, SÍ
  commiteada) para desensamblado — requiere extender `lift.py`, una
  tarea de infraestructura real, no un ajuste de una línea. **Confirmado
  que ninguna de las 384 funciones lifteadas hasta ahora llama a estas 6
  direcciones** — no bloquea nada más. Ver `docs/DECISIONS.md`
  (2026-10-19) para el detalle técnico completo.
- **Los 2 pendientes permanentes de Fase 1 (motor de sonido y compilador)
  resueltos con evidencia real de desensamblado — cierran el pedido
  explícito del usuario ("Todo, incluidos los pendientes permanentes").**
  Usando `ExportDisassembly.java` contra el proyecto de Ghidra existente
  (sin re-analizar):
  - **Motor de sonido: CONFIRMADO Sappy/M4A (MusicPlayer2000/MP2K).**
    Desensamblado completo del mixer `FUN_03000c48` (IWRAM, 1048 bytes)
    muestra la huella estructural clásica del motor: loop de 32 canales
    (`mov r9,#0x20`) con stride de 0x2C bytes por canal chequeando un
    byte de estado en `+0x2`, llamada a la BIOS `swi 0x06` (`Div`) para
    la razón de pitch/frecuencia (coincide con `ply_memacc`/
    `SampleFreqTable` documentados en los decomps de pret), y
    resampling PCM por acumulador de posición + lookup de tabla
    (`ldr r6,[r4,r12,lsl #0x2]`) — combinado con el pipeline ya
    confirmado VBlank→secuenciador→mixer→DMA1/DMA2-Timer1. Detalle en
    `docs/HARDWARE.md`.
  - **Compilador: CONFIRMADO GCC/devkitARM para el código propio del
    juego; ARM-ADS/RVCT (armcc) para la librería Sappy/M4A enlazada.**
    Comparando prólogos reales: el código del juego (`main`@`0x08025c0c`
    Thumb `push {r4,r5,lr}`; `FUN_03000afc` ARM `stmdb sp!,{r4,r5}`;
    `FUN_08000288` ARM, sin prólogo) usa prólogos chicos sin frame
    pointer, típico de GCC; el mixer Sappy usa el patrón APCS clásico
    con frame pointer (`mov r12,sp` / `stmdb sp!,{r4-r11,r12,lr,pc}` /
    `sub r11,r12,#0x4`), firma inconfundible de `armcc` (ADS/RVCT) y NO
    de GCC — evidencia de que Sappy se linkeó como objeto precompilado
    de Nintendo, separado del código propio del juego. Esto también
    re-identifica el cluster `0x080003a0`-`0x08000420` (antes "posible
    ayudante de aritmética de precisión, sin confirmar") como el mismo
    lector de bitstream de las 6 funciones mal delimitadas — no es,
    por sí solo, una pista de compilador adicional. Detalle en
    `docs/HARDWARE.md`.

- **Las 6 funciones mal delimitadas: RESUELTO de verdad (no solo
  documentado) — implementado el lifting por rango de direcciones.**
  `tools/lifter/ghidra_scripts/ExportPcodeRange.java` (nuevo) exporta
  P-code pidiendo instrucciones por `AddressSet`, no por `Function` de
  Ghidra — nunca crea ni modifica ningún objeto `Function`, así que el
  `OverlappingFunctionException` deja de aplicar. `lift.py` gana
  `--range-end <dirección>`; `lift_all.py` gana una tabla
  `RANGE_OVERRIDES` con las 6 direcciones para que el barrido masivo
  también las resuelva así. `symbols/functions.csv` NO se tocó.
  **Direcciones de fin reales** (confirmadas desensamblando, no las que
  se habían estimado antes): ROM termina en `0x080003fc` (no
  `0x08000400`, que ya es el principio de otra rutina sin catalogar
  que además LLAMA a 2 de estas 6 funciones, `blne 0x080003c8`/
  `blne 0x080003ac` — confirma que sí se usan desde algún lugar del
  juego); IWRAM termina en `0x03003480`.
  **Las 6 quedaron decodificadas por completo, con test funcional real
  cada una** (no solo "compila"): es un decodificador de prefijo tipo
  Elias-gamma — prefijo unario de hasta 7 bits (cuenta "1"s seguidos
  antes de un "0") seguido de bits extra leídos uno por uno y
  acumulados con `adc r5,r5,r5`, con un camino rápido de "leer N bits
  de golpe" (`FUN_080003ac`/`FUN_080003c8`, casi idénticas salvo que
  una combina con OR sobre `r5` y la otra lo sobreescribe) para cuando
  el prefijo satura las 7 iteraciones, y un fallback real a lectura
  bit a bit (con recarga de memoria genuina) cuando el buffer no
  alcanza. **390/390 funciones (100%) traducen a C sin error.**

**Con esto se cierra COMPLETO el pedido del usuario ("termina con todo
lo que falte entonces" → "Todo, incluidos los pendientes permanentes")
Y el criterio de salida formal de la Fase 3 del CLAUDE.md: 121 tests
(120 funciones con test real + `test_pcode_ops`), 390/390 funciones
traducen a C que compila, barrido de dependencias chicas cerrado, las
dos funciones grandes cerradas, el allocador real identificado, los dos
pendientes permanentes de Fase 1 resueltos, y las 6 funciones mal
delimitadas lifteadas y probadas de verdad — ya no queda NADA abierto
de la Fase 3. Fase 3 CERRADA, 2026-10-19.**

### Siguiente paso (al retomar)

1. Empezar la Fase 4 (Runtime): orden sugerido por el CLAUDE.md — bus
   de memoria → IRQ y VBlank → DMA → timers → BIOS (SWI) → PPU → input
   → guardado → audio.
2. Decidir cómo inicializar los literal pools de funciones copiadas a
   IWRAM para la Fase 4 (ver el hallazgo en `docs/DECISIONS.md`) — hoy
   cada test que lo necesita lo hace a mano.
3. Automatizar la tabla de `dispatch.c` desde `symbols/functions.csv` en
   vez de mantenerla a mano (hoy es intencional, para no construir
   infraestructura antes de tener suficientes funciones lifteadas).
4. Seguir sumando tests funcionales reales a las ~270 funciones que
   todavía solo "compilan" — ya no es requisito de fase, pero sigue
   siendo valioso antes de apoyarse en ellas desde el runtime.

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
