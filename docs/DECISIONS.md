# DECISIONS.md

Registro de decisiones de arquitectura: fecha, decisión, motivo, alternativas descartadas.

## 2026-12-08 — Dos bugs reportados por el usuario: la ventana saltaba de monitor y la configuración se guardaba en dos lados

El usuario reporto dos cosas con la duda honesta de si eran bugs. **Las dos
lo eran.**

### 1. "Cierro el menu con Escape y la ventana se va a mi otra pantalla"

`menu_apply_live()` hacia, cada vez que se cerraba el menu:

```c
SDL_SetWindowSize(...);
SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
```

Dos errores juntos. Uno: redimensionaba y recentraba **aunque no se hubiera
cambiado nada**. Dos, el que se veia: `SDL_WINDOWPOS_CENTERED` significa
"centrada en el monitor 0", no en el que uno esta usando. Con dos pantallas,
la ventana se mudaba al monitor primario cada vez.

Ahora solo se toca la ventana si el tamanio **cambio de verdad**, y cuando
hay que recentrar se usa `SDL_WINDOWPOS_CENTERED_DISPLAY` con el monitor
donde la ventana ya esta. Si no cambio nada, no se la mueve: donde la puso
el usuario es donde tiene que quedarse.

### 2. "Configure los botones, cerre, volvi a abrir y estaban los de fabrica"

No era un bug de guardado: **eran dos archivos distintos**. Confirmado
mirando el disco, habia dos:

```
build/sims_config.ini   Dec 9 00:06
sims_config.ini         Dec 9 17:20
```

La ruta por defecto era relativa al **directorio actual**. Lanzando con
`tools\jugar_y_grabar.bat` (que hace `cd` a la raiz del repo) se leia uno;
con doble clic a `build\sims_play.exe` se leia otro. El usuario configuro
en uno y volvio a abrir leyendo el otro.

**Ahora los archivos del jugador se derivan de la ruta de la ROM**, igual
que el `.sav`: la ROM esta donde esta, no importa desde donde se lance. Y de
paso los tres (`.sav`, configuracion y cheats) quedan juntos.

Alternativas descartadas:

- **Al lado del ejecutable** (`SDL_GetBasePath`): el ejecutable vive en
  `build/`, que es un directorio de artefactos y se borra al limpiar. La
  configuracion del jugador no puede vivir ahi.
- **Un directorio de datos del sistema** (`SDL_GetPrefPath`,
  `%APPDATA%`): es lo convencional para un juego publicado, pero estos
  archivos estan pensados para **editarse a mano**, y esconderlos en
  AppData va en contra de eso.

### Migrar, no solo cambiar de lugar

La primera version de este arreglo usaba el archivo viejo donde estuviera.
Eso no resolvia nada: seguia habiendo dos segun desde donde se lanzara. La
version que quedo lo **copia una vez** al lugar nuevo y de ahi en mas usa
ese, asi los dos caminos convergen. El viejo queda y se puede borrar.

Verificado lanzando desde tres lugares distintos (raiz del repo, otro
directorio, y `build/`): los tres usan el mismo archivo.

### Y que no vuelva a pasar desapercibido

El juego ahora imprime **la ruta absoluta** del archivo de configuracion al
arrancar. La duda "¿cual archivo esta usando?" no deberia requerir mirar el
disco.

## 2026-12-08 — El cheat funciona, pero apagarlo no se encontraba (y apagarlo no deshace)

El usuario confirmo que el codigo GameShark **funciona**: *"si estaba el
dinero infinito, aunque gastara no bajaba la cifra"*. Y despues: *"aprete
f11 para desactivarlo pero quedo igual con el dinero infinito"*.

Dos problemas distintos, los dos de diseño, no de codigo.

### 1. Apagar un cheat estaba escondido

F11 es el volcado de RAM. Para apagar habia que ir a ESC, bajar hasta la
fila del cheat entre 26 filas, y apretar ENTER. **Nadie encuentra eso
solo**, y la prueba es que el usuario fue a buscar una tecla.

Se agrego una tecla dedicada (`tecla_cheats`, F9 por defecto) que **prende
o apaga TODOS de una**. Es el caso comun -- "quiero sacarlos" -- y no tiene
la ambiguedad de "cual de todos" que tendria una tecla por cheat.

### 2. Apagar un cheat NO devuelve el valor viejo

Y eso no estaba dicho en ningun lado. El cheat deja de **forzar** el
numero; el que ya quedo escrito sigue ahi hasta que el juego lo cambie por
su cuenta. Con dinero infinito en 0xFFFF, apagar el cheat no te deja sin
plata: te deja con 0xFFFF y la capacidad de gastarla.

Es inherente a como funciona un cheat de escritura, no se puede "arreglar"
sin guardar el valor original y restaurarlo -- que seria peor, porque el
valor original de hace media hora ya no tiene sentido. Lo que si se puede
es **decirlo**: el aviso al apagar ahora lo aclara.

### 3. Y que se vea que estan puestos

Mientras haya al menos un cheat activo, aparece `CHEATS N` abajo a la
izquierda. Solo aparece si los hay, asi que a quien no los usa no le
molesta nunca, y a quien si, le contesta de un vistazo "estan puestos o
no" -- que es exactamente la duda que tuvo el usuario.

### De paso: una rutina de texto duplicada, unificada

Habia dos copias casi iguales de "dibujar texto con esta fuente": la del
menu y la de los avisos sobre el juego. La segunda estaba dentro de
`sdl_platform.c`, o sea que **no se podia revisar mirandola**. Ahora las dos
usan `font_draw()` (con un parametro para el borde negro, que el texto
sobre el juego necesita y el del menu no).

Eso permitio ver el HUD renderizado antes de entregarlo, sobre un fondo
claro a proposito, que es el caso donde un texto sin borde desaparece.

## 2026-12-08 — Buscador de memoria y códigos GameShark

El usuario pidio el buscador de memoria y de paso paso un codigo real para
este juego: *"Dinero ilimitado (GameShark): 13003954 0000FFFF"*.

### El código se puede usar tal cual, y eso vale implementarlo

Decodificado con el formato de GameShark Advance:

```
1 3003954   0000FFFF
│ │         └─ valor: 0xFFFF
│ └─ direccion: 0x03003954 (IWRAM)
└─ tipo 1 = escritura de 16 bits
```

O sea que el motor ya sabia hacer eso; lo unico que faltaba era aceptar el
formato. Ahora una linea de dos palabras hexadecimales dentro de un cheat
se interpreta como codigo GameShark, con los tres tipos de escritura
directa (0 = 8 bits, 1 = 16, 2 = 32).

**Los codigos CIFRADOS (GameShark/Action Replay v3) no se soportan**, y se
reconocen solos: su direccion no cae en ninguna region de RAM, asi que el
cheat se rechaza con un aviso que lo dice en vez de escribir al azar. Los
demas tipos de codigo (condicionales, "slide", enganches) necesitarian un
interprete de codigos entero y tampoco estan.

### El buscador: la mitad en el juego, la mitad en un script

El problema de los cheats nunca fue aplicarlos: es **saber que direccion
tocar**. La tecnica clasica (la de Cheat Engine) es volcar la RAM, hacer
que el valor cambie, volcar de nuevo y quedarse con lo que cambio como
corresponde.

Se partio en dos a proposito:

- **En el juego** (`F11`): escribe `volcado_NNN.bin` con los 256 KB de
  EWRAM seguidos de los 32 KB de IWRAM, crudos y sin encabezado. Formato
  deliberadamente tonto para que cualquier script lo lea. Se lee **por el
  bus**, igual que el juego, asi que lo volcado es exactamente lo que el
  juego ve.
- **Afuera** (`tools/analysis/buscar_memoria.py`): compara volcados y
  filtra. Es analisis, y asi queda reproducible y fuera del binario, que es
  el criterio del repo.

La tecla tambien funciona **en pausa**, que es cuando mas sirve: el numero
que se ve en pantalla es exactamente el que esta en la RAM en ese momento.

### Dos caminos, segun se vea el número o no

El que se ve (dinero): `--valor 2500`, gastar, `--valor 2300`, repetir.

El que no se ve (una barra): `--todo`, dejar que baje, `--bajo`, quedarse
quieto, `--igual`. **Alternar filtros es lo que descarta rapido**, y por eso
estan los cuatro (`--bajo`, `--subio`, `--cambio`, `--igual`) y no solo el
de igualdad.

Por defecto se buscan los tres anchos (8, 16 y 32) a la vez: un contador de
16 bits leido como 32 no se encuentra nunca, y obligar a adivinar el ancho
de entrada es la forma mas facil de que la busqueda no de nada sin que se
sepa por que.

### Verificado con una búsqueda completa

Con dos volcados construidos sobre IWRAM real y un valor conocido
escondido entre ruido que tambien cambia:

```
pasada 1  --todo --ancho 16   147.456 candidatas
pasada 2  --bajo                4.077 candidatas
pasada 3  --igual                   1 candidata  -> la correcta
```

Y la direccion verdadera se verifico presente en la lista despues de cada
filtro, no solo al final.

### Sobre el código del usuario

En un volcado real de IWRAM al frame 400, `0x03003954` esta en cero junto
con toda esa zona: el juego todavia no la poblo. **No confirma ni desmiente
el codigo** -- eso se sabe jugando. Queda dicho asi y no como "anda".

## 2026-12-08 — Motor de cheats: escrituras por frame, con la validación que evita confundir un typo con un bug del emulador

El usuario pregunto si se podian agregar cheats. En esta arquitectura es de
lo mas natural: **todos los accesos a memoria pasan por el bus**, asi que un
cheat es escribir un valor por el mismo camino que usa el juego.

### Una vez por frame, no una vez

Es como funcionan los cheats en cualquier emulador, y el motivo es el juego:
su propio codigo recalcula y pisa esas variables todo el tiempo. Un "dinero
infinito" escrito una sola vez dura hasta que el juego vuelva a tocar esa
direccion, o sea nada. Escribiendolo cada frame, gana el cheat.

Se aplica justo ANTES de componer la imagen, que es el mismo punto donde el
runtime devuelve el control: asi lo que se ve ya refleja los valores
forzados.

### Solo RAM, y eso es una decisión, no una limitación

Se aceptan EWRAM, IWRAM, paleta, VRAM y OAM. Se rechazan:

- **La ROM**, que es de solo lectura. Aceptar una escritura ahi no haria
  nada y esconderia el error de tipeo.
- **Los registros de I/O** (`0x04000000`). Una direccion equivocada ahi
  puede disparar un DMA o reprogramar un timer, y el sintoma seria
  **indistinguible de un bug del emulador**. Perseguir eso cuesta horas, y
  ya paso suficientes veces en este proyecto como para no querer agregar una
  fuente nueva.

El cheat con una direccion invalida no carga, y el aviso dice exactamente
por que.

### La dirección es hexa, el valor no: lo encontró el test

La primera version leia los dos campos igual: decimal salvo marca
explicita. Con eso, `02002004 = 7` -- la forma en que se escribe una
direccion de cheat en todos lados -- se interpretaba como decimal y daba
`0x001E8C54`, una direccion que ni siquiera es RAM. El cheat se rechazaba y
el usuario no tendria forma de entender por que.

Ahora la **direccion** siempre se lee en hexadecimal (con o sin `0x`), que
es la convencion universal de los cheats de consola, y el **valor** se lee
en decimal salvo que lleve `0x` o `h`. Asi "999999" de dinero y "0xFF" de un
contador se escriben cada uno como uno espera.

Lo encontro el test del motor en la primera corrida.

### El menú no conoce el motor de cheats

Los cheats aparecen como filas al final del menu (antes de "volver al
juego", que tiene que quedar ultimo o el menu se lee como si terminara en el
medio). Pero `menu.c` **no incluye** `cheat.h`: se lo pregunta a un
proveedor (`MenuCheats`) que la capa de plataforma llena con el motor real.

Es por la misma razon de siempre en este proyecto: `menu.c` no depende de
SDL ni del runtime, asi que sus tests corren sin la ROM y sin el bus. El
test de las filas de cheats usa un proveedor de mentira.

### Diagnóstico: "no me funciona el cheat"

Es la duda mas comun, asi que el juego la contesta solo. A los ~10 segundos
imprime cuantas escrituras llevan hechas los cheats:

- **cero** -> el cheat esta apagado, o su direccion se rechazo al cargar
  (el aviso de carga lo dice);
- **alto y sin embargo no pasa nada** -> la direccion esta mal y hay que
  buscar otra.

Verificado de punta a punta: 600 escrituras en 600 frames, exactamente una
por frame.

### Lo que todavía no hay, y es lo que de verdad falta

**De donde salen las direcciones.** Hoy hay que saberlas. Las dos formas de
conseguirlas:

1. **Codigos de internet.** Los de GBA son GameShark/Action Replay v3, que
   vienen cifrados; haria falta implementar el descifrado.
2. **Buscarlas uno mismo**, al estilo Cheat Engine: volcar la RAM, cambiar
   el valor en el juego, volcar de nuevo y quedarse con las direcciones que
   cambiaron como corresponde. Encaja bien con las herramientas que ya
   existen en `tools/` y no depende de nadie.

La segunda es la que hace que los cheats sean auto-suficientes, y es el
proximo paso natural.

## 2026-12-08 — Los "4 crashes latentes" no eran crashes: la herramienta gritaba lobo

El usuario pidio cerrar los cuatro saltos de cola pendientes, que se le
habian presentado como *"los unicos crashes latentes conocidos y
localizados"*. **Esa afirmacion era falsa**, y lo primero que hizo esta
tanda fue descubrirlo.

### La medición que lo tiró abajo

Preguntandole a Ghidra que hay en cada direccion de destino
(`CheckAddress.java` sobre el proyecto existente, con `-process`, sin
tocar nada):

```
0x0802C004  push {r4,r5,r6,lr}
0x08014834  push {r4,r5,r6,r7,lr}
0x0801600C  push {lr}
0x08047904  push {lr}
```

Los cuatro destinos son **prologos de funcion**, no direcciones interiores.
Y mirando el C generado, los cuatro despachos van precedidos de
`cpu->lr = <constante>`: son **`bl`, llamadas normales**, no `b`.

Una llamada a una funcion real que no esta lifteada es **correcta**: cae al
interprete, que la ejecuta desde su prologo, y su `pop {pc}` devuelve al
`lr` que el interprete capturo al entrar -- que es justo el que puso el
`bl`. Todo cierra. Por eso dos de ellas se habian ejecutado en la partida
del usuario sin provocar nada.

El bug de verdad (el crash "al entrar al bar") era un `b` a una direccion
INTERIOR de otra funcion, donde el epilogo compartido restaura un `lr`
distinto del que el interprete esta esperando. Nada que ver.

### Por qué la herramienta se equivocó

`audit_tail_jumps.py` buscaba "despacho a constante que no esta en la tabla
de despacho" y llamaba a todo eso salto de cola. De las seis que encontro,
dos eran el bug y cuatro eran llamadas normales. **Una herramienta que
grita lobo hace perder mas tiempo del que ahorra**, y encima convirtio una
falsa alarma en una prioridad de trabajo.

### Decisión: la herramienta distingue, y se renombra

`tools/analysis/audit_dispatch_targets.py` (antes `audit_tail_jumps.py`)
separa las dos cosas:

- **`bl` a funcion sin liftear**: correcto. Liftearla es cobertura y
  velocidad, no correctitud.
- **`b` a direccion interior**: bug latente, con el `RANGE_OVERRIDES`
  sugerido.

El discriminador es que el lifter emite `cpu->lr = <constante>` justo antes
del despacho para un `bl`, y nada para un `b`. Se midio sobre todo el
codigo generado: las 7 llamadas tienen el `lr` exactamente 3 lineas antes,
y ninguna carece de el; la ventana de 8 lineas que usa la herramienta tiene
margen de sobra.

El nombre viejo tambien era parte del problema -- describia una conclusion,
no lo que la herramienta mira.

### Lo que sí se hizo

Liftear las cuatro funciones, que igual valia la pena. Y cada una llamaba a
otra sin liftear, asi que se siguio la cascada hasta cerrarla: **siete
funciones nuevas** (`0x08047904`, `0x0801600C`, `0x08014834`, `0x0802C004`,
`0x080015BC`, `0x0800D7E4`, `0x080479E4`), todas por
`discover_and_lift.py`, todas entrando limpio en huecos entre funciones
conocidas y sin agregar un solo solape nuevo al CSV.

Ahora la auditoria reporta **cero en las dos categorias**.

### Lección

Dos veces en el mismo dia una herramienta de auditoria propia apunto al
lugar equivocado (la otra fue la metrica de "16109 Hz"). El patron comun:
**la herramienta medía una proxy y se reportó la conclusión**. Antes de
convertir la salida de una herramienta nueva en una prioridad, conviene
verificar UN caso a mano -- aca hubiera costado una sola consulta a Ghidra.


## 2026-12-08 — El turbo desfasaba el audio: faltaba un techo de latencia

El usuario, probando el turbo recien agregado: *"el turbo no funciona bien,
cuando dejo de apretar turbo, el audio se desfasa de lo que va pasando"*.

### La causa

Con turbo a 4x el emulador produce audio cuatro veces mas rapido, pero la
placa lo consume a 16384 Hz igual que siempre. El anillo crecia **hasta
llenarse: 32767 cuadros, 2 segundos de audio acumulado**. Al soltar el
turbo, esos 2 segundos se seguian reproduciendo mientras el juego ya habia
avanzado.

El anillo solo descartaba con el buffer LITERALMENTE lleno, que para el
caso de "el productor va mas rapido" es una proteccion que llega
tardisimo. La correccion suave de deriva (8 cuadros por bloque, 1,5%) no
tiene ninguna chance contra una sobreproduccion del 300%.

### El arreglo, en dos niveles

1. **Techo de latencia en el productor.** Por encima del doble del colchon
   objetivo (~130 ms) el cuadro nuevo se descarta. Lo que se acumule de mas
   no es audio que alguien vaya a querer escuchar, es retraso. El techo
   esta por encima de la oscilacion normal (objetivo +- una rafaga), asi
   que en juego normal no se dispara nunca -- los tests lo verifican.
2. **Resincronizacion al soltar el turbo.** Aun con el techo quedan ~130 ms
   de mas, y corregirlos de a 8 cuadros por bloque tarda segundos. Un
   cambio de MODO es el momento correcto para tirar el exceso de una:
   cuesta un salto audible una sola vez, en vez de segundos de desfase.

La resincronizacion la **pide** el productor pero la **hace** el
consumidor, en el proximo `pull`: el indice de lectura tiene un solo
duenio y esa disciplina no se rompe ni por una funcion de conveniencia.

### Por que no simplemente silenciar el audio con turbo

Es lo que hacen varios emuladores, y es mas simple. Se descarto porque el
audio acelerado es informacion util -- se oye cuando termina un dialogo o
arranca otra musica, y eso ayuda a saber cuando soltar el turbo. Con el
techo puesto, el costo de mantenerlo es cero.

**Verificado con un test que simula turbo 4x durante ~10 segundos y despues
vuelve a velocidad normal**, y que falla con el codigo viejo puesto de
nuevo (sin techo, el nivel se iba al tamanio del anillo).


## 2026-12-08 — Más opciones de configuración, y el tamaño de ventana se aplica al instante

El usuario confirmo que el menu funciona (*"pude cambiar los botones, la
resolucion y pude grabar y cargar dentro del juego"*) y reporto un defecto
real: *"cuando cambias el tamanio, no se hace enseguida, hay que cerrar el
exe y volver a abrirlo"*. Pidio ademas mas opciones, nombrando fps y
mostrar fps, y dijo que quiere hacer mods mas adelante.

### El tamaño de ventana no tenía por qué pedir reinicio

No habia ningun motivo tecnico: `SDL_SetWindowSize` y
`SDL_SetWindowFullscreen` lo hacen en el momento, y como el renderer tiene
un tamanio logico fijo de 240x160 (`SDL_RenderSetLogicalSize`), el juego se
reescala solo. Lo unico que todavia pide reiniciar es **prender o apagar el
audio**, porque ahi hay que abrir o cerrar el dispositivo de la placa.

### Qué opciones se agregaron, y por qué esas

El usuario dijo "agrega las que creas". El criterio fue: cosas que cambian
como se juega o como se trabaja, no opciones por tenerlas.

| Opcion | Por que |
|---|---|
| **Pantalla completa** | La companera natural del tamanio de ventana, y ya que este se aplica en vivo, esta tambien. |
| **Mostrar FPS** | Pedido. Ademas dice si la maquina llega a los 59,73 Hz del GBA, que hasta ahora solo se sabia leyendo el log. |
| **Escalado nitido / suave** | A 3x o 4x la diferencia se nota muchisimo. Por defecto nitido: es un juego de pixeles. |
| **Tecla de turbo** (mantener) | En este juego se espera a que pasen cosas. Acelerar es, de lejos, lo que mas cambia la experiencia. |
| **Velocidad del turbo** (2x a 16x) | Que cada uno elija; 4x por defecto. |
| **Tecla de pausa** | Barato y util, y reusa el mismo mecanismo que el menu. |
| **Tecla de captura de pantalla** | Para los mods que el usuario dijo que quiere hacer, y para este proyecto: las capturas son como se verifica lo visual. |

Las cuatro teclas del emulador (menu, turbo, pausa, captura) viven en una
lista **aparte** de los botones del GBA. La lista de botones tiene que
seguir siendo exactamente la del GBA y en el mismo orden que los CSV de
input, que ya se usa en tres lugares.

**Escape siempre abre el menu**, ademas de la tecla configurada: si alguien
se reasigna la tecla del menu a algo raro, no se queda sin forma de entrar.

### Detalles con motivo

- **Turbo**: no cambia el reloj simulado, acorta el periodo entre frames de
  pared. El audio sale acelerado y el anillo descarta lo que sobra, que es
  exactamente para lo que esta esa rama.
- **Pausa**: no hace falta mecanismo nuevo. Igual que el menu, se queda
  dando vueltas sin devolver el control al juego.
- **Captura**: guarda el framebuffer del GBA tal cual, **240x160**, sin la
  escala de la ventana. Una captura sirve para mirar PIXELES (comparar
  contra hardware, documentar un mod) y agrandarla no agrega informacion.
  Formato BMP porque SDL lo escribe con una llamada, sin dependencias.
- **Remapear ahora mira las dos listas.** Una tecla que fuera a la vez
  boton "B" y "turbo" responderia a las dos cosas, y eso jugando es muy
  dificil de entender.

### El menú ya no entra en pantalla: desplazamiento

De 15 filas paso a 23, y en 160 pixeles entran 15. El menu ahora se
desplaza siguiendo al cursor, **lo minimo necesario** (saltar la lista
entera hace perder la referencia de donde estaba uno), con marcas `[` y `]`
en las esquinas para que se vea que hay mas.

### Dos defectos encontrados MIRANDO el render, y el test que los evita

Renderizar el menu a una imagen y mirarlo mostro dos cosas que ningun test
de logica podia ver:

1. La marca de "hay mas abajo" se dibujaba al lado de las filas y **chocaba
   con la columna de valores**: se leia `3X (720X480)>`. Se movieron a la
   linea del titulo y a la de ayuda.
2. Una linea de ayuda media 243 px en un panel de 217 y **se cortaba
   contra el borde**: se veia `... - ESC: SA`.

De ahi salio `menu_panel_inner_width()` y un test que mide **cada** linea de
ayuda en todos los estados, y **cada** par etiqueta+valor, contra el ancho
real del panel. Verificado que falla con el texto largo de antes (243 px
contra 217). Es la clase de cosa que de otro modo descubre el usuario.

### Y un riesgo propio, corregido antes de integrar

Cambiar el filtro de escalado obliga a recrear la textura. La primera
version destruia la vieja y despues creaba la nueva: si
`SDL_CreateTexture` fallaba, el proximo `SDL_UpdateTexture` escribia sobre
NULL y el juego se caia **por un cambio de configuracion**. Ahora se crea
la nueva primero y la vieja solo se destruye si la nueva salio.


## 2026-12-08 — Menú de configuración en pantalla, con la lógica fuera de SDL para poder probarla

El usuario eligio un menu DENTRO del juego antes que una ventana aparte.
Se abre con ESC y permite remapear los diez botones, cambiar el tamanio de
ventana, prender/apagar el audio, el volumen y el colchon. Se guarda en
`sims_config.ini`.

### Como pausa el juego: no hace falta nada

El juego avanza solo cuando el runtime le devuelve el control desde el hook
de VBlank. Mientras el menu esta abierto, ese hook no vuelve. El juego queda
detenido exactamente donde estaba, **sin tocar una sola parte de su
estado**. Esto es consecuencia directa del diseno que impide los savestates
(el flujo de control vive en la pila de C): la misma propiedad que ahi
estorba, aca sale gratis.

### Tres piezas, y por que estan separadas

- `config.{h,c}` -- leer/escribir el archivo. **Sin SDL.**
- `font.{h,c}` -- una fuente de mapa de bits de 3x5. **Sin SDL.**
- `menu.{h,c}` -- la maquina de estados Y el dibujo. **Sin SDL.**

La capa de SDL solo traduce teclas a acciones y le pasa un buffer de
pixeles. La razon es poder PROBAR: el menu se dibuja dentro del framebuffer
de 240x160 antes de que SDL lo escale, asi que `menu_render()` escribe en un
buffer plano y un test puede renderizarlo y mirarlo. Descubrir un menu
ilegible apretando ESC en el juego es el peor momento para descubrirlo.

### Por que una fuente propia

El texto tiene que verse a 3 pixeles de ancho, dentro de un framebuffer de
240x160. Una TrueType no ayuda a ese tamanio, y meter SDL_ttf (con freetype
atras) por un menu de configuracion seria una dependencia enorme para nada.
Los glifos se escriben con '#' y '.' para poder revisarlos MIRANDOLOS, que
es la unica forma practica de ver que una letra esta mal dibujada.

Hay un test que recorre **todo** el texto que el menu puede llegar a
dibujar, en los dos estados y en todas las filas, y verifica que cada
caracter tenga glifo. Sin eso, un caracter faltante se descubre en pantalla.

### Decisiones chicas que importan

- **Remapear una tecla que ya estaba en otro boton se la saca al otro.** Dos
  botones con la misma tecla hace que el juego responda a las dos cosas a la
  vez, y eso jugando es dificil de entender.
- **Los valores numericos no dan la vuelta.** Pasar de volumen 100 a 0 de un
  flechazo es un sobresalto, no una comodidad.
- **Las variables `SIMS_*` mandan sobre el archivo.** El archivo es la
  preferencia del usuario; las variables son el override para depurar, y
  varias existian antes que el archivo.
- **El archivo se crea solo la primera vez**, con comentarios explicando
  cada opcion: un archivo que no existe es un archivo que el usuario no sabe
  que puede editar.
- **Un typo no tira la configuracion entera.** Clave desconocida, valor
  fuera de rango o linea sin `=` se ignoran y el resto se sigue leyendo. Hay
  un test que pone todos esos errores juntos y verifica que la ULTIMA clave
  buena del archivo se lea igual.
- **El colchon de audio se cambia en vivo**, sin reiniciar: la correccion de
  deriva del anillo converge sola al objetivo nuevo
  (`audio_ring_set_target`). Solo el tamanio de ventana y prender/apagar el
  audio piden reiniciar.


## 2026-12-08 — La partida se guarda en disco (.sav). Dónde y cuándo

El usuario, despues de confirmar que el juego es jugable: *"ya que se cierra
el juego y no hay nada guardado"*. El chip EEPROM funcionaba desde la Fase 4,
pero vivia solo en memoria -- `save.c` lo decia textualmente y dejaba la
persistencia pendiente "porque depende de decisiones de producto que no
corresponde asumir aca". Estas son esas decisiones.

### Division de responsabilidades

El runtime sabe QUE hay que guardar (`save_load_file`, `save_flush_file`,
`save_is_dirty`, `save_write_count`); la capa de plataforma decide DONDE y
CUANDO. Se mantiene asi porque el runtime no debe conocer rutas ni politicas
de disco, igual que no conoce SDL.

### DONDE: al lado de la ROM, misma base, extension .sav

`rom/baserom.gba` -> `rom/baserom.sav`. Es la convencion de los emuladores, y
tiene una ventaja concreta para este proyecto: el formato son **los 8 KB
crudos del chip, sin encabezado**, asi que el .sav es intercambiable con uno
de mGBA/BizHawk. Eso permite comparar una partida nuestra contra hardware de
referencia, que es como se verifica todo aca.

`SIMS_SAVE=<ruta>` lo cambia; `SIMS_SAVE=` (vacio) desactiva la persistencia.

### CUANDO: cuando la rafaga de escrituras TERMINA, y al cerrar

No en cada frame (son 8 KB y el juego escribe de a rafagas), y no solo al
cerrar (si el proceso muere de golpe no se guarda nada). Se espera **medio
segundo sin escrituras nuevas** y se vuelca una sola vez. A lo sumo se
pierde medio segundo.

Para medir "hace cuanto que no escribe" hace falta un **contador** de
escrituras, no el flag de sucio: el flag se queda en 1 toda la rafaga. Primera
version de este codigo usaba el flag y volcaba a mitad de rafaga; se corrigio
antes de integrarlo.

### Detalles que importan y por que

- **Un .sav mas corto que 8 KB se acepta** (chips de 512 bytes son reales) y
  el resto queda en el estado fisico de "nunca escrito" (todos los bits en 1).
- **Un .sav ilegible NO se pisa.** Se avisa fuerte y se arranca con el chip
  limpio, pero no se vuelca nada encima hasta que el juego escriba: pisar la
  partida del usuario con una vacia es el peor resultado posible.
- **Un chip recien inicializado o recien cargado no esta sucio**, asi que no
  se vuelca. Reescribir un .sav bueno con uno identico solo agrega el riesgo
  de dejarlo a medias.
- **El volcado chequea `fwrite`, `fflush` Y `fclose`.** Un `fclose` que falla
  al vaciar el buffer deja un .sav incompleto, y esto es la partida del
  usuario.
- Al cerrar la ventana el volcado va **primero**, antes de cerrar audio y
  video: si algo de eso falla, lo que no se puede perder es lo que se jugo.

### Savestates: NO, y el motivo es arquitectonico

El usuario los pidio en la misma frase. No se pueden hacer como snapshot en
el diseno actual, y conviene que quede escrito por que: el flujo de control
del juego esta codificado en la **recursion de C**. `func_08000000(&cpu)`
nunca retorna, y el frame se presenta desde decenas de llamadas de
profundidad (via el hook de VBlank). Un savestate necesitaria guardar y
restaurar esa pila nativa, que no se puede en C portable; guardar registros y
memoria no alcanza.

Alternativas, con su costo real:

- **Correr el juego en su propia pila** (fiber/contexto propio) para poder
  snapshotearla entera. Da savestates de verdad, pero es cirugia en el nucleo
  del runtime y arrastra codigo por plataforma.
- **Repeticion de input**: ya grabamos la secuencia de botones y el runtime es
  determinista (comprobado: test_boot reproduce corridas enteras). Cargar
  seria repetir acelerado. Portable, pero una partida de 15 minutos tarda
  ~5 minutos en cargar: sirve de respaldo, no de quicksave.

Decidido con el usuario: **primero la persistencia del guardado propio del
juego**, que es lo que resuelve el problema que reporto. Los savestates
quedan anotados con este obstaculo.


## 2026-12-08 — Un salto de cola traducido como llamada: el crash "al entrar al bar"

El usuario confirmo que **el audio ya se escucha bien** y reporto un crash
nuevo: *"estuve jugando artos minutos y crasheo en la mision de recoger los
pollos del tio Palurdete al entrar al bar"*.

El bat de grabar dejo todo lo necesario: `traces/partida.log` con el motivo
y `traces/partida.csv` con 25.430 filas de input. Las dos ultimas lineas del
log eran el diagnostico completo:

```
interp: 0x030007DC (arm) no esta lifteada -- se interpreta
scheduler_wait_vblank: REENTRADA detectada -- un IRQ en servicio intento
  esperar OTRO VBlank desde adentro
```

### La forma del bug

`0x030007DC` no es una funcion: esta **28 bytes dentro** de `FUN_030007c0`.
Y el que salta ahi es `func_030008a4`, con un `dispatch_call` a una
direccion constante. Los dos son variantes del mezclador de Krawall:

```
FUN_030007c0                       <- entrada A
    stmdb sp!,{r4-r11,lr}              prologo propio
    ldrb r3,[r0,#0x1e]                 una variante del parametro
    ...
  cuerpo_compartido:                   <- 0x030007DC
    ...
    ldmia sp!,{r4-r11,lr}; bx lr       epilogo UNICO

FUN_030008a4                       <- entrada B
    stmdb sp!,{r4-r11,lr}              su PROPIO prologo
    ldrb r3,[r0,#0x1f]                 la OTRA variante del parametro
    add r1,r1,#8
    add lr,r5,#1                       <-- usa lr como SCRATCH
    b cuerpo_compartido                <-- SALTO, no llamada
```

El lifter emitia ese `b` como `dispatch_call(0x030007dc)` + `return`. Para
una LLAMADA estaria bien; para un SALTO rompe en dos pasos:

1. La direccion es interior a otra funcion, asi que no esta en la tabla de
   despacho y cae al interprete.
2. El interprete corta cuando el PC vuelve al `lr` **que tenia al entrar**.
   Pero el cuerpo compartido termina restaurando el `lr` REAL (el que
   guardo el prologo de la entrada B), y esta rutina **pisa `lr` como
   scratch justo antes del salto** (`add lr,r5,#1`). O sea que el `bx lr`
   del epilogo no se reconoce como retorno: el interprete **sigue
   ejecutando el codigo del llamador**, y del llamador del llamador, hasta
   chocar con alguna guarda. En la partida del usuario choco con la de
   reentrada de VBlank y aborto.

Al principio se atribuyeron a este bug las direcciones raras que aparecen
en el log (`0x03007160`, `0x03005E60`, `0x03002A20`, todas en la zona de
PILA de IWRAM). **Es falso, y se comprobo midiendo**: aparecen IGUAL en una
corrida antes y despues del arreglo. Son un problema distinto y anterior,
todavia sin diagnosticar -- despachos a la zona de pila que no abortan, pero
que no pueden estar bien.

### La decision

Dos entradas en `RANGE_OVERRIDES` de `tools/lifter/lift_all.py` que abarquen
el cuerpo compartido ADEMAS de la entrada alternativa:

```python
0x03000684: (0x03000604, 0x030006a4),
0x030008a4: (0x030007c0, 0x030008c8),
```

Con eso el salto queda DENTRO de la funcion generada y se emite como un
`goto`: ni dispatch, ni interprete, ni `lr` de por medio. Mismo mecanismo
que el cluster de descompresion que ya estaba en esa tabla.

Alternativa descartada: hacer que el lifter distinga `b` de `bl` y emita un
`goto` a una funcion vecina. No se puede expresar en C entre funciones
distintas, y "pegar" los cuerpos es exactamente lo que ya hace
`RANGE_OVERRIDES`.

### Herramienta nueva, porque buscarlo a mano es caro

`tools/analysis/audit_dispatch_targets.py` (que esta entrada creo con el
nombre `audit_tail_jumps.py`) encuentra los despachos a una direccion
CONSTANTE que no es un punto de entrada registrado. Sobre las 533 funciones
habia **seis**, y las dos de arriba son las que se arreglaron.

**CORRECCION (misma fecha, mas abajo):** las OTRAS CUATRO que esta entrada
daba por pendientes **no eran este bug**. Medido: sus destinos son prologos
de funcion y los despachos son `bl`, o sea llamadas normales a funciones
sin liftear, que el interprete ejecuta bien. La herramienta no distinguia
`bl` de `b` y las reporto a todas como lo mismo. Ver la entrada
"Los 4 crashes latentes no eran crashes".

**Quedan cuatro pendientes**, con el destino en codigo todavia sin
delimitar:

```
func_08001b5c -> 0x0802C004      alcanzada en la partida del usuario
func_08014b40 -> 0x08014834      alcanzada en la partida del usuario
func_080157d0 -> 0x0801600C
func_0804511c -> 0x08047904
```

Las dos primeras se ejecutaron de verdad y **no** crashearon, que encaja con
el mecanismo: traducir un salto de cola como llamada solo explota si el `lr`
que ve el interprete no es el de retorno. Igual son fragiles por
construccion. Para arreglarlas hay que delimitar primero la funcion que
contiene cada destino (`discover_and_lift.py`) y recien despues poner el
rango.

### Nota sobre el repro

La secuencia grabada **no** reproduce el crash: `test_boot` completa los
56.000 frames. Era esperable -- 15 minutos de juego son muy sensibles al
frame exacto de cada tecla, y el crash depende de que el juego llegue a esa
variante del mezclador. El valor del CSV grabado estuvo en otra parte: dice
cuales caminos se ejecutaron de verdad, y asi se supo que dos de los cuatro
pendientes son reales y no teoricos.


## 2026-12-08 — Código automodificante: el handler de audio corre INTERPRETADO a propósito

El usuario, despues del arreglo del ritmo: *"lo probe con el bat y sigue
igual"*. Y tenia razon: el arreglo del buffer circular era real, pero no era
la causa de lo que se oia.

### Lo que se descarto midiendo, antes de teorizar

1. **El emulador llega holgado**: 1600 frames en 8,6 s = 185 fps, tres veces
   el tiempo real. No es falta de CPU.
2. **SDL concede exactamente lo pedido**: 16384 Hz, 2 canales, bloques de
   512. No hay resampleo oculto metiendo su propio buffering. (Esto quedo
   como diagnostico permanente en `audio_open`: si algun dia no coincide, se
   ve en la primera linea del log en vez de investigarse a ciegas.)
3. **El buffer circular anda bien**: 45 segundos de juego real medidos con
   `SIMS_AUDIO_STATS=1` dieron 0 re-cebados, 0 descartados y 81 correcciones
   de deriva en 662.528 cuadros (0,012%). Los 11.776 cuadros sostenidos son
   todos del cebado inicial y no crecen.

### La causa real

Medido: entre dos rebobinados del buffer de mezcla se consumian **1074-1076
muestras, no 1104**. El buffer mide 1104 bytes por canal, asi que la **cola
de cada buffer no se leia nunca**: un salto en la onda cada 67 ms, unas 15
veces por segundo.

El periodo lo fija `TM1CNT_L`. El juego lo escribe dos veces: `0xFBCD`
(1075 cuentas) en `kraInit`, y despues `0xFBB0` (1104, el largo exacto del
buffer). **Nuestro build solo hacia la primera.**

Preguntandole a BizHawk quien escribe ese registro: `0x03000058` y
`0x03000068`, en IWRAM, con el mismo llamador que el handler del IRQ de
Timer1. Pero nuestro despachador **nunca** salta a esa zona (medido: la
unica direccion de `0x030000xx` a la que despachamos es `0x03000004`).

La explicacion esta en la ROM. El word que se copia a IWRAM `0x0300004C` es
`e59f0034` = `ldr r0,[pc,#0x34]`, **no** el `bx lr` que hay ahi en runtime:

```
0300004C  ldr r0,[pc,#0x34]    ; r0 = 0x04000104 (TM1CNT_L)   <- ORIGINAL
03000050  ldr r1,[r0]
...
03000068  str r1,[r0]          ; programa el periodo definitivo (0xFBB0)
0300006C  ldr r1,[pc,#0x4]     ; r1 = 0xe12fff1e  ("bx lr")
03000070  sub r0,pc,#0x2c      ; r0 = 0x0300004C
03000074  str r1,[r0]          ; SE AUTO-PARCHEA
03000078  bx lr
```

Es un **one-shot que se apaga solo**: la primera vez que entra el IRQ de
Timer1, la ejecucion cae mas alla de `0x0300004C`, programa el periodo real
y escribe un `bx lr` encima de `0x0300004C` para no volver a hacerlo.

Nuestro proyecto de Ghidra se sembro desde un volcado de IWRAM tomado
**despues** de ese auto-parche, asi que la funcion lifteada tenia el
`return` ahi y la cola no existia para nosotros.

### La decision

Una recompilacion estatica **no puede** representar esto: la funcion C
congela una de las dos versiones del codigo, cualquiera que se elija. Pero
el interprete de respaldo (`src/runtime/interp.c`) si puede, porque lee cada
instruccion de la memoria viva a traves del bus, igual que el hardware.

Asi que `0x03000004` se **omite de la tabla de despacho a proposito** y
corre interpretada. Mecanismo nuevo y documentado: `SELF_MODIFYING` en
`tools/lifter/gen_dispatch_table.py`, una tabla direccion -> motivo, del
mismo estilo que `RANGE_OVERRIDES` del lifter.

No es una limitacion que se tolera: es el mecanismo correcto, y es
exactamente para esto que CLAUDE.md pedia un interprete de respaldo desde la
Fase 3. El costo es despreciable (una rutina de 20 instrucciones, 15 veces
por segundo).

**Medido despues: el origen avanza exactamente 1104 bytes en cada
rebobinado, siempre.** Y `TM1CNT_L` recibe su `0xFBB0`.

Alternativas descartadas:

- **Emular el auto-parche dentro del codigo generado** (un `if` que lea
  `mem_read32(0x0300004c)` y decida). Seria fiel, pero exige meter en el
  lifter un concepto de "instruccion que vive en memoria escribible" para un
  solo sitio conocido; el interprete ya resuelve el caso general gratis.
- **Re-sembrar Ghidra desde la imagen original de la ROM** para que la
  funcion lifteada incluya la cola. Haria correr el one-shot en CADA IRQ en
  vez de una sola vez, que no es lo que hace el hardware, y encima pide
  tocar el proyecto de Ghidra, que esta anotado como operacion destructiva.

### Lo que lo vigila de ahora en mas

- `tests/runtime/test_dispatch_table.c` verifica el invariante de verdad:
  toda direccion de `symbols/functions.csv` esta **en la tabla O declarada
  automodificante**, nunca las dos cosas, y chequea puntualmente que
  `0x03000004` siga fuera de la tabla. Antes el test exigia que estuviera
  registrada, y se limitaba a contar.
- `tests/runtime/test_interp.c` tiene un caso nuevo con la forma exacta del
  patron real: un one-shot que se escribe un `bx lr` encima. Verificado que
  **falla** si se le pone al interprete una cache de instrucciones, que es
  justo lo que hace de hecho una recompilacion estatica.


## 2026-12-08 — El ritmo del audio sale de sdl_platform.c a un archivo propio, para poder probarlo

Con el audio ya sonando, el usuario reporto: *"si bien ahora la musica y
sonidos se escuchan bien, pero no del todo bien, como un 80% se escucha
bien, pero la musica a veces tiene retrasos o saltos, como artefactos, como
si tuviera un poco de delay pero despues se ajusta, como que no suena
limpio"*.

### Lo primero: NO era la frecuencia

Medido antes de tocar nada: desde que el motor de sonido arranca (frame 28),
el productor entrega 431.543 cuadros en 1572 frames = **16396 Hz contra los
16384 Hz nominales, 0,07% de desvio**. El ritmo estaba bien.

De paso, una trampa que ya mordio dos veces en el mismo dia: el "~16109 Hz"
que imprime `test_boot` sale de dividir por TODOS los frames, incluidos los
~28 del arranque en los que todavia no hay audio. Es una metrica agregada
que apunta al lugar equivocado.

### La causa

El anillo arrancaba **vacio** con el dispositivo ya andando, y las dos
puntas son a rafagas con granos distintos: el emulador entrega ~274 cuadros
de golpe cada 16,7 ms, y la placa pide un bloque entero de una sola vez. Con
el anillo en cero su nivel se queda pegado ahi: **cada bloque se vacia a
mitad de camino y sostiene la ultima muestra el resto**. Eso es literalmente
"un poco de delay y despues se ajusta".

### Decision: sacarlo a `src/platform/audio_ring.{h,c}`

La logica del arreglo (colchon, cebado, correccion de deriva, re-cebado) es
chica pero facil de equivocar, y **equivocarla se OYE y no se ve**: vivia en
`sdl_platform.c`, donde no se puede probar sin una placa de sonido y una
ventana. Ahora vive aparte, sin dependencia de SDL, con
`tests/platform/test_audio_ring.c` ejercitandola con el MISMO patron de
rafagas que tiene el juego de verdad.

Valio inmediatamente: **el test encontro dos bugs en el arreglo mismo**,
antes de que el usuario tuviera que volver a escuchar nada.

1. **Autoridad de correccion insuficiente.** Corregir un cuadro fijo por
   bloque son 0,2% de autoridad sobre el ritmo. Alcanza para el 0,07% del
   emulador, pero no para el reloj de la placa del usuario, que puede estar
   mas lejos. Con autoridad insuficiente el nivel se escapa igual, nada mas
   que despacio. Ahora la correccion es proporcional al error, con tope en
   `bloque/64` (1,5%).
2. **Los dos lados no son simetricos.** El disparo del lado bajo era
   proporcional al objetivo (`target/2`), y para colchones chicos eso cae
   POR DEBAJO del tamanio de un bloque: medido, el nivel bajaba a 491
   cuadros con bloques de 512 y el anillo se vaciaba igual (10.000 cuadros
   sostenidos y hasta 19 re-cebados en 2 millones). Quedarse con latencia de
   mas es una molestia; quedarse corto es un hueco audible. El lado bajo
   ahora es un margen ABSOLUTO (bloque + rafaga) y el alto sigue siendo
   proporcional.

Medido despues del arreglo, sobre 2 millones de cuadros y tres ritmos
distintos: **cero cuadros sostenidos, cero re-cebados, cero descartados**, y
la correccion queda en 0,00% cuando el ritmo es exacto.

Se verifico ademas que el test FALLA con el diseno viejo puesto de nuevo
(11 chequeos, incluido "750 cuadros sostenidos por falta de datos"): un test
de regresion que no se vio fallar no vale nada.

### Diales, en vez de numeros fijos elegidos a ojo

- `SIMS_AUDIO_LATENCY=<ms>` cambia el colchon sin recompilar (60 ms por
  defecto; el piso real lo pone `audio_ring_init` segun el tamanio de
  bloque que conceda la placa).
- `SIMS_AUDIO_STATS=1` imprime al salir cuanto hubo que corregir, sostener,
  re-cebar y descartar. El objetivo es que un proximo "no suena limpio" se
  pueda medir en vez de discutir.


## 2026-12-08 — El audio sonaba a pitidos porque una función lifteada estaba cortada por la mitad

**Resultado en una línea:** el motor de sonido rebobina su buffer apagando y
volviendo a prender el DMA; la función de IWRAM que hace eso estaba lifteada
con el cuerpo **truncado justo entre el "apagar" y el "prender"**, así que
el DMA se apagaba y nunca volvía.

### El síntoma y la primera medición

El usuario, tras probarlo: *"se escucha horrible, unos pitidos,
interferencias, silencios, nada de los sonidos y la musica del juego"*.

La hipótesis que había quedado anotada como principal (que el mezclador
tratara como sin signo el byte del FIFO, que es una muestra **con signo**)
se descartó **leyendo el código**: `fifo_pop()` ya castea a `int8_t` y
`current_sample` ya es `int8_t`. El signo estaba bien.

La medición útil salió del propio `test_boot`: **solo el 5,7% de las
muestras tenía señal**. El 94,3% estaba exactamente en el bias. Y el WAV
mostró la estructura exacta del pitido: **8 muestras con señal, 16 en cero,
repetido** — período de 24 muestras a 16384 Hz = **682 Hz**. Eso explicaba
de una los "724 cruces por cero por segundo" que se habían medido el día
anterior y se habían tomado como señal de que había una onda de verdad: no
era música, era el zumbido del artefacto.

### La causa

Volcando los bytes que entraban al FIFO con su dirección de origen, apareció
lo que importaba: **el origen del DMA nunca volvía al principio del buffer**.
Trepaba linealmente (`0x02000450`, `0x02000460`, … `0x02000e30`) y, pasados
los 1104 bytes del buffer, leía lo que hubiera después en la EWRAM.

En hardware real (`tools/trace/sound_dma_probe.lua`, nuevo) el motor
**reinicia el DMA cada ~4 frames**: apaga y vuelve a prender `DMA1CNT_H` y
`DMA2CNT_H`. Ese re-encendido es el **único** mecanismo de rebobinado que
existe: el controlador copia SAD a un registro interno justo al habilitarse
el canal (GBATEK, *"the internal source/destination registers are loaded
when the DMA is enabled"*). En nuestro build: **1 encendido y 398 apagados**
de `DMA1CNT_H` en 1600 frames.

Preguntándole a BizHawk **quién** escribe ese registro (`emu.getregisters()`
dentro del callback de escritura) salió `0x03000020` y `0x03000028`, dos
`strh` con un `orr r1,#0x8000` en el medio. O sea `FUN_03000004`, ARM, 76
bytes. Y la función C generada **terminaba en el primer `strh`**.

El motivo: `symbols/functions.csv` tenía una entrada **espuria**,
`03000024,THUMB,44`, que arrancaba a mitad de esa función ARM — justo en el
`orr` que está entre el apagar y el prender — y encima con el modo
equivocado. `Function.getBody()` de Ghidra no admite que dos funciones se
solapen, así que el cuerpo de `FUN_03000004` quedaba cortado en
`0x03000023`.

**Es la misma clase de bug que ya frenó este proyecto cuatro veces:
metadatos de función mal puestos.** Van cinco.

### Decisión

1. Sacar la entrada espuria de `symbols/functions.csv` (nadie la llamaba
   directo; solo estaba en la tabla de despacho).
2. Agregar `0x03000004: (0x03000004, 0x03000050)` a `RANGE_OVERRIDES` de
   `lift_all.py`, porque la función sigue definida en el proyecto de Ghidra.
   Mismo mecanismo que las otras 25 entradas de esa tabla.

Alternativa descartada: borrar la función en el proyecto de Ghidra. Es
destructivo y ya está anotado como tal; `RANGE_OVERRIDES` existe justo para
no tener que tocarlo.

**Medido después: 5,7% → 81,1% de muestras con señal.** El zumbido de 682 Hz
desapareció (las corridas en cero pasaron a distribuirse como en audio real:
mayormente de 1 muestra, los cruces por cero).

## 2026-12-08 — La dirección de origen del DMA es una copia INTERNA, no el registro SAD

**Segundo bug, independiente del anterior y también necesario.** `dma.c`
hacía persistir el origen entre recargas del FIFO escribiendo la dirección
avanzada **de vuelta en el registro SAD**. La intención era correcta (sin
persistencia no se terminaría de reproducir ningún buffer de más de 16
bytes), la implementación no: el hardware real nunca toca SAD, avanza una
copia interna que carga desde SAD **al habilitarse el canal**.

Con el bug, el valor que había escrito el juego se perdía, así que incluso
con el reinicio funcionando el rebobinado habría leído una dirección ya
pisada por nosotros. Los dos arreglos hacían falta.

Ningún test lo atrapaba, y vale entender por qué: el escenario que ya
existía verificaba que el SAD **avanzara** entre recargas, y eso era cierto
en los dos casos. Se agregaron dos comprobaciones que sí discriminan — que
el registro SAD quede **intacto**, y que re-habilitar el canal **rebobine**
al principio del buffer — y se verificó que fallan con el código viejo
puesto de nuevo.

## 2026-12-08 — El mezclador ahora es ESTÉREO de verdad (era mono sumando los dos canales)

Con el audio arreglado apareció un recorte nuevo: el rango de salida se iba
a `0x018..0x3FC` (los topes del DAC son `0x000` y `0x3FF`).

Causa medida: este juego manda el **canal A solo a la izquierda** y el
**canal B solo a la derecha** (`SOUNDCNT_H=0x9a0c`, bits 9 y 12). O sea usa
A y B como los dos lados de una mezcla estéreo, no como dos voces que se
suman. El mezclador los sumaba en un único valor mono — eso da el doble de
amplitud que cualquiera de los lados reales, y recortaba contra los dos
extremos en cuanto los dos canales tuvieron audio.

`audio_mix_output_lr()` ahora produce los dos valores de 10 bits por
separado, sumando a cada lado solo los canales ruteados hacia ese lado
(GBATEK). `audio_mix_output()` queda como la bajada a mono —el promedio de
los dos lados— y la capa de SDL y el WAV de `test_boot` salen en estéreo.
**Medido: cero muestras recortadas, rango de vuelta a `0x100..0x2FE`.**

Lo que **no** se cambió, a propósito: la escala absoluta del volumen por
canal. La relación 100%/50% es la documentada (2:1); cuánto vale cada una en
el DAC no está verificado contra audio real capturado, y sin el recorte ya
no hay evidencia que lo decida. Queda anotado en `audio.h` en vez de
tocarlo a ojo.


## 2026-11-25 — "Voz 8": causa raíz encontrada. Era un flag de modo ARM/Thumb mal puesto, no el modelo de ciclos

**Resultado en una línea:** `symbols/functions.csv` declaraba
`030009b0` como THUMB; **es ARM**. Los seis eslabones de la cadena del
crash eran artefactos de ese único flag.

### Cómo se llegó

La revisión de prior art (entrada anterior) predijo la *clase* de bug —
límites/modo de función en el driver m4a, no timing — citando un PR de un
recomp hermano sobre el mismo driver. El mecanismo concreto resultó ser
distinto del de ese PR (modo equivocado, no epílogo compartido), pero la
reubicación del diagnóstico fue correcta y es lo que hizo mirar acá.

### Evidencia, en tres vías independientes

**1. Los bytes crudos.** En `0x030009b0`: `e92d4ff0` =
`push {r4-r11, lr}`, el prólogo ARM clásico, seguido de
`ldr r5,[r0,#8]` / `ldr r6,[r0,#0x14]` / `ldrh r7,[r0,#0x1c]`. Los 39
words del cuerpo tienen nibble de condición ARM válido, todos `E`.

**2. De dónde salía el misterioso `+0xe3c`.** Decodificando como ARM:
```
030004d8:  18bd4000  = popne {lr}
030004dc:  112fff1e  = bxne  lr
```
El halfword `0xff1e` de `030004dc` es la mitad BAJA de `bxne lr`. Leído
como Thumb parece la mitad baja suelta de un `BL`, cuyo offset sería
`(0x71e << 1) = 0xe3c`. **Esa instrucción nunca existió.**
`FUN_030004da` (THUMB, 10 bytes) era espuria: arrancaba 2 bytes dentro
de la instrucción ARM de `030004d8`.

**3. Hardware real** (BizHawk, cartucho limpio, 900 frames, input
`to_espanol.csv`; herramienta nueva `tools/trace/shared_tail_probe.lua`,
que engancha EJECUCIÓN y vuelca registros):

| dirección | sin input | con input |
|---|---|---|
| `030009b0` | 0 | **903** |
| `03000c48` (mixer) | 875 | 865 |
| `03001ba0` (IRQ) | 1979 | 1957 |
| `030004dc` | 0 | **1** |
| `03001c1c` | 0 | **0** |

### Hipótesis previas que esto REFUTA

- *"Código compartido entre audio e IRQ; `0x03001c1c` es una cola
  compartida deliberada"*: **falsa**. Hardware real no ejecuta esa
  dirección ni una vez en 900 frames, con o sin input.
- *"`lr` queda fijo en `0x03000de0` en el sitio real de llamada"*: el
  valor era correcto pero estaba **atribuido a la función equivocada**
  (es el `lr` de `030009b0`, no el de `030004da`). En la única ejecución
  real de `030004dc`, `lr = 0x020008B4`.
- *"`channel_struct[+0x14]` es la posición de reproducción PCM"*:
  **falsa** por dos vías — en M4A real `+0x14` es `rhythmPan`, y el
  acceso es un `ldr` de 32 bits, así que `r0` no es un `SoundChannel`.
- *"El crash se debe al desfase acumulado de ~2 frames"*: el desfase
  existe y está medido, pero **no es la causa de este crash**.

### Barrido sistemático

Se chequearon TODAS las funciones de IWRAM comparando el prólogo real
contra el modo declarado. Tres con el modo mal, las tres declaradas
THUMB con prólogo ARM `stmdb sp!`: `030009b0`, `03002900`, `03007390`.

### Corrección aplicada

- `symbols/functions.csv`: las 3 pasan a ARM. `030009b0` además corrige
  el tamaño, 156 → **260** bytes (el tamaño viejo era consecuencia del
  modo mal).
- Eliminada `030004da` (espuria) y una entrada duplicada de `030004b4`
  con tamaño 2 (una función ARM no puede medir 2 bytes). 460 → 458.
- Re-sembradas en Ghidra con `ReseedFunctionAt.java`. **Backup del
  proyecto de Ghidra ANTES**, por el incidente documentado del
  2026-10-20.
- Hubo que borrar un artefacto `tmp_slot0d` (THUMB, 4 bytes) en
  `0x03000aae`, resto de sondeos de sesiones viejas: estaba clavado
  dentro de la palabra ARM de `0x03000aac`, partiéndola, y por eso
  Ghidra calculaba 252 en vez de 260. Es exactamente el riesgo que
  advierte la memoria del proyecto sobre re-sembrar para sondear.
- `func_030009b0.c` re-lifteada: de 33 a **663 líneas**, y **sin un solo
  `dispatch_call` ni llamada a otra función** — es una hoja. La cadena
  del crash queda estructuralmente eliminada.

**IMPORTANTE, para quien siga:** el export de Ghidra (`ExportFunctionsCsv`)
**NO preserva la curación manual** del CSV — propone `_user_irq_handler`
148 (curado: 296) y `0801f680` 342 (curado: 454), ambas correcciones
deliberadas y documentadas. Nunca sobreescribir `symbols/functions.csv`
en bloque con ese export; editar quirúrgicamente.

### Verificación

- **137/137 tests**, 0 regresiones.
- `to_main_menu.csv` 900 frames: sigue completando (4,2 s) — sin
  regresión en el camino que ya funcionaba.
- Sin input, 900 frames: sigue completando.
- Registros de entrada a `030009b0` en nuestro runtime:
  `r0=020008b4 r1=0300115c r2=0000006c` — **coinciden exacto con
  hardware real**. Pila balanceada (delta de `sp` = 0).

### Bug NUEVO que esto destapa (no corregido, caracterizado)

Con `to_espanol.csv`, el camino español ahora **pasa la confirmación de
idioma** (que es donde la documentación previa ubicaba el crash) y llega
limpio hasta el frame 190; en el **frame 191** se vuelve patológicamente
lento. Causa inmediata, por backtrace de gdb: `func_03000afc` (el loop
de limpieza del buffer del mixer, `stmia r0!, {r2-r5}`) recibe
`r0 = 0x1929559C`, una dirección que no existe en el mapa del GBA.

Valores de referencia ya medidos en hardware real para el próximo paso:
`03000afc` corre una vez por frame con **`r0 = 0x0300115C`** (IWRAM) y
**`r1 = 0x114`**. O sea el puntero al buffer de mezcla se corrompe en
algún punto entre el frame 190 y el 191, aguas abajo de una entrada a
`030009b0` que ya se verificó correcta.

Nota de honestidad: no se corrió `to_espanol.csv` ANTES de este cambio,
así que la comparación "antes crasheaba en la confirmación" viene de la
documentación del proyecto, no de una medición propia de esta sesión. Lo
que sí está verificado por inspección es que la cadena del crash ya no
puede ocurrir: `func_030009b0` no contiene ningún `dispatch_call`.

## 2026-11-25 (continuacion 15) — Interprete de respaldo: un solo modelo de ciclos con dos implementaciones

**Decision 1: construir el interprete de respaldo que el CLAUDE.md pide
desde la Fase 3.** Hasta ahora `dispatch_call()` abortaba al no encontrar
una direccion. Abortar fue correcto mientras no hubiera alternativa (seguir
sin saber que instruccion viene corrompe el estado en silencio), pero el
costo se volvio el cuello de botella real: cada destino nuevo detiene el
juego hasta que alguien lo encuentre y liftee a mano. Alternativa
descartada: seguir lifteando a mano indefinidamente — funciona, pero
converge un nivel por ronda y cada ronda cuesta una sesion.

**Decision 2: el modo ARM/Thumb viaja con la direccion
(`dispatch_call_mode`), nunca se adivina.** El interprete necesita saber
como decodificar los bytes del destino, y `dispatch_call()` recibia la
direccion ya enmascarada. Alternativas descartadas: (a) mirar los bytes del
destino y deducir el modo — es la clase exacta de suposicion que ya causo
cuatro bugs en este proyecto; (b) leer `cpu->TB` — medido: el `bx` de ARM
lo escribe, el de Thumb no (12 sitios si, 6 no), asi que no es confiable.
Lo que SI es exacto: el bit 0 del registro origen del `bx` (que el p-code
conserva aunque enmascare el pc), y para todo lo demas el modo de la
funcion que contiene la instruccion, porque ARMv4T no tiene `blx` y una
rama directa nunca cambia de modo. Se agrego el parametro `thumb` a
`FunctionLifter`, alimentado por la columna `mode` de
`symbols/functions.csv`. Se mantuvo `dispatch_call()` como envoltorio con
modo "desconocido" (-1): con -1 el fallback aborta con un mensaje que lo
dice, en vez de interpretar bytes ARM como si fueran Thumb. Efecto
colateral bueno: los stubs de test registran la direccion ENMASCARADA, asi
que ningun test existente cambio.

**Decision 3 (la importante): el interprete ESPEJA el modelo de ciclos del
lifter, incluso donde el del lifter esta mal.** El test diferencial
encontro que el lifter no cobra los wait-states de ROM de las cargas del
literal pool en Thumb (artefacto de como Ghidra representa esa
instruccion; la forma ARM si los cobra — la omision es asimetrica entre
modos). Fisicamente GBATEK es claro: esos ciclos se pagan. Alternativa
descartada: hacer el interprete fisicamente correcto y documentar la
diferencia. Se descarto porque el interprete existe para que el juego siga
corriendo donde no hay codigo lifteado, y para eso tiene que correr a la
MISMA velocidad que correria el codigo lifteado; dos modelos distintos
harian que el pacing cambie de regimen justo en los tramos nuevos y sin
verificar, en un proyecto cuyo problema abierto conocido es precisamente un
desfase de frames acumulado. Un solo modelo con dos implementaciones
identicas es una invariante mucho mas fuerte, y es la que el test
diferencial verifica EXACTO (sin tolerancia). El hueco se MIDE sin cobrarlo
(`g_interp_thumb_literal_extra`), que es el dato que la linea de
calibracion necesita.

**Decision 4: la lista de funciones del test diferencial la genera un
script, no una persona.** Una lista curada a mano se convierte en "las que
pasan", que es justo lo que el CLAUDE.md prohibe.
`tools/lifter/gen_interp_diff_list.py` aplica un criterio mecanico y
documentado, y ademas imprime cuantas descarta por cada razon — uno de esos
contadores (36 funciones cuyo C generado no termina en un `return` real) es
de paso un termometro de cuantos limites de funcion habria que revisar.

**Verificacion en tres niveles** (detalle en docs/PROGRESS.md): instruccion
por instruccion con encodings a mano; diferencial contra el C lifteado de
51 funciones reales (registros, flags, memoria y ciclos, exacto); y de
punta a punta con `tools/lifter/verify_interp_fallback.py`, que saca una
funcion real del conjunto lifteado y comprueba que un boot de 900 frames da
5400 volcados identicos byte a byte y el mismo reloj en los 774
VBlankIntrWait.

**Limitacion documentada:** el test diferencial solo puede comparar
funciones que viven en ROM. Las de IWRAM (driver de audio, handler de IRQ)
no: esos bytes solo existen despues de que el juego los copie al arrancar,
y en un `bus_init()` limpio IWRAM esta en cero — el camino lifteado
funciona igual (tiene la semantica compilada adentro, no hace fetch) pero
el interprete leeria ceros como si fueran codigo. Encontrado por medicion,
no por razonamiento previo: eran las 2 unicas fallas de estado de la
primera corrida del test.

## 2026-11-25 (continuacion 14) — El caso del switch que falta es `08015fc6`, y el cuello de botella esta en `func_08027e7c`

### Que caso falta

Enganchando la ejecucion de los 9 casos en hardware real: **solo dos se
usan**, y la suma cierra exacto con la cabecera.

| direccion | REAL | NUESTRO |
|---|---|---|
| cabecera `08015f68` | 163 | **2** |
| caso `08015fc0` | 32 | 3 |
| caso `08015fc6` | **131** | **0** |
| los otros 6 casos | 0 | 0 |

**`08015fc6` es el caso que falta**: 131 ejecuciones en hardware real,
cero en el nuestro. Es casi seguro el que enciende BG2.

### El cuello de botella no esta en el switch

Los argumentos con que se llama a la cabecera **coinciden exacto** en
los dos lados (`r0=08015F69 r1=0x13 r2=08057980`) y el llamador tambien
(`func_08027e7c`, `lr=0x08027E99`). Subiendo por la cadena:

| funcion | REAL | NUESTRO |
|---|---|---|
| `func_08025c0c` (loop del menu) | 1 | 1 |
| `func_08027cac` | 646 | 462 |
| `func_08027e7c` | 646 | 486 |
| cabecera `08015f68` | 163 | **2** |

O sea `func_08027e7c` corre a ~75% del real (consistente con el desfase
de frames ya conocido), pero **despacha a la cabecera solo 2 veces de
163**. Hay una condicion adentro de `func_08027e7c` que casi nunca se
cumple en el nuestro.

### Observacion lateral sin explicar

Hardware real ejecuta `0x0804ccf0` **cero** veces en 1500 frames, pero
nuestro camino a la cabecera pasa por ahi
(`func_08027e7c` → `func_0804ccf0` → `dispatch_call(0x08015F68)`).
Puede ser un veneer de interworking inocuo, o una pista: conviene
mirarlo cuando se ataque la condicion.

### Proximo paso

Encontrar la condicion dentro de `func_08027e7c` que decide despachar a
`0x08015f68`, y que dato lee. Despues comparar ese dato contra hardware
real. Es el mismo patron que resolvio la animacion de paleta: localizar
el gate, medir su entrada en los dos lados.

### Nota sobre el metodo

Esta linea de trabajo viene convergiendo por niveles (pantalla → DISPCNT
→ bloque sombra → switch → cabecera → su llamador), un nivel por ronda.
Funciona, pero es lento. Si sigue asi, vale considerar atacar el
**interprete de respaldo** que el CLAUDE.md pide (`src/runtime/dispatch.c:13`
admite que no existe): convertiria cada divergencia de este tipo en un
log en vez de una cacería, y es la deuda que mas veces aparecio
mencionada en este archivo.

## 2026-11-25 (continuacion 13) — Cadena completa del bit BG2 faltante: es un CASO DEL SWITCH que no corre

Medicion pedida, hecha. **Cadena completa, sin resolver el ultimo
eslabon.**

### Dos correcciones de medicion propias

1. **"Nuestro `DISPCNT` vale 0"** (entrada 11): falso, artefacto de leer
   un proceso muerto. El valor real es `0x5b40`.
2. **"Nuestro runtime solo escribe `DISPCNT` 10 veces contra las 24 del
   real"** (entrada 12): tambien enganioso. Un watchpoint de gdb sobre
   `g_io` dispara con los CAMBIOS de valor, no con las escrituras.
   Contando LLAMADAS a la funcion que escribe: **nosotros 1443, el real
   1471** en 1500 frames -- practicamente iguales, y con el mismo
   llamador (`lr=0x0801f7a5`, dentro del handler de VBlank).

O sea: todo el mecanismo de escritura de DISPCNT funciona bien. Lo que
difiere es el VALOR.

### La cadena, medida de punta a punta

1. La UI falta porque `DISPCNT` no tiene el **bit 10 (BG2)**: nuestro
   `0x5b40` contra el real `0x5f40`. Con `WINOUT=0x003c` ocultando
   BG0/BG1 fuera de la franja `y=138..160`, sin BG2 el area util queda
   con solo BG3 y OBJ.
2. `DISPCNT` lo escribe cada frame `func_0800d3b0`, copiando desde un
   **bloque de registros "sombra"** en IWRAM. El DISPCNT sombra vive en
   **`0x03002ef4`** (encontrado buscando el valor `0x5b40` en el volcado
   de IWRAM: aparece en una sola direccion).
3. Ese valor se construye **bit a bit**:
   `0x5840` (WIN1+OBJ+BG3) → `0x5a40` (+BG1) → `0x5b40` (+BG0).
   **Hardware real sigue a `0x5f40` (+BG2) en el frame ~1210**, y
   despues a `0x1f40` en el ~1240.
4. Quien lo escribe, por backtrace:
   `func_08015fc0` → `func_0801553c` → `func_0800d5c8` → `func_0800d68c`.

### El ultimo eslabon

**`func_08015fc0` es uno de los CASOS del bloque de switch de
`0x08015f68`** -- el mismo bloque que hubo que registrar en
`RANGE_OVERRIDES` hace unas horas. Cada caso llama a un handler
distinto, y cada handler habilita una capa.

Ejecutamos los casos que encienden BG3, BG1 y BG0. **No se ejecuta el
caso que enciende BG2.**

### Proximo paso

Averiguar que caso del switch enciende BG2 y por que no se despacha. El
indice sale de la cabecera `func_08015f68`. Dos caminos:
(a) desensamblar la cabecera y ver de donde saca el indice, y comparar
    ese valor contra hardware real;
(b) enganchar la ejecucion de los 9 casos
    (`08015fc0/fc6/fcc/fd2/fd8/fe4/fea/ff0`) en hardware real con
    `shared_tail_probe.lua` y contar cual corre ahi y no aca.

La opcion (b) es mas barata y da la respuesta directa.

## 2026-11-25 (continuacion 12) — El render incompleto es UN BIT de DISPCNT (BG2), y la entrada anterior tenia un error de medicion

### Correccion de la entrada anterior

La entrada 11 afirmaba que nuestro `DISPCNT` valia **cero**. **Era un
artefacto de medicion.** Se uso `ignore 1 1350` sobre un breakpoint en
`window_build_mask`, pero sin `BOOT_TRACE_OUT_DIR` el compositor casi no
se llama, asi que el contador nunca llego, el programa termino, y el
`printf` posterior leyo un proceso MUERTO -> todo ceros.

**Leccion de metodo:** un `printf` de gdb despues de `run` solo es
valido si el programa esta DETENIDO en un breakpoint. Si corrio hasta el
final, los valores que se leen no significan nada. Verificar siempre que
el breakpoint haya disparado antes de creerle a la lectura.

### El valor real, medido bien

Con el compositor corriendo por frame (`BOOT_TRACE_OUT_DIR` puesto) y
1396 llamadas capturadas:

```
NUESTRO: dispcnt=5b40  winin=3f00  winout=003c  w1h=00f0  w1v=8aa0
REAL:    dispcnt=5f40  winin=3f00  winout=003c
```

- **`winin` y `winout` coinciden EXACTO** con hardware real. La
  implementacion de ventanas de la entrada anterior es correcta.
- `dispcnt` difiere en **un solo bit**: el 10 (`0x400`) = **BG2
  enable**. Nosotros `0x5b40`, el real `0x5f40`.

### Por que un bit borra media pantalla

`w1v = 0x8aa0` -> WIN1 cubre solo las filas **138 a 160**, una franja
fina abajo. Y `WINOUT = 0x003c` deja visibles afuera solo BG2, BG3, OBJ
y efectos -- **BG0 y BG1 quedan ocultos fuera de esa franja**.

Asi que con BG2 deshabilitado, en todo el area util de la pantalla solo
quedan BG3 y OBJ: desaparece casi toda la UI. El teclado en pantalla y
los paneles viven en las capas que el combo ventana+BG2 deberia dejar
ver.

### Quien escribe DISPCNT

Backtrace sobre las 10 escrituras de nuestra corrida: **todas** salen de
`func_0800d3b0` (la primera, el `0x0000` inicial, de `func_0800d564`).
La secuencia nuestra es `0040 -> 1840 -> 0940 -> 0240 -> 1040 -> 1540
-> 1740 -> 1840 -> 5b40` y **ahi se queda**. Hardware real sigue hasta
`0x5c40`/`0x5f40` (escribe DISPCNT unas 24 veces contra nuestras 10).

O sea `func_0800d3b0` funciona -- lo que falta es la LLAMADA posterior
que le pasaria la mascara con BG2 encendido.

### Proximo paso

Averiguar por que el juego no vuelve a llamar a `func_0800d3b0` con BG2
habilitado. Camino sugerido: enganchar la EJECUCION de `0x0800d3b0` en
hardware real con `tools/trace/shared_tail_probe.lua` (acepta
`STP_ADDRS`), ver cuantas veces corre y con que argumentos en esas
pantallas, y compararlo con las 10 nuestras. Es el mismo metodo que
localizo la animacion de paleta del menu.

## 2026-11-25 (continuacion 11) — Ventanas del PPU implementadas; NO eran la causa del render incompleto (la causa es `DISPCNT = 0`)

### Lo que se implemento

Modulo nuevo `src/runtime/window.{h,c}`: mascara de habilitacion por
pixel a partir de `DISPCNT` (bits 13/14), `WIN0H/V`, `WIN1H/V`, `WININ`
y `WINOUT`, aplicada a los fondos, a los sprites
(`obj_render_sprite_ex` recibe la mascara y el bit) y a los efectos de
color (`blend_apply_frame` respeta el bit 5 de WININ/WINOUT).

**Alcance acotado por medicion** sobre 3000 frames reales: solo se
habilita **WIN1**, nunca WIN0 ni la OBJ-window, y `WIN1H` se escribe
**una vez por frame en VBlank** (linea 162) -- no hay animacion por
scanline, asi que el compositor de una pasada la reproduce exacto.
La OBJ-window queda deferida con aviso unico (no se usa nunca).

Test nuevo `test_window` con los casos de GBATEK **y los dos casos
borde REALES que este juego escribe**: `WIN1H=0x1100` (X1>X2, que
GBATEK manda interpretar como X2=240 -- tomarlo literal daria una
ventana vacia) y `WIN1H=0x13f0` (X2=240). **138/138 tests.**

Sin regresion: el logo de EA sigue coincidiendo exacto con hardware
real en BGR555 (los 2707 pixeles de diferencia son el ±1 ya documentado
de la conversion 5→8 bits del volcado).

### Pero NO arreglo el sintoma, y la causa real resulto ser otra

Las pantallas de nombre y personalizacion siguen sin renderizarse
completas. Comparadas contra hardware real con el mismo input, la
diferencia ni se movio (82,7% → 79,1% en un frame, levemente peor en
otros dos).

Midiendo los registros en nuestro runtime en esas pantallas
(frame ~1350):

```
NUESTRO: dispcnt=0000  winin=0000  winout=0000  w1h=0000  w1v=0000
REAL:    dispcnt=5c40  winin=3f00  winout=003c
```

**Nuestro `DISPCNT` vale CERO: la pantalla esta apagada, sin ninguna
capa habilitada.** Por eso no se dibuja casi nada -- y por eso las
ventanas no podian cambiar nada: el camino de `window_build_mask()` ni
siquiera entra en la rama de ventanas, porque los bits 13/14 estan en
cero igual que todo lo demas.

O sea: el render incompleto **no es un problema del compositor**. Es que
el codigo del juego que configura `DISPCNT` para esa pantalla no corre
(o corre distinto) en nuestro runtime.

### Proximo paso

Encontrar quien deberia escribir `DISPCNT` en esa pantalla y por que no
lo hace. Camino sugerido, el mismo que funciono para la animacion de
paleta: enganchar las ESCRITURAS a `0x04000000` en hardware real con
`tools/trace/ppu_feature_probe.lua` (ya las registra), ver desde que
frame y con que valor se setea, y despues buscar en nuestro runtime
quien deberia hacer esa escritura.

Las ventanas se dejan implementadas igual: son correctas, estan
testeadas contra GBATEK y contra valores reales, no regresionan nada, y
van a hacer falta apenas `DISPCNT` tome el valor correcto.

## 2026-11-25 (continuacion 10) — RESUELTO: el menu se anima. Era la heuristica de "retorno vs despacho" del lifter

### La correccion

En `tools/lifter/codegen.py`, el caso BRANCHIND pedia DOS señales para
emitir un `return`:

```python
if self.saves_lr and self._is_stack_pop_then_branch(insn_addr):
```

**El `saves_lr` sobraba y ademas hacia dano.**

Sobraba porque el contraejemplo que lo motivo (el despacho por tabla de
`_user_irq_handler`, que guarda `lr` para su propio epilogo pero salta
a `tabla[indice]`) **ya lo rechaza la otra señal**: ahi el LOAD del
destino no viene de `sp`, asi que `_is_stack_pop_then_branch()` da
False por su cuenta. Las dos condiciones nunca fueron independientes:
la segunda implica lo que la primera queria asegurar.

Hacia dano porque falla justo en los puntos de entrada secundarios: una
direccion lifteada sin incluir el `push {lr}` de la funcion que la
contiene no tiene `saves_lr`, asi que su `pop {rN}; bx rN` final --
que es un retorno por construccion -- se emitia como
`dispatch_call(cpu, lr)`. Eso pedia la direccion de retorno como si
fuera una funcion nueva, y sembrarla generaba un C que entra salteando
el prologo pero ejecuta el epilogo: underflow de pila.

Nueva condicion, conservando la precedencia del Caso 2 (despacho que
vuelve):

```python
if (self._is_stack_pop_then_branch(insn_addr)
        and not self._prepares_new_lr(insn_addr)):
```

### Limpieza de las dos direcciones espurias

Con la heuristica arreglada, nadie las pide mas:

- **`0x08000698`** — es la direccion de RETORNO del `bl` de
  `0x08000694`. Eliminada del CSV y de Ghidra.
- **`0x08001d4e`** — etiqueta interna de `func_08001ccc`: **no tiene
  prologo** (`ldr r5,[r4,#12]`) y aun asi llega a la cola compartida
  que hace `pop {r4,r5,r6}; pop {r0}; bx r0`. Si fuera una funcion
  llamada con `bl`, ese epilogo desbordaria la pila tambien en hardware
  real, cosa que el juego no puede permitirse. Eliminada.

Al sacarlas, `func_08001ccc` vuelve a su cuerpo completo de 242 bytes.

### Verificacion

- **470/470 funciones lifteadas (100%)**, 137/137 tests.
- Los cuatro caminos (`sin input`, `to_main_menu`, `to_espanol`,
  `to_title_start`) completan sin abortar y **con CERO avisos de pila**
  (antes `to_title_start` disparaba uno).
- **El menu se anima:** 2 pantallas distintas donde antes habia 1, y la
  paleta alterna entre `0x2d9/0x3ff` y `0x3ff/0x2d9` — exactamente el
  intercambio que se midio en hardware real.

### Nota de metodo

El aviso de pila agregado horas antes (`cycle_check_stack()`) es lo que
hizo tratable esto: el punto exacto del cruce salio en UNA corrida,
contra las tres rondas de watchpoints que habia costado antes. Y al
final sirvio tambien como criterio de aceptacion del fix (de 1 aviso a
0).

## 2026-11-25 (continuacion 9) — El underflow de pila es AUTOINFLIGIDO: `func_08000698` no es una funcion

Con el aviso de pila recien agregado, encontrar el punto exacto tomo
una sola corrida. **La causa esta identificada; la correccion no.**

### El aviso funciono exactamente para esto

Breakpoint en `cycle_report_bad_stack` → backtrace en el instante del
cruce (`sp = 0x03008004`, 4 bytes pasado el tope):

```
func_08000000 -> func_080000c0 -> func_080000ec -> func_08025c0c
  -> func_08027cac -> func_08001168 -> func_08000618   <- aca cruza
```

Lo que antes costo tres rondas de watchpoints y una hipotesis falsa,
ahora salio en una.

### `0x08000698` NO es una funcion: es una direccion de RETORNO

Desensamblando la zona:

```
0800068e: ldr  r5,[r4,#4]      <- cabeza del loop
08000690: mov  r0,r4
08000694: bl   0x08001CCC
08000698: adds r4,r5,#0        <- la direccion de RETORNO de ese bl
0800069a: cmp  r4,#0
0800069c: bne  -> 0x0800068e   <- cierra el loop
```

`0x08000698` es la instruccion que sigue al `bl`. No es un punto de
entrada de nada.

### Y la fuga de pila la introduje yo hoy

Durante el descubrimiento de esta misma sesion se sembro `0x08000698`
como funcion y se lifteo con `--range-start 08000618`. Eso genera un
`func_08000698.c` que entra con `goto L_08000698` (linea 424) y por lo
tanto:

- **se saltea los 3 `push` del prologo** (lineas 52, 84, 89, todas
  ANTES de la etiqueta),
- **pero si ejecuta los 5 `pop` del epilogo** (lineas 2385 en adelante).

Resultado: underflow de pila en cada llamada. **El menu congelado es un
bug autoinfligido de esta misma sesion**, no un bug preexistente.

### La cadena que lo pide

`func_080280f0` → `func_08001d4e` → `dispatch_call(0x08000698)`.

`func_08001d4e` deberia RETORNAR ahi (es su `lr`), no llamar. Despacha
a su propia direccion de retorno, lo que significa que recupero un `lr`
equivocado — probablemente por un desbalance propio.

### Intento de correccion, probado y REVERTIDO

`0x08001d4e` cae dentro de los 242 bytes declarados de `08001ccc`, asi
que parecia que `08001ccc` estaba sobre-dimensionada. **Falso:** con
`08001ccc` acotada a 124 bytes el lift falla con `CBRANCH en 08001d18
salta a 0x08001daa, fuera de los limites` — o sea `08001ccc` SI
ramifica dentro del cuerpo de `08001d4e`. **Las dos comparten cuerpo de
verdad**, es el patron de cola compartida, no un simple sobredimensionado.
Todo revertido al estado commiteado (137/137, comportamiento identico).

Dato de hardware real que respalda que ambas son entradas legitimas:
`08001ccc` corre 600 veces con `lr=0x08000699`, y `08001d4e` corre 475
veces con `lr=0x08000A2D` — dos `lr` distintos y consistentes.

### Proximo paso

Arreglar `func_08001d4e` para que RETORNE en vez de despachar a su
direccion de retorno. Como comparte cuerpo con `08001ccc`, lo mas
probable es que necesite el mismo tratamiento de rango
(`--range-start 08001ccc`) y que haya que verificar su balance de pila
con la instrumentacion directa (guardar `sp` antes/despues), que es el
metodo que resolvio la duda sobre `_user_irq_handler`.

Una vez que `08001d4e` retorne bien, `0x08000698` deberia dejar de
pedirse y hay que BORRARLO de `symbols/functions.csv`.

### Guarda que conviene agregar al flujo de descubrimiento

Antes de sembrar una direccion, chequear si es la **direccion de
retorno de un `bl` inmediatamente anterior** (mirar los 4 bytes previos:
si son un par `BL` de Thumb, la direccion es un retorno, no una
funcion). Es el mismo espiritu que el chequeo de modo que se agrego hoy,
y habria evitado todo este bug.

## 2026-11-25 (continuacion 8) — El underflow de pila: el sospechoso principal queda DESCARTADO

Continuacion. Se trazo un frame completo y se verifico el sospechoso.
**Sigue sin resolverse, pero el espacio de busqueda esta mas limpio.**

### `_user_irq_handler` NO es el culpable

La entrada anterior lo senalaba como sospechoso principal (balance +20
en la ventana trazada). **Es falso, y era un artefacto de medicion.**

La ventana del watchpoint empezaba DENTRO del handler (`sp=03007de0`,
por debajo del `sp=03007e28` del punto de espera), asi que capturaba sus
`pop` del epilogo sin haber capturado los `push` del prologo. El +20 era
el desbalance aparente de media funcion.

Verificado de forma directa con instrumentacion temporal en
`irq_service()` (guardar `sp` antes de `func_03001ba0()`, compararlo
despues, avisar si difiere): **0 llamadas desbalanceadas** en toda la
corrida de 1300 frames. El handler de IRQ esta perfectamente
balanceado. Instrumentacion revertida; 137/137 tests.

### Correccion sobre la forma de la fuga

Tambien hay que corregir como se describio la fuga. **No es una fuga
sostenida de 52 bytes por frame**: es una **rafaga de ~11 muestras
consecutivas** (`swi 0x05` 807 a 818), cada una +0x34, y despues `sp`
queda **clavado** en `0x03008098` por las 292 muestras restantes.

Eso cambia la interpretacion: no es "una funcion que pierde 52 bytes
cada vez que se la llama", sino **un evento acotado en la transicion al
menu**. Un candidato natural para esa forma es que el juego, al cambiar
de pantalla, resetee o reacomode la pila (patron comun: `ldr sp, =tope`
para abandonar una cadena de llamadas profunda), y que nosotros
ejecutemos solo parte de eso.

### Lo que sigue en pie

- `sp` termina en `0x03008098`, **fuera de IWRAM** (que acaba en
  `0x03008000`), y nuestro bus lo envuelve con modulo en silencio: los
  `pop` pasan a leer el principio de IWRAM, donde vive el codigo del
  driver de audio. Por eso `r6` vale `0xe3811902`, el primer word de
  `FUN_03000024`. Esa parte de la cadena esta confirmada y no cambia.
- Todas las demas funciones de la ventana trazada dieron balance 0.

### Proximo paso

Acotar la RAFAGA, no el estado estacionario: capturar `sp` en las
muestras 805 a 820 del `swi 0x05` junto con el backtrace completo, y
ver que cambia en el camino del codigo entre la muestra 806 (ultima
estable) y la 807 (primera con +0x34). La pregunta correcta ya no es
"que funcion pierde bytes siempre", sino **"que pasa UNA vez, al entrar
al menu, que mueve la pila 11 veces seguidas"**.

### Defensa barata, ahora mas justificada todavia

Un aviso unico cuando `sp` sale del rango valido de pila habria
senalado el frame exacto del cruce sin ninguna de estas tres vueltas.
Vale la pena agregarlo antes de seguir investigando.

## 2026-11-25 (continuacion 7) — Menu pegado: la causa es un UNDERFLOW DE PILA de 52 bytes por frame

La medicion pedida **refuto la hipotesis anterior** y llevo a la causa
real. Sigue sin corregirse, pero ya no es ambigua.

### La hipotesis anterior era falsa

Se midio de donde se sirve cada IRQ de VBlank:

| origen | cantidad | `r6` correcto |
|---|---|---|
| `swi 0x05` (el punto de espera REAL) | 1232 | 18 |
| `scheduler_tick` (sync periodico) | 16 | 0 |

O sea **el 98,7% de los IRQ se sirven en el punto correcto**. La idea de
que "el IRQ interrumpe en el lugar equivocado" era incorrecta.

### La causa real

Midiendo `sp` en el punto de espera (`swi 0x05`), que deberia ser
constante:

```
muestra 0..806:  sp = 03007df4   (estable, correcto)
muestra 807:     sp = 03007e28   (+0x34)
muestra 808:     sp = 03007e5c   (+0x34)
...              +0x34 por frame
muestra 816:     sp = 03008030   <- CRUZA EL TOPE DE IWRAM (0x03008000)
muestra 818:     sp = 03008098
```

**La pila pierde 0x34 (52) bytes por frame, hacia arriba** — mas pops
que pushes — empezando justo cuando se entra al menu.

### Por que eso corrompe `r6`

IWRAM termina en `0x03008000`. Nuestro bus envuelve los accesos con
modulo (`g_iwram[(addr - IWRAM_BASE) % IWRAM_SIZE]`), asi que una vez
que `sp` pasa el tope, **los pops leen del PRINCIPIO de IWRAM, donde
vive el codigo copiado del driver de audio**. Eso explica exactamente
los valores observados: justo en la muestra 816, cuando `sp` cruza
`0x03008000`, `r6` pasa a valer `0xe3811902` — el primer word de
`FUN_03000024`. No era un puntero corrupto cualquiera: era **una
instruccion leida como dato de pila**.

### Sospechoso principal

Trazando los cambios de `sp` dentro de una iteracion con fuga, el unico
archivo con balance neto distinto de cero es **`func_03001ba0.c`
(`_user_irq_handler`), con +20**. Es justamente la funcion que (a) ya
tuvo su tamanio corregido una vez (318 → 296) y (b) tiene un punto de
entrada SECUNDARIO conocido, `0x03001c1c`, documentado desde hace
sesiones.

Hipotesis fuerte: al entrar al menu se empieza a tomar el camino que
entra por `0x03001c1c` (o alguna otra ruta) que hace el epilogo
completo sin haber hecho el prologo correspondiente, y cada frame
devuelve de mas.

**Nota:** la ventana trazada mostro +20 y la fuga por frame es +52, asi
que puede haber mas de un contribuyente o la ventana fue parcial. Hay
que repetir la traza cubriendo un frame entero.

### Proximo paso

Trazar `cpu->sp` sobre UN frame completo con fuga (entre dos `swi 0x05`
consecutivos de la zona que pierde), sumar el balance por funcion, y
encontrar las que devuelven de mas. El mecanismo de medicion ya esta
armado: watchpoint sobre `cpu->sp` + `info line *$pc` en el bloque
`commands`, y post-proceso sumando deltas por archivo.

**Defensa barata que conviene agregar igual:** el bus envuelve `sp`
fuera de IWRAM en silencio. Un aviso (una sola vez) cuando `sp` sale
del rango valido de pila habria hecho evidente este bug en segundos, en
vez de requerir toda esta cadena. Vale para cualquier bug futuro de
este tipo.

## 2026-11-25 (continuacion 6) — El menu pegado, acotado hasta el registro exacto: `r6` se hereda corrupto por la cadena de IRQ

Continuacion del backtrace. **No resuelto**, pero la cadena esta
completa y el punto exacto de divergencia identificado.

### La cadena entera, medida

```
irq_service
  -> func_03001ba0  (_user_irq_handler)
    -> func_0801f680  (sub-handler de VBlank, la logica de juego)
      -> func_080117e4
        -> func_08011ae8   <- aca esta el gate
          -> mem_write32(0x040000DC, 0x80000002)
             = DMA inmediata de 2 halfwords a 0x05000008
               (intercambia las entradas de paleta 4 y 5)
```

### El gate

`func_08011ae8` arranca con, en efecto, `r2 = [r6]; r0 = 2 & r2;
cmp r0,#0; beq <final>`. O sea: **si el bit 1 del byte apuntado por
`r6` esta en cero, se saltea toda la funcion** y no hay DMA de paleta.

### La divergencia, en una linea

**`r6` llega corrupto.** Comparado contra hardware real en el menu:

| `r6` a la entrada de `08011ae8` | real | nuestro |
|---|---|---|
| `0x03002244` (el correcto) | siempre | **17 de 515** |
| `0x0000fbb0` | nunca | 292 |
| `0x00000000` | nunca | 200 |
| `0xe5802000`, `0xe3811902` | nunca | 1 c/u |

Los dos ultimos son **palabras de instruccion ARM usadas como puntero**
(`0xe3811902` es literalmente el primer word de `FUN_03000024`), firma
inequivoca de corrupcion de registro.

### Lo que esto NO es

- **No es un problema de flujo de control.** Los conteos de llamadas
  calzan con hardware real: `f680` 1271 vs 1249, `117e4` 1271 vs 1278,
  `08011ae8` 527 vs 515. Se llama a las mismas funciones la misma
  cantidad de veces; lo que esta mal es el REGISTRO.
- **No es que alguien de la cadena deba setear `r6` y no lo haga.**
  Verificado: `func_03001ba0`, `func_0801f680` y `func_080117e4` tienen
  CERO escrituras a `cpu->r6` en su C generado. `r6` se **hereda del
  codigo interrumpido** a traves de toda la cadena de IRQ, tanto en
  hardware real como en nuestro runtime.

### La pista mas fuerte para seguir

El valor correcto `0x03002244` aparece como literal en la ROM en
exactamente 5 lugares, **todos en la region `0x08045xxx`** — que es
justo el codigo del menu. O sea: el codigo del menu carga
`r6 = 0x03002244`, y en hardware real ese valor **sigue vivo en `r6`
cuando entra el IRQ de VBlank**, porque el juego esta idle en su loop de
espera con ese registro cargado.

En nuestro runtime el IRQ interrumpe al juego en otro punto, con otro
`r6`. Dicho de otra forma: **en hardware real la IRQ de VBlank encuentra
al juego siempre en el mismo lugar (el `VBlankIntrWait`); en el nuestro,
no.** Eso conecta con la brecha de timing ya conocida y con que
`scheduler_tick()` puede servir IRQs desde cualquier punto del codigo
lifteado, no solo desde el punto real de espera.

**Proximo paso sugerido:** medir desde donde se sirve cada IRQ de VBlank
en nuestro runtime (cuantas vienen del `swi 0x05` real del juego vs
cuantas las dispara `scheduler_tick()` desde codigo arbitrario) y
comparar `r6` en cada caso. Si las que vienen del `swi` tienen el `r6`
correcto, la correccion es asegurar que la IRQ de VBlank solo se sirva
en el punto de espera real.

## 2026-11-25 (continuación 5) — El menú principal "se queda pegado": síntoma medido y causa localizada (sin resolver)

El usuario reporto que `sims_play.exe` llega al menu principal y ahi
"se queda pegado, no crashea ni se cierra". Investigado; **no esta
resuelto**, pero queda acotado con precision.

### El sintoma es real y esta medido

- **Nuestro runtime:** la pantalla del menu es byte-identica durante 800
  frames seguidos (muestreada cada 10, frames 990-1790). Congelada.
- **Hardware real** (BizHawk, mismo input): la pantalla cambia en CADA
  muestra de ese mismo rango. Animada.
- No es un cuelgue: la logica del juego SIGUE corriendo. EWRAM e IWRAM
  cambian en las 80 muestras, y `test_boot` completa 1800 frames con
  1674 `VBlankIntrWait`.

### Que se anima, exactamente

Diffeando dos frames reales consecutivos: **129 pixeles** en
`x=93..144, y=91..100` alternando entre `#ceb500` y `#ffff00` — el texto
del item seleccionado parpadeando.

No es ciclado de un color: el juego **intercambia las entradas de paleta
4 y 5** (`0x05000008`/`0x0500000a`) cada ~10 frames, medido en hardware
real con `iwram_range_watch.lua` apuntado a PALRAM:

```
frame 1000:  ... d902 ff03 ...    indice4=0x02d9  indice5=0x03ff
frame 1010:  ... ff03 d902 ...    invertidos
```

### Descartado por medicion (no repetir)

- **Alpha blending**: nuestro runtime no emite el aviso de "BLDCNT pide
  alpha" que se agrego justamente para esto, y el `BLDCNT` real en el
  menu es `0x00ff` = efecto 3 (brightness decrease), que SI
  implementamos.
- **OAM**: el OAM real cambia 8 veces en total y **ninguna despues del
  frame 1000** — tambien esta estatico ahi.
- **VRAM**: nuestra VRAM no cambia, pero tampoco es la fuente.
- **BLDY**: afectaria toda la pantalla, no 129 pixeles.
- **Motor de DMA apagado**: no, hay 1 transferencia DMA a memoria de
  video por frame, de forma sostenida.
- **Paleta sin los colores**: no, los dos amarillos (`0x03ff` y
  `0x02d9`) estan presentes en nuestra PALRAM.

### Causa localizada

La animacion la hace una **DMA inmediata hacia PALRAM**, disparada por
el juego escribiendo `DMAxCNT_H` (backtrace: `dma_notify_cnt_write` →
`run_transfer` → `mem_write16` a `0x0500000a`).

**Nuestro runtime ejecuta 128 de esas escrituras y despues deja de
hacerlas: 77 hasta el frame 900, 128 hasta el 1000, y CERO entre el 1000
y el 1300.** O sea el juego deja de pedir la DMA de paleta justo cuando
el menu se asienta.

### Proximo paso

Encontrar por que el juego deja de disparar esa DMA. La logica general
sigue corriendo, asi que es una rama concreta la que se apaga: hay que
identificar la funcion que arma esa transferencia (poner un breakpoint
en `dma_notify_cnt_write` filtrando por destino en `0x05xxxxxx` y sacar
el backtrace de las ULTIMAS llamadas, antes del frame 1000) y ver que
condicion deja de cumplirse.

### Tecnica reutilizable anotada

`tools/trace/iwram_range_watch.lua` no sirve solo para IWRAM: usa el
System Bus, asi que funciona sobre cualquier rango. En esta
investigacion se uso sobre OAM (`0x07000000`) y PALRAM (`0x05000000`)
para contestar "¿esta region cambia en hardware real?" sin escribir
ninguna herramienta nueva.

## 2026-11-25 (continuación 4) — Frame 191 RESUELTO, el camino español llega a la pantalla de título, y el bug de color del logo de EA cerrado

Tres resultados en una sola sesión de bisección. **El camino español
completa los 900 frames, pasa el logo de EA y llega a la pantalla de
título ("Premi START") — el punto más lejano al que llegó este
proyecto.**

### 1. La fuga de 4 bytes: `func_030004b4` estaba partida en dos

Bisecando `cpu->sp` con un watchpoint de gdb dentro de
`func_08049f64`, la fuga apareció enseguida: no era de esa función sino
de un callee suyo.

```
func_08049f64  linea 125: sp = 3007d78   <- fin del prologo
func_0804c444  linea  22: sp = 3007d74   (-4)
func_030004b4  linea  14: sp = 3007d70   (-4)   <- pushea
func_0804c444  linea 341: sp = 3007d74   (+4)   <- vuelve a d74, no a d78
```

`func_030004b4` empieza con `str lr,[sp,#-4]!` (push lr) pero estaba
declarada de **12 bytes**, cortando justo antes del resto de su propio
cuerpo — el resto vivía en Ghidra como una función separada,
`FUN_030004c0`. Así, el C generado hacía el push y se caía del final sin
popear: **4 bytes perdidos por llamada**.

Corregido: borrada `FUN_030004c0`, re-sembrada `030004b4` como ARM con
el rango real. Ghidra calcula **184 bytes** (12 → 184). El C generado
pasó de ~40 a 495 líneas y ahora incluye el `pop`/retorno.

Esto cierra la cadena de la entrada anterior: sin la fuga, el epílogo de
`func_08049f64` restaura `r11` del slot correcto, `func_03001080`
recupera su frame pointer, el mixer recibe `r2 = 0x114` y nunca más se
llama a `func_03000afc` con `r1 = 0`.

### 2. Cuatro funciones más descubiertas sobre la marcha

Con el cuelgue resuelto el boot avanzó y pidió, una por una,
`0x0804adc8`, `0x03000434`, `0x0801fce4`, `0x08045994`, `0x08045b70`.
Resueltas con el flujo ya existente. **`0x03000434` necesitó
intervención manual:** `discover_and_lift.py` la sembró con 4 bytes (una
función ARM de 4 bytes sin retorno es el mismo bug de siempre); se
re-sembró con rango y Ghidra calculó 120.

**Bug real corregido en `tools/lifter/auto_discover_loop.py`:** su
`rebuild()` construía solo `--target test_boot`, pero después corría
`ctest` completo — y `test_dispatch_table`, cuyo ejecutable quedaba
viejo respecto del `dispatch_table.c` recién regenerado, fallaba por
desactualizado. El loop se detenía SIEMPRE en la primera iteración con
un falso "regresión real". Ahora construye todo.

### 3. El bug de color del logo de EA: causa raíz y fix

Con el logo por fin alcanzable, se comparó contra hardware real
(BizHawk, cartucho limpio, mismo input). Diferencia: **1153 píxeles
`#000000` donde el real pone `#ffffff`** — exactamente el parche negro
que el usuario reportó contra su GBA física.

Causa raíz: la paleta de esa pantalla tiene **una entrada con valor
`0xFFFF`** (índice 46). En BGR555 el bit15 no se usa, así que para el
hardware eso es blanco puro — pero `0xFFFF` es EXACTAMENTE nuestro
`BG_PIXEL_TRANSPARENT`. El renderizador lo tomaba por "no dibujar" y
dejaba ver el backdrop negro.

Corregido enmascarando toda lectura de paleta a 15 bits (`BGR555_MASK`,
nuevo en `bg_render.h`), que es lo que hace el hardware: `bg_render.c`
(4bpp y 8bpp), `obj_render.c` (4bpp y 8bpp) y el backdrop del
compositor.

**Resultado: el logo de EA coincide EXACTO con hardware real en BGR555.**
El residuo de 2707 píxeles son todos de ±1 en un solo canal, y son el
defecto ya documentado de la conversión 5→8 bits del volcado de
diagnóstico (nosotros replicamos bits, BizHawk hace `v*255/31`) — en
BGR555 son el mismo color.

**Nota sobre el test:** `test_compositor` esperaba que el bit15 de una
entrada de paleta se propagara al framebuffer. Esa expectativa estaba
MAL contra hardware real, así que se corrigieron 6 valores esperados.
No es ajustar un test para que pase: la escritura de paleta se dejó
igual (con bit15) a propósito, para que el test siga ejercitando el
enmascarado, y se agregó una aserción nueva con el caso real
(paleta `0xFFFF` → blanco `0x7FFF`, no transparente).

### Verificación

**137/137 tests.** Los tres caminos (sin input, `to_main_menu`,
`to_espanol`) completan 900 frames sin abortar. Determinismo verificado
(dos corridas byte-idénticas). Confirmado visualmente volcando el
framebuffer: frame 450 = logo de EA correcto, frame 880 = pantalla de
título.

**Precisión sobre el alcance:** esto es el arnés determinista
(`test_boot`) llegando a la pantalla de título, verificado por
screenshot del framebuffer. NO es "el juego es jugable" — eso requiere
que el usuario lo confirme con teclado físico, y la memoria del proyecto
tiene una advertencia explícita sobre no repetir esa afirmación sin esa
confirmación.

## 2026-11-25 (continuación 3) — Frame 191: cadena causal completa, reducida a una fuga de 4 bytes de pila

Continuación de la investigación del cuelgue. **La causa está acotada a
una sola frase** y verificada punta a punta, aunque el instante exacto
de la fuga queda sin localizar.

### Cadena causal completa (cada eslabón medido)

1. `func_08049f64` (THUMB, ROM) **entra con `sp = 0x03007da8` y retorna
   con `sp = 0x03007da4`: pierde 4 bytes de pila.**
2. Esa función usa `r8`-`r11` como registros de scratch, y por eso los
   guarda con el idiom estándar de Thumb (que no puede hacer `push {r11}`
   directo):
   ```
   prólogo                     epílogo
   push {r4,r5,r6,r7,lr}       add  sp, #12
   mov  r7, r11                pop  {r3,r4,r5,r6}
   mov  r6, r10                mov  r8, r3
   mov  r5, r9                 mov  r9, r4
   mov  r4, r8                 mov  r10, r5
   push {r4,r5,r6,r7}          mov  r11, r6
                               pop  {r4,r5,r6,r7}
                               pop  {r0}  /  bx r0
   ```
3. Con la pila corrida 4 bytes, ese `pop {r3,r4,r5,r6}` lee los slots
   equivocados: `r11` se restaura desde el slot del `r10` guardado (que
   vale 0) en vez del suyo. **Verificado: el prólogo guardó
   `r11 = 0x03007dd0` en `0x03007d90`, la memoria ahí sigue intacta, y
   aun así el epílogo restaura `r11 = 0`.**
4. El llamador `func_03001080` usa `r11` como frame pointer. Con
   `r11 = 0`, sus `ldr r0,[r11,#-0x1c]` / `ldr r1,[r11,#-0x20]` leen de
   `0xFFFFFFE4`/`0xFFFFFFE0` y devuelven 0.
5. Llama al mixer con `r0 = r1 = r2 = 0`.
6. El mixer llama a `func_03000afc` (limpieza de buffer) con `r1 = 0`.
   Esa rutina es un do-while sin guarda de cero, así que da 2^32
   iteraciones. El cuelgue.

El `add sp, #12` del epílogo se traduce correctamente
(`cpu->sp = cpu->sp + 0xc`), así que la fuga está en otro punto del
cuerpo de 1046 bytes, en el camino que realmente se toma.

### Próximo paso

Bisecar `sp` dentro de `func_08049f64` para encontrar el bloque que
pierde los 4 bytes. Es acotado: la función tiene un solo `return`, y
basta instrumentar `cpu->sp` por bloque básico hasta ver el salto.

### Dos errores de medición propios, corregidos (lección de método)

Vale anotarlos porque los dos casi producen una conclusión falsa:

1. **"El lifter descarta las 4 instrucciones `mov rN, r8..r11` del
   epílogo".** Falso. Grepear el C generado por la dirección
   (`0x0804a2a8`) no las encuentra porque **un copy registro-a-registro
   no emite ningún token con su dirección** — no genera variable
   `u_<addr>_...` ni llamada a `cycle_rom_prefetch_credit`. Las cuatro
   están. Ghidra además confirma que las tiene desensambladas y dentro
   del cuerpo de la función. **Para verificar si una instrucción se
   lifteó, hay que mirar el patrón de código generado, no grepear la
   dirección.**
2. **"`func_080497f8` se llama una sola vez".** Falso, se llama las 164.
   El `finish` dentro de un bloque `commands` de gdb rompe el conteo
   (nunca llega a imprimir la línea de salida). Usar solo
   `printf` + `continue` dentro de `commands`.

## 2026-11-25 (continuación 2) — Auditoría de `symbols/functions.csv`: resultado negativo valioso, y una corrección de premisa importante

Tras encontrar que "voz 8" era UN flag de modo mal puesto, se auditaron
las 458 entradas buscando más casos de la misma clase. Herramienta
nueva y reproducible: `tools/analysis/audit_symbols.py`.

### Corrección de premisa (lo más importante de esta entrada)

**El lifter NO lee `symbols/functions.csv` para decidir modo ni tamaño.**
Usa el cuerpo y el contexto `TMode` guardados en el proyecto de Ghidra.
Verificado con dos casos concretos:

- `func_03000024` está declarada **THUMB** en el CSV y aun así se lifteó
  como **ARM** — correctamente (`r1 | 0x8000`, `mem_write16`, que es la
  lectura ARM de esos bytes).
- `func_08000d94` tiene un `size_bytes` (146) que corta su epílogo, y
  aun así el C generado **sí** incluye el `pop {r0}` y el `bx r0`.

Consecuencia: auditar el CSV detecta desprolijidad de contabilidad, no
bugs del lifter. Para auditar lo que el lifter realmente ve hay que
correr la auditoría sobre el export de Ghidra (`--csv`). El modo del CSV
solo importa de verdad al SEMBRAR una función nueva.

Esto también precisa qué arregló realmente el fix de "voz 8": el cambio
en el CSV fue contabilidad; **lo que arregló el bug fue re-sembrar en
Ghidra con `ReseedFunctionAt.java`**, que limpió el listado y volvió a
desensamblar en ARM.

### Resultados

**Cero errores de modo**, ni en el CSV curado ni en el export de Ghidra.
El caso de `030009b0` era único. Es un resultado negativo, pero cierra
una línea entera de sospecha.

**Dos solapamientos, ambos legítimos:** `03000024` dentro de
`03000004`, y `03001c1c` dentro de `_user_irq_handler`. Son puntos de
entrada SECUNDARIOS al cuerpo de otra función, un patrón real de este
código (el segundo está confirmado desde hace sesiones). La herramienta
los reporta como ALTA con la advertencia de no corregirlos a ciegas.

**~105 funciones con `size_bytes` que corta el epílogo.** Al principio
pareció un problema sistémico grave — es la misma forma que los bugs ya
corregidos a mano de `0801f680` (342→454) y `_user_irq_handler`
(318→296). **No lo es**, por la corrección de premisa de arriba: el
lifter ignora ese campo. Queda como deuda cosmética. El único consumidor
real de `size_bytes` es el chequeo de seguridad de
`discover_and_lift.py` al agregar funciones nuevas, que queda degradado
por estos valores viejos.

### Limpieza aplicada al proyecto de Ghidra

Se borraron 5 artefactos `tmp_*` de sondeos de sesiones anteriores
(`tmp_reset_zone` 03000430, `tmp_real_check` 030004da, `tmp_slot0`
03000728, `tmp_irq_tail2` 03001ca0, `tmp_irq_tail` 03001ec8). Ninguno
estaba en el CSV curado. **No son inocuos:** hoy mismo `tmp_slot0d` en
`0x03000aae` — un THUMB de 4 bytes clavado dentro de una palabra ARM —
hizo que Ghidra midiera `030009b0` en 252 en vez de 260. Es el riesgo
que la memoria del proyecto ya advertía sobre re-sembrar para sondear.
Tras la limpieza desaparece el único hallazgo ALTA de modo del export.

**Hallazgo lateral sin perseguir:** `tmp_slot0` estaba en `0x03000728`,
que tiene un prólogo ARM real (`e92d4ff0`) y cae en un hueco de 152
bytes sin reclamar entre `030006a4` y `030007c0` — probablemente haya
ahí una función real nunca catalogada.

137/137 tests, 0 regresiones (no se re-lifteó nada: la limpieza de
Ghidra no cambia el C generado hasta que alguien re-liftee).

## 2026-11-25 (continuación) — El cuelgue del frame 191: acotado con precisión, sin resolver

Investigación del bug que destapó el fix de "voz 8". **No está resuelto.**
Se documenta con este nivel de detalle para que la próxima sesión no
repita las mediciones ni las dos hipótesis ya descartadas.

### Lo que está establecido (medido, no supuesto)

**1. La causa inmediata NO es la que parecía.** El primer backtrace
mostró `func_03000afc` escribiendo a `r0 = 0x1929559C`, fuera del mapa
del GBA, y era tentador concluir "puntero basura". **Es al revés:** en
las 162 llamadas `r0 = 0x0300115c`, correcto e idéntico al real. Lo que
falla es **`r1 = 0`** en la última llamada (debería ser `0x114`). El
`0x1929559C` es `r0` DESPUÉS de millones de iteraciones, no su valor de
entrada.

**2. Por qué eso cuelga.** El código real de `func_03000afc` es un
do-while sin guarda de cero:
```
03000b18: e1a01121  mov  r1, r1, lsr #2   <- MOV sin S: no testea cero
03000b1c: e8a0003c  stmia r0!, {r2-r5}
03000b20: e2511001  subs r1, r1, #1
03000b24: 1afffffc  bne  03000b1c
```
Con `r1 = 0` el `subs` da `0xFFFFFFFF` y el loop corre 2^32 veces.
**Hardware real haría exactamente lo mismo** — o sea el bug no está acá,
está en quien pasa el 0. Efecto colateral importante: mientras gira,
`stmia r0!` va escribiendo ceros por toda IWRAM, así que cualquier
estado que se observe DESPUÉS del cuelgue ya está corrompido por el
propio cuelgue.

**3. De dónde viene el 0.** Cadena medida con gdb:
`func_03001080` (secuenciador) → sitio de llamada 2 (`0x03001104`) →
mixer `func_03000c48` con `r0=0 r1=0 r2=0` → mixer llama a
`func_03000afc` con `r1=0`. Las otras 161 llamadas al mixer tienen
`r2=0x114`. Los argumentos salen de dos locales de pila
(`[r11-0x1c]`, `[r11-0x20]`) que son **parámetros de salida** llenados
por la función de ROM `func_080497f8`.

**4. Verificado correcto, no hace falta volver a mirar:**
- Límite de `func_03001080`: 204 bytes es correcto (el literal pool
  arranca justo en `0x0300114c`).
- `func_080497f8` se llama las 164 veces, una por cada entrada al
  secuenciador.
- Los globales que gobiernan el buffer están **sanos**:
  `[0x020008a0]` rota `0 → 0x114 → 0x228 → 0x33c` exactamente como el
  hardware real, y el gate `[0x020008ac]` vale 1.
- Entrada al secuenciador: nuestro `r0=0` coincide con el real
  (`r0=0, r1=0, r2=1`).
- El sitio de llamada 2 **es un camino legítimo**: hardware real lo
  ejecuta 208 veces en 400 frames (contra 160 del sitio 1).

### Hipótesis DESCARTADAS por medición (no repetir)

- *"`func_03000afc` recibe un puntero basura"*: falso, ver punto 1.
- *"`[0x02001638]` (el puntero a función que elige entre los dos sitios
  de llamada y alimenta un `bx r12`) vale 0 en nuestro runtime y ahí
  está el bug"*: **falso**. Se midió en hardware real con
  `iwram_range_watch.lua` y **también vale 0** en los frames muestreados.
  Era la hipótesis más prometedora y no se sostuvo. Nota metodológica:
  ese watch muestrea cada 10 frames en VBlank, así que un valor
  transitorio dentro del frame no se ve — por eso ambos pueden mostrar 0
  y aun así tomar el sitio 2.
- *"Es un desbalance de pila de la `func_030009b0` recién corregida"*:
  falso, el delta de `sp` a través de esa función es 0, y sus registros
  de entrada coinciden exacto con el hardware real.

### Próximo paso concreto

Medir `[0x02001638]` y las dos locales **en el instante de la llamada
mala**, no en el borde de frame, y compararlo contra hardware real en el
mismo instante (hace falta un hook de ejecución, no un watch periódico —
`tools/trace/shared_tail_probe.lua` con `STP_ADDRS` sirve). Sigue
abierta la pregunta de por qué nuestras dos locales valen 0 cuando
deberían valer `[0x020008a0] + 0x02000000` y `[0x020008a0] + 0x02000450`
(nunca 0, porque esas bases no son cero).

Valores de referencia de hardware real ya medidos, para comparar:
`func_03000afc`: `r0=0x0300115C`, `r1=0x114`, una vez por frame.
Mixer: `r0/r1` = el par rotativo (`02000000/02000450`,
`02000114/02000564`, `02000228/02000678`, `0200033c/0200078c`),
`r2=0x114`.

## 2026-11-23 — Efectos de color del PPU (BLDCNT/BLDY): causa raíz del bug de color reportado, encontrada y corregida

**Contexto.** El usuario reportó (2026-10-30) errores de color en la
pantalla de selección de idioma y en el logo de EA, confirmados contra
una GBA física. Quedaron sin investigar al cerrar el proyecto. Al
retomar, una revisión de prior art encontró un PR de un proyecto hermano
de recomp de GBA que arreglaba exactamente un trío de carencias de PPU
("el renderizado ocurría solo en VBlank para frames enteros, el orden de
fondos estaba mal, los efectos de blend estaban ausentes y los fondos
afines no estaban soportados"), lo que dio la hipótesis a verificar.

**Diagnóstico, antes de escribir código de render.** Nueva herramienta
`tools/trace/ppu_feature_probe.lua`: engancha las ESCRITURAS a los 28
registros de PPU relevantes (no solo los lee — los parámetros afines,
las ventanas, MOSAIC y BLDY son write-only en hardware real, así que
leerlos de vuelta no es confiable) y registra en qué scanline ocurre cada
una. Corrido 600 frames en BizHawk con cartucho limpio (se apartó un
`.SaveRAM` del 2026-10-30, ver la lección ya documentada). Resultado:

- **Cero uso de ventanas. Cero uso de mosaico. Modo de video siempre 0**
  — o sea los fondos afines NUNCA se usan en este tramo. Las tres
  carencias que parecían candidatas quedan descartadas por medición.
- **`BLDCNT = 0x00bf` constante desde el frame 0**: efecto 2 (Brightness
  Increase) con las 6 capas + backdrop como primer target.
- **`BLDY` rampa de 16 a 0 entre los frames 30 y 46**, escrito en la
  línea 168 (VBlank), un paso cada 2 frames: un fundido de entrada desde
  blanco.
- Las escrituras ocurren en VBlank, no por scanline — así que para ESTE
  caso no hace falta renderizar por scanline.

**Verificación cuantitativa antes de implementar.** Se aplicó la fórmula
de GBATEK (`I = I + (31-I)*EVY/16`, en el espacio de 5 bits) a nuestro
framebuffer del frame 40 y se comparó contra el real, probando los 17
valores posibles de EVY: **EVY=6 salta a 86,07% de píxeles coincidentes
exactos, contra 1,41% para todos los demás** — un pico único, sin
ambigüedad. El 13,9% restante resultó ser pares de color intercambiados
de forma simétrica con conteos casi idénticos (p.ej. `#8c5a84→#ad5aa5`
206px y `#ad5aa5→#8c5a84` 206px), firma de contenido DESPLAZADO, no mal
coloreado.

**Decisión / implementación.** Módulo nuevo `src/runtime/blend.{h,c}`
con Brightness Increase/Decrease, más un buffer de identidad de capa por
píxel en el compositor (`g_layer`) para respetar la máscara de primer
target de BLDCNT. `obj_render_sprite_ex()` (nueva, con
`obj_render_sprite()` como wrapper fino) permite anotar qué píxeles
escribió un sprite sin tocar la interfaz que ya testeaba
`test_obj_render`.

**Deferido explícitamente (no "olvidado"):** alpha blending (BLDCNT
efecto 1). Requiere conservar el color de la capa que quedó DEBAJO de
cada píxel, que el compositor descarta al componer — es un cambio de
estructura, no una fórmula más. Este juego no lo usa nunca, así que no
hay forma de verificarlo contra hardware real todavía. Si aparece, se
avisa UNA vez por stderr y el frame queda sin efecto, en vez de
renderizar algo incorrecto en silencio.

**Resultado medido.** Alineando la fase de frame, **nuestro frame 38
calza con el frame 40 real: de 98,6% de píxeles distintos a 12,1%**
(todos los demás frames del barrido 30–50 siguen en 98,6%, o sea el
calce es específico, no casual). El 12,1% residual es (a) fase de
animación de las banderas que se deslizan y (b) ver el hallazgo menor
abajo. **137/137 tests** (136 + `test_blend` nuevo), 0 regresiones.

**Subproducto: medición limpia e independiente del desfase.** Que
nuestro frame 38 calce con el real 40 mide el desfase acumulado en
**exactamente 2 frames de adelanto** en la pantalla de selección de
idioma — coincide con el ~2 ya documentado por otra vía, y ahora es
reproducible con una sola corrida sin instrumentar nada.

**Hallazgo menor, NO corregido a propósito.** El residuo incluye 243
píxeles con `#848cc6 → #848cc5`, delta de 1 en un solo canal. No es
render: ambos son el mismo color en BGR555 (16,17,24). `dump_screen()`
en `tests/runtime/test_boot.c` expande 5→8 bits con replicación de bits
(`(v<<3)|(v>>2)` → 198) mientras que BizHawk usa `v*255/31` → 197. El
comentario de esa función afirma que coincide con `png_decode.py`, y
**esa afirmación es falsa para algunos valores**: implica que los hashes
de pantalla de `compare_boot_trace.py` no pueden calzar jamás, ni con un
renderizador perfecto. Se deja anotado en vez de tocarlo en este commit
porque cambiar la conversión cambia TODOS los hashes de pantalla y es un
problema del arnés de comparación, no del renderizador.

## 2026-10-18 — Leyendo p-code: `0 - X` (negación aritmética) no es `~X` (NOT bitwise)

**No es una decisión de arquitectura, es una lección de lectura de
p-code que vale la pena registrar porque causó un test funcional
genuinamente incorrecto** (`tests/runtime/test_func_08027cac.c`, primera
versión) — el lifter/codegen estaban bien, el error fue al derivar a
mano el valor esperado.

**El problema:** el ensamblador ARM/Thumb original usa instrucciones
tipo `rsb`/`neg` (resta inversa: `r1 = 0 - r1`) para después hacer un
`AND` y lograr el efecto de "limpiar ciertos bits" — el p-code lo
traduce literalmente como `INT_SUB` con `0` de primer operando, seguido
de `INT_AND`. Es tentador leer "limpia los bits de `0x11`" y asumir que
el mask final es `~0x11` (NOT bitwise), pero **no es lo mismo**:

- `~0x11` = `0xFFFFFFEE` → limpia los bits `0x10` Y `0x01`.
- `0 - 0x11` = `0xFFFFFFEF` → limpia **solo** el bit `0x10` (el bit `0x01`
  de `0xFFFFFFEF` sigue en `1`, porque la negación de dos complementos
  de un valor con el bit 0 puesto siempre termina en `1` en el bit 0).

Para literales con un solo bit puesto (ej. `0x10`, `0x800`) da exactamente
el mismo resultado que el NOT bitwise — por eso el error no se notó en
`FUN_08025c0c` (main), donde las máscaras (`0xFFFFF7FF`, etc.) ya venían
como constantes directas del literal pool, no como `0 - X`. Se notó
recién en `FUN_08027cac`, que sí usa el patrón `0 - 0x11` y `0 - 0x81`
(dos bits puestos cada uno: `0x11`=0x10+0x01, `0x81`=0x80+0x01).

**Cómo se encontró:** el test falló con un valor obtenido distinto del
esperado. Antes de "corregir" nada, se agregaron `printf` temporales
dentro de `generated/func_08027cac.c` (nunca se commitea, se revirtieron
después de confirmar la causa) para ver el valor intermedio justo
después de cada escritura a memoria — confirmó que el código generado
hacía exactamente lo que el p-code decía, y que el error estaba en mi
cálculo manual del valor esperado.

**Regla práctica para seguir leyendo p-code de este proyecto:** un
literal chico seguido de `INT_SUB` con `0` como primer operando y
`INT_AND` después casi siempre es este patrón de "limpiar bits vía
negación aritmética", no un `AND NOT` bitwise directo — si el literal
tiene más de un bit puesto, hay que calcular `0 - X` explícitamente, no
asumir `~X`.

## 2026-10-18 — Probar una función que nunca retorna: stubs de llamadas directas + salida de arnés con setjmp/longjmp

**Decisión:** para probar `FUN_08025c0c` (la dirección real de `main`,
alcanzada al final del arranque — ver `docs/HARDWARE.md`), se usaron dos
técnicas nuevas:

1. **Dobles de prueba para las funciones que una función grande llama
   DIRECTO** (`tests/runtime/main_subsystem_stubs.c`): `main` llama a 31
   funciones por `CALL` directo (no `dispatch_call`, Ghidra resolvió
   todas las direcciones estáticamente). Entenderlas o probarlas una por
   una antes de poder probar `main` violaría el principio de tareas
   chicas al revés (bloquear una tarea chica con 31 tareas no planeadas).
   En vez de eso, cada una se reemplaza por un stub que solo registra que
   lo llamaron (y, para las 3 que reciben un argumento relevante, lo
   captura) — esto aísla la lógica PROPIA de `main` (orden de
   inicialización, los valores que lee/escribe de su propio literal pool,
   la aritmética de su bucle) sin necesitar significado real de los 31
   subsistemas. Se agregó la opción `EXTRA_SOURCES` a
   `add_lifted_function_test()` en `CMakeLists.txt` para poder linkear
   estos stubs (no vienen de `generated/`) junto al resto.
2. **Salida de arnés de prueba con `setjmp`/`longjmp` para bucles
   infinitos genuinos:** `main` nunca retorna (correcto: así es el
   hardware real, el loop principal de un juego de GBA jamás vuelve a la
   BIOS). El test no puede simplemente llamarlo y esperar que vuelva. El
   stub de `FUN_0804c8ec` (llamado sin condición en cada vuelta del
   bucle) hace `longjmp` de vuelta al test después de un número fijo de
   vueltas. Esto NO es "hacer trampa para que el test pase" (CLAUDE.md
   principio 2): no cambia nada del código generado ni de la lógica bajo
   prueba, solo le da al arnés de prueba una forma de recuperar el
   control después de verificar un número de vueltas elegido a propósito
   para que el camino sea 100% determinista (ver el escenario
   `target=10, current=0, tope=2` en `docs/HARDWARE.md`, derivado
   leyendo el p-code generado, no ajustado a posteriori para que
   calzara).

**Motivo:** permite escribir un test funcional real de una función con
bucle infinito genuino sin (a) tener que entender/probar primero todo lo
que llama, ni (b) renunciar a probarla porque "nunca retorna".

**Alternativas descartadas:**
- *Esperar a entender y probar los 31 subsistemas antes de tocar
  `main`*: invierte el orden natural (CLAUDE.md pide partir por las
  funciones más simples y subir en complejidad, pero `main` ya estaba
  lifteada por el mass-lift y bloquearla detrás de 31 tareas no
  planeadas no es "una tarea chica a la vez").
- *Linkear las implementaciones reales de los 31 subsistemas*: todas
  compilan (`symbols/lift_status.csv` las marca `ok`), pero no hay forma
  de saber de antemano que ninguna haga algo que cuelgue el test (ej. un
  acceso a una región de memoria no soportada por `mem_test_double.c`, o
  su propio bucle/salto indirecto sin resolver) — habría introducido 31
  variables no controladas en un test que solo quiere verificar la lógica
  de `main`.
- *No probar `main` todavía*: descartado porque ya estaba lifteada y es
  el siguiente paso natural tras cerrar el arranque completo; el test
  deja documentado, con evidencia, exactamente qué tan lejos llega la
  verificación (orden de inicialización + aritmética del bucle) y qué
  queda genuinamente sin investigar (el propósito de los 31 subsistemas,
  el contenido real de `FUN_08027cac`).

## 2026-10-18 — Sembrar manualmente una función alcanzada solo por salto indirecto resuelto

**Decisión:** `tools/analysis/ghidra_scripts/SeedFunctionAt.java` (script
genérico y reutilizable, no específico de una dirección) crea una función
en Ghidra en una dirección dada. Útil cuando Ghidra **ya desensambló**
esa dirección (porque algún analizador, típicamente `ARM Constant
Reference Analyzer`, siguió una referencia resuelta hasta ahí) pero
**nunca la promovió a función propia** — pasa con destinos de `BRANCHIND`
cuyo valor resulta estático (ej. `adr r0,X; bx r0`, donde Ghidra sabe el
valor de `X` en tiempo de análisis pero `Create Function` solo actúa
sobre destinos de `CALL`/`BL`, no de `BX`).

**Caso real que lo motivó:** `0x080000ec`, adonde salta `FUN_080000c0`
(el arranque, ya investigado) vía exactamente ese patrón. Sembrarla
reveló que es el tramo que copia las dos secciones de datos
inicializados de la ROM a IWRAM/EWRAM (vía `FUN_08000288`, ya lifteada) y
después salta a `main` — la razón concreta detrás de "código copiado a
IWRAM en runtime" que investigó la Fase 1. Ver el test funcional
`tests/runtime/test_func_080000ec.c`, que compara byte a byte contra la
ROM real las dos regiones copiadas (5552 bytes a IWRAM, 10232 bytes a
EWRAM) y confirma la dirección real de `main` (`0x08025C0C`).

**Cuidado técnico encontrado:** si la dirección ya tiene una instrucción
desensamblada, intentar volver a fijar el registro de contexto
(ARM/Thumb) ahí choca con `ContextChangeException: Context register
change conflicts with one or more instructions` — el contexto ya quedó
resuelto por el análisis anterior, no hay que tocarlo de nuevo. El script
solo toca el contexto cuando **no** hay ninguna instrucción ya presente.

**Dato de verificación, no de diseño:** `dispatch_call` recibe la
dirección de instrucción real, con el bit de Thumb ya limpiado por el
propio `bx` (ese bit solo selecciona el modo de decodificación, nunca
forma parte del valor de PC) — no el puntero crudo del literal pool con
el bit puesto. El primer intento de `test_func_080000ec.c` falló
exactamente por esto (esperaba `0x08025C0D` en vez de `0x08025C0C`): el
error estaba en la aserción del test, no en el código generado.

## 2026-10-18 — Doble de prueba de dispatch_call() que registra en vez de llamar/abortar

**Decisión:** `tests/runtime/dispatch_record_stub.c` implementa
`dispatch_call()` guardando el destino en una variable global
(`g_last_dispatch_target`, `g_dispatch_call_count`) en vez de llamarlo
(como `src/runtime/dispatch.c`, el real) o abortar (como
`tests/runtime/dispatch_stub.c`, el doble original). `CMakeLists.txt`
expone esto como la opción `RECORD_DISPATCH` de `add_lifted_function_test()`.

**Motivo:** se necesitaba probar `FUN_080000c0` (el arranque real de la
ROM, justo después del header) y `FUN_08000000` (la única instrucción en
`0x08000000`, el verdadero primer punto de entrada de toda la ROM — un
tail-call a `FUN_080000c0`). Ambas terminan haciendo un salto indirecto a
`0x080000ec`, que **no es una función catalogada** en
`symbols/functions.csv` (probablemente sigue como código sin límite
propio). Ni el dispatcher real (no la tiene registrada, abortaría) ni el
doble que aborta sirven para verificar "¿intentó saltar a la dirección
correcta?" sin necesitar que ese destino ya esté lifteado — de ahí el
doble que solo registra.

**Validado:** ambas funciones (`FUN_08000000` y `FUN_080000c0`) tienen
test funcional real, confirmando de punta a punta la secuencia exacta que
ejecuta el hardware real al arrancar: configura el stack de modo IRQ
(`0x03007FA0`), cambia a modo System (`0x03007E00`), instala el vector de
interrupción inicial en `0x03007FFC` (0x08000160 — la misma dirección que
investigamos en Fase 1 para el manejador de interrupciones real) y salta
a `0x080000ec` para continuar en Thumb. Primera vez que se verifica
explícitamente el resultado de un cambio de modo (`MSR`), no solo que
compile.

## 2026-10-18 — Lift masivo de las 389 funciones: 98% sin tocar nada más

**Decisión:** `tools/lifter/lift_all.py` corre Ghidra headless **una sola
vez** (`ExportAllPcode.java`, exporta el p-code de todas las funciones
conocidas a un solo archivo con marcadores `FUNCTION <dirección>`) y
después intenta traducir cada una en Python, sin volver a invocar Ghidra
por función — evita pagar el arranque de la JVM 389 veces.

**Resultado:** 383/389 funciones (98%) traducen a C sin tocar ningún
opcode de p-code nuevo, compilan limpio con GCC (`-fsyntax-only`, cero
errores) y **linkean juntas en un solo binario sin conflictos de símbolos
ni warnings**. Solo hizo falta agregar un opcode nuevo (`INT_MULT`,
multiplicación entera — ninguna de las 5 funciones anteriores la usaba;
se traduce directo a `*`, el truncamiento de C ya coincide con `MUL` de
ARM). El reporte completo, por función, queda en `symbols/lift_status.csv`
(se commitea: es metadata sobre la cobertura de la herramienta, no
contenido de la ROM — mismo criterio que `symbols/functions.csv`).

**Importante — esto NO reemplaza la verificación funcional.** "Compila sin
errores" solo confirma que el traductor reconoció la sintaxis; no prueba
que el comportamiento sea correcto. Las 5 funciones con test funcional
real (ver sesiones anteriores) siguen siendo las únicas verificadas de
punta a punta. El 98% es un termómetro de cobertura del traductor, no una
garantía de corrección — eso sigue necesitando tests por función a medida
que se van usando de verdad (Fase 4+).

**Las 6 funciones que fallan (`symbols/lift_status.csv`, status
`limites_mal_puestos`) NO se fuerzan con una traducción cuestionable.**
Son el clúster de "helpers de shift con entrada implícita" que ya se
había identificado en Fase 1 (`FUN_080003a0` y vecinas, más una copia
duplicada en IWRAM en `0x03003xxx`): varias "funciones" separadas por
Ghidra que en realidad son fragmentos de una sola rutina con múltiples
puntos de entrada por *fall-through*, donde una rama condicional
(`CBRANCH`) salta a una dirección que pertenece a OTRA "función". Esto no
es representable como `if (cond) return/llamar` en C, porque si la
condición es falsa la ejecución seguiría en la instrucción siguiente, que
tampoco es parte de la función actual. El CLAUDE.md es explícito sobre
este caso ("si una función parece mal delimitada... detenerse y corregir
`symbols/` antes de seguir") — así que `codegen.py` lanza
`MalformedFunctionBoundaryError` con un mensaje claro en vez de adivinar.
Corregir estos 6 límites a mano en `symbols/` (probablemente fusionándolos
en una sola función con múltiples puntos de entrada, o documentando el
entry point real) queda pendiente para cuando haga falta liftearlos de
verdad.

**Hallazgo adicional, manejado sin necesitar la excepción anterior:** un
`BRANCH` **incondicional** fuera de los límites de la función (ej.
`thunk_FUN_080000c0`, 4 bytes, literalmente `b 0x080000c0`) SÍ es
representable limpio: es un *tail-call* legítimo a otra función conocida,
se traduce igual que una llamada directa (`func_X(cpu); return;`) en vez
de un `goto` a un label que no existe.

## 2026-10-18 — Dispatcher real implementado y probado con un caso genuino

**Decisión:** `src/runtime/dispatch.c` reemplaza (para los tests que lo
necesitan) al doble de prueba que siempre abortaba. Implementación mínima
pero real: una tabla estática `{dirección, puntero a función}` armada a
mano con las funciones ya lifteadas que pueden ser destino de un salto
indirecto; si la dirección buscada está, llama a esa función; si no,
registra el log en stderr y aborta (el intérprete de respaldo que pide el
CLAUDE.md para direcciones no resueltas **todavía no existe** — es una
pieza mucho más grande, básicamente un intérprete ARM/Thumb completo, que
se construye más adelante en la Fase 3/4. Abortar en vez de seguir como si
nada es intencional: no hay forma honesta de "seguir ejecutando" sin saber
qué instrucción sigue).

**Motivo / validación:** se usó el manejador maestro de interrupciones del
GBA (`_user_irq_handler`, `0x03001BA0` — ya investigado a fondo en Fase 1,
ver `docs/HARDWARE.md`) como primer caso real de `BRANCHIND` genuino (no
el idiom de retorno). Ese handler hace `bx r0` después de armar
manualmente `lr` (`push {lr}; adr lr,<punto_de_retorno>; bx r0`) para
despachar a uno de sus 13 sub-handlers vía una tabla de punteros a
función. El p-code real confirma que esto es `BRANCHIND` (no `CALLIND`,
aunque `lr` se haya seteado a mano) — y como no es la última operación de
la función (sigue código de relleno/alineación después en el p-code, ver
abajo), el heurístico existente ya lo rutea correctamente al dispatcher
sin cambios.

Se armó un test funcional de punta a punta (`tests/runtime/
test_func_03001ba0.c`): IE/IF reales con el bit de VCount prendido, tabla
de interrupción apuntando al slot de VCount con la dirección real de
`func_0801fa28` (ya lifteada y probada antes), y se confirmó que
`dispatch_call()` efectivamente la encuentra y la llama — los efectos de
`func_0801fa28` (contador incrementado, flags escritos) se ven del lado
del test. **Primer test que ejercita el dispatcher real, no un doble de
prueba.**

**Hallazgo colateral importante (a tener en cuenta en Fase 4):** la tabla
de 13 punteros a sub-handlers no está directamente en `0x03001CE4` —
Ghidra la referencia ahí como un **literal pool de la propia función**
(`ldr r1,[0x3001ce4]` carga el valor guardado en esa dirección, que es el
*puntero* real a la tabla, ubicada en `0x03004290`). Esa dirección
(`0x03001CE4`) está en **IWRAM**, no en ROM. En hardware real, el valor ya
está ahí porque la función completa (código + su literal pool) se copió a
IWRAM como un solo bloque de bytes al arrancar. En el lifter actual, el
código generado hace un `mem_read32()` normal contra esa dirección en
tiempo de ejecución — así que **el test tuvo que escribir ese valor a
mano** en la memoria de prueba antes de llamar a la función, simulando lo
que el copy-to-IWRAM del arranque real ya habría dejado ahí. Los literales
que viven en ROM (ej. los que usa `func_0801fa28`) no tienen este
problema: la memoria de prueba ya sirve la ROM real.

Esto es una pregunta de arquitectura genuina para la Fase 4: el runtime va
a necesitar reproducir el efecto del copy-to-IWRAM del juego real (ya sea
copiando los bytes originales sin lifteear a la dirección correspondiente,
o — más prolijo — identificando en tiempo de lift qué direcciones de
memoria contienen literal pools de funciones copiadas a RAM y
pre-poblándolas como parte de la inicialización del runtime). No se
resuelve ahora; queda documentado para cuando se diseñe la inicialización
de memoria de la Fase 4.

**Alternativas descartadas para el dispatcher:**
- *Generar la tabla automáticamente desde `symbols/functions.csv` +
  `generated/*.c` existentes*: mejor a largo plazo, pero prematuro ahora
  — solo hay 5 funciones lifteadas de 389, armar infraestructura de
  generación automática todavía no tiene suficiente contenido real para
  justificarla. Se arma a mano mientras la cantidad de funciones lifteadas
  sea chica, y se automatiza cuando empiece a doler mantenerla a mano.

## 2026-10-18 — Heurística para BRANCHIND al final de función: `return` vs. dispatcher

**Decisión:** un `BRANCHIND` (salto indirecto: el destino es un registro, no
una dirección fija) se traduce a `return;` **solo si** es la última
operación de la última instrucción de la función **y** en algún punto
anterior de esa misma función se guardó `lr` en memoria (típicamente
`push {..., lr}` en el prólogo). Si cualquiera de las dos condiciones
falla, se traduce a `dispatch_call(cpu, <dirección>); return;` (el
dispatcher de saltos indirectos).

**Motivo:** en Thumb-1/ARMv4T no se puede hacer `pop {pc}` directo (eso
recién se puede desde ARMv5T), así que el compilador emite el idiom
`pop {rN}; bx rN` para retornar restaurando la dirección de retorno que se
había guardado al entrar. Ghidra representa esto como `BRANCHIND`, no como
`RETURN` — a diferencia del `bx lr` directo de una función ARM, que sí se
reconoce como `RETURN`. La primera versión de este heurístico solo
chequeaba "es la última operación de la función", y funcionó para
`FUN_0801fa28` (el handler de VCount: `push {r4,lr}` ... `pop {r4}; pop
{r0}; bx r0`) — pero falló al lifteear `FUN_0804ccf0`, una función de una
sola instrucción (`bx r0`, un trampolín genuino que salta a donde apunte
`r0`): como también es "la última operación", el heurístico original la
traducía como `return;`, que es **incorrecto** — nunca guardó `lr` en
ningún lado, así que no hay nada que "restaurar". Se encontró al construir
el test funcional de `FUN_0801fa28`, antes de que llegara a usarse mal en
una función real.

**Limitación conocida:** esto es un heurístico sintáctico, no un análisis
de flujo de datos real (no se prueba que el registro usado en el
`BRANCHIND` sea *específicamente* el que se cargó del slot de pila donde
se guardó `lr` — solo que la función guardó `lr` en algún lado). Cubre el
caso overwhelmingly común (el epílogo estándar del compilador), pero una
función rara que guarde `lr` por otro motivo y *también* tenga un
`BRANCHIND` final no relacionado podría generar un `return` cuando debería
ir al dispatcher. Si eso pasa, el test funcional de esa función debería
detectarlo (un `return` temprano/incorrecto cambia el resultado
observable) — no hay forma de que pase desapercibido silenciosamente.

## 2026-10-18 — Dereferencia implícita de literal pool (varnode RAM como operando)

**Decisión:** cuando un varnode de espacio `RAM` aparece como operando de
una operación de p-code que **no** es `CBRANCH`/`BRANCH`/`CALL` (o sea, no
es un destino de salto), se traduce como una lectura de memoria
(`mem_read{8,16,32}`), igual que `LOAD`.

**Motivo:** instrucciones como `ldr r4,[0x0801fa54]` (carga desde un
literal pool embebido en la ROM, dirección PC-relativa ya resuelta por
Ghidra) se representan en p-code como `COPY <reg> = RAM:<dirección>:
<tamaño>` directo, sin un `LOAD` explícito — a diferencia de un acceso a
una dirección *calculada* en tiempo de ejecución, que sí pasa por `LOAD`.
El desensamblado real confirma que es una dereferencia (los corchetes:
`[0x0801fa54]`, no `=0x0801fa54`). Como la dirección vive en ROM
(de solo lectura, nunca cambia en runtime), es seguro y correcto tratarlo
como una lectura de memoria normal a través del bus — consistente con el
principio de que el código generado siempre accede a memoria vía
`mem_read`/`mem_write` (`src/runtime/bus.h`), nunca con punteros crudos.

## 2026-10-17 — Arquitectura del lifter (Fase 3): P-code de Ghidra, no texto de ensamblador

**Decisión:** `tools/lifter/lift.py` traduce cada función a C a partir del
**P-code** de Ghidra (la representación intermedia que usa su propio
decompilador — `instruction.getPcode()`, exportado por
`tools/lifter/ghidra_scripts/ExportPcode.java`), no reparseando texto de
ensamblador ARM/Thumb.

**Motivo:** el P-code ya viene resuelto (modos de direccionamiento,
extensión de signo, exactamente qué instrucción afecta qué flags) y es
**uniforme entre ARM y Thumb** — el traductor no necesita dos tablas de
instrucciones separadas por ISA, una sola tabla de operaciones de P-code
alcanza para ambas. Reparsear texto de operandos (`"r0,[r3,#0x8]"`) es
frágil y ambiguo; P-code da varnodes estructurados (registro/constante/
temporal/dirección) sin necesidad de parsing heurístico.

Hallazgo clave al inspeccionar el P-code real: Ghidra modela **cada flag
de CPSR como su propio pseudo-registro** (`CY`, `ZR`, `NG`, `OV`, más
temporales `tmpCY`/`tmpZR`/`tmpNG`/`tmpOV` que el propio P-code usa antes
de confirmarlos) — así que el cómputo de flags **ya viene resuelto
instrucción por instrucción en el P-code mismo**. No hace falta
reimplementar la semántica de carry/overflow de cada instrucción ARM a
mano: alcanza con traducir cada operación de P-code (`INT_ADD`,
`INT_CARRY`, `INT_SBORROW`, etc.) a su expresión C equivalente una sola
vez, y encadenarlas en el mismo orden que generó Ghidra.

**Diseño resultante:**
- `src/runtime/cpu.h`: `CpuState` con un campo por cada registro base que
  expone el lenguaje `ARM:LE:32:v4t` de Ghidra (consultado con
  `tools/lifter/ghidra_scripts/ListRegisters.java`) — incluye los
  pseudo-registros de SLEIGH, no solo r0-r15. Mapeo directo: `REG:<nombre>`
  en el P-code exportado siempre es `cpu-><nombre>`, sin tabla de
  excepciones.
- `src/runtime/pcode_ops.h`: helpers solo para las operaciones que no
  tienen operador de C directo (`pcode_carry32`, `pcode_scarry32`,
  `pcode_sborrow32` — acarreo/overflow sin signo y con signo). El resto de
  las operaciones de P-code son expresiones de C directas.
- Varnodes `UNIQUE` (temporales de una sola instrucción en el P-code) se
  vuelven variables locales de C, declaradas en su primer uso, con nombre
  único por instrucción+offset para evitar colisiones.
- Control de flujo: cada dirección que sea destino de `CBRANCH`/`BRANCH`
  recibe un label de C (`L_<dirección>:`); las ramas se traducen a
  `goto`. Esto cubre tanto saltos reales (loops, if/else) como los saltos
  *intra-instrucción* que genera Ghidra para instrucciones ARM predicadas
  (ej. `strbne`) de forma uniforme, sin necesitar dos mecanismos distintos.
- Llamadas (`CALL`) a una dirección conocida en `symbols/functions.csv` se
  traducen a una llamada directa de C (`func_<dirección>(cpu);`). Saltos y
  llamadas indirectas (`CALLIND`, `BRANCHIND`, o un `CALL` a una dirección
  no catalogada) van a `dispatch_call()` — el dispatcher por dirección que
  pide el CLAUDE.md para "Saltos indirectos (bx, mov pc, tablas)"
  (`src/runtime/dispatch.h`; la implementación real que registra
  direcciones no resueltas y cae a un intérprete de respaldo queda para
  cuando haga falta un caso real, no antes).
- Si aparece una operación de P-code sin traducción todavía, el lifter
  **falla con un error claro** (`UnsupportedOpcodeError`) en vez de
  adivinar o generar algo silenciosamente incorrecto — la cobertura crece
  a medida que se liftean más funciones reales, nunca por anticipado.

**Validado end-to-end:** se lifteó `FUN_08000288` (la rutina tipo memcpy
que copia palabras de 32 bits, con loop, dos branches condicionales y
cómputo de flags completo) a `generated/func_08000288.c`, compila, y un
test funcional (`tests/runtime/test_func_08000288.c`) confirma que
reproduce el comportamiento real incluyendo el redondeo hacia arriba a
múltiplo de 4 que tiene el hardware original (fidelidad, no "corrección").
Los helpers de `pcode_ops.h` tienen sus propios tests unitarios con casos
borde conocidos (`tests/runtime/test_pcode_ops.c`).

**Alternativas descartadas:**
- *Reparsear el texto de ensamblador* (como hicimos para investigación en
  Fase 1 con `ExportDisassembly.java`): sirve para que un humano lea y
  entienda una función puntual, pero es la fuente equivocada para un
  traductor automático — ambiguo, requiere re-implementar reglas de
  codificación ARM/Thumb que Ghidra ya resolvió, y dos ISAs en paralelo.
- *Calcular flags a mano por instrucción* (una función C "add_with_flags",
  "sub_with_flags" por cada mnemonico ARM): innecesario, P-code ya expone
  exactamente qué pasos de cómputo de flags corresponden a cada
  instrucción real, solo hay que traducir esos pasos.

## 2026-10-17 — Desensamblado real en vez de pseudocódigo para decodificar tablas de punteros

**Decisión:** se agregaron dos scripts puntuales a
`tools/analysis/ghidra_scripts/`: `ExportDisassembly.java` (vuelca
instrucción por instrucción de una función, con direcciones) y
`DumpDwords.java` (vuelca N palabras de 4 bytes desde una dirección, para
inspeccionar tablas directo de la memoria ya importada al proyecto). Se
usan de forma puntual/manual (no están en el pipeline principal de
`run_ghidra_analysis.py`), para los casos donde el pseudocódigo del
decompilador no alcanza.

**Motivo:** al intentar decodificar la tabla de sub-handlers de
interrupción del juego, el pseudocódigo decompilado de `_user_irq_handler`
sugería que `0x03001CE4` era la base de un array de 13 punteros a función
indexado por offset. Sembrar el primer slot (que resolvía a `0x03004290`)
como función dio basura ("Bad instruction data", 12 bytes). La causa real,
visible solo en el desensamblado real: `0x03001CE4` es un **literal pool**
(constante embebida en el código — `ldr r1,[0x3001ce4]` carga el VALOR
guardado ahí, no es la tabla en sí) que contiene el *puntero* a la tabla
real, en `0x03004290`. El pseudocódigo del decompilador no distingue esto
con claridad (lo muestra como un acceso a memoria más, sin la semántica de
"esto es un literal pool de una instrucción `LDR` con direccionamiento
PC-relativo"). Con el desensamblado real también se corrigió el orden de
prioridad de los 13 tipos de interrupción, que el pseudocódigo había hecho
parecer secuencial por número de bit cuando en realidad no lo es.

**Resultado:** se identificó correctamente el slot de Timer1
(offset `+0x0C` de la tabla real en `0x03004290`), que resultó ser
`0x03000004` — ya una función conocida en IWRAM — y su desensamblado
confirma el mecanismo de DMA Sound (retrigger de `DMA1CNT_H`/`DMA2CNT_H`).
Ver `docs/HARDWARE.md`.

**Lección para el futuro:** cuando el pseudocódigo decompilado de Ghidra
muestra algo ambiguo sobre punteros/tablas (sobre todo accesos vía
literal pool de instrucciones `LDR`/`ADR` con direccionamiento
PC-relativo), no asumir la interpretación más obvia — ir directo al
desensamblado real con `ExportDisassembly.java` antes de sembrar
direcciones nuevas en Ghidra.

## 2026-10-17 — Importar capturas reales de IWRAM a Ghidra para ampliar el análisis estático

**Decisión:** `tools/analysis/ghidra_scripts/ImportIwramSnapshot.java`
(pre-script nuevo) reemplaza el bloque IWRAM vacío/sin inicializar de
Ghidra por una captura real de memoria tomada con
`tools/trace/run_trace.py --keep-scratch` (archivo `frameN_iwram.bin`,
32768 bytes). `SeedIwramHandler.java` lee el puntero fijo de la BIOS del
GBA en IWRAM `0x03007FFC` (el manejador de interrupciones de usuario, ver
GBATEK) directo de esa captura y lo siembra como entry point adicional.
`run_ghidra_analysis.py` expone esto vía `--iwram-dump <ruta>` (opcional;
sin el flag, el análisis sigue siendo 100% estático sobre la ROM sola).

**Motivo:** el primer pase de la Fase 1 (solo ROM estática, 247 funciones)
no tenía ninguna función con referencias a hardware de sonido — el driver
de audio (y cualquier otro código que el juego copia a IWRAM en runtime,
ej. por latencia) nunca va a aparecer en un análisis de la ROM sola, porque
literalmente no existe ahí como función completa hasta que el juego lo
copia a RAM al arrancar. La Fase 2 (BizHawk) ya nos da acceso a una captura
real de esa memoria en cualquier punto de ejecución — combinarla con
Ghidra es la forma correcta de completarla, en vez de adivinar offsets a
mano o reimplementar un parser PE/ROM-copy-table.

**Resultado:** `symbols/functions.csv` pasó de 247 a 389 funciones. Se
confirmó el manejador maestro de interrupciones (`0x03001BA0`, copiado a
IWRAM) y una referencia directa a `SOUNDCNT_X` (`0x04000084`) dentro de
él — primera evidencia concreta de código de sonido en todo el análisis.

**Alternativas descartadas:**
- *Adivinar más direcciones de la tabla de sub-handlers sin desensamblado
  real*: se probó sembrar un slot de la tabla de interrupciones
  (`0x03001CE4`) inferido solo del pseudocódigo decompilado; dio una
  "función" de 12 bytes con warning de "Bad instruction data" — ruido, no
  una función real. Se descartó en vez de dejarlo como si fuera válido
  (violaría el principio de no hacer trampa). Decodificar esa tabla bien
  necesita leer el desensamblado real, no el pseudocódigo del
  decompilador, y queda pendiente.
- *Trazar PCs ejecutados instrucción por instrucción* (en vez de leer el
  puntero fijo de la BIOS): más preciso en teoría, pero mucho más trabajo
  de implementar (hooks de ejecución en BizHawk, volumen de datos mucho
  mayor) para este primer paso; la convención fija de la BIOS alcanzó para
  encontrar el handler de interrupciones directamente sin necesidad de eso.

## 2026-10-17 — Harness de verificación de la Fase 2: BizHawk + Lua, no mGBA headless

**Decisión:** el harness de trazas golden (`tools/trace/`) usa **BizHawk**
(frontend .NET, `EmuHawk.exe --chromeless --lua=...`) con su core de GBA
(`mgba.dll`, el mismo mGBA que pide el CLAUDE.md) y scripting en Lua, en vez
de compilar mGBA standalone con bindings de Python o usar su stub de GDB.

**Motivo:** se probaron las tres opciones, en este orden:

1. **mGBA + bindings de Python (`-DBUILD_PYTHON=ON`, compilado con
   MinGW/GCC):** se instaló el toolchain completo (SWIG, cffi,
   zlib/libpng/sqlite3 vía MSYS2) y se logró compilar
   `libmgba.a`, pero el generador de bindings (`_builder.py`, usa `cffi` +
   `pycparser`) no pudo parsear los headers públicos de mGBA preprocesados
   con GCC/MinGW: `__builtin_va_list`, `__attribute__`, `__extension__` y
   construcciones similares de GCC no son C estándar y `pycparser` (un
   parser C deliberadamente simplificado) no las entiende. Se fueron
   parchando una por una (líneas sin problema) hasta que apareció un caso
   genuinamente irresoluble con un filtro de líneas: una declaración que
   cierra un bloque anterior Y tiene un atributo al final
   (`} __attribute__((...)) Tipo;`) no se puede distinguir de forma
   confiable de una función con cuerpo sin reimplementar un tokenizador C
   real. Es un problema de fondo (mGBA probablemente solo compila sus
   bindings de Python en Linux en su CI, no en MinGW/Windows), no algo que
   valga la pena seguir parchando.
2. **Stub de GDB de mGBA (`mGBA.exe -g`, ya funciona sin compilar nada):**
   descartado antes de implementarlo al identificar dos problemas de fondo:
   no da acceso al framebuffer *renderizado* (solo a VRAM/paleta/OAM
   crudos, que son el insumo del renderer, no su salida), y no hay garantía
   de que escribir el registro `KEYINPUT` por memoria sobreviva al próximo
   tick del emulador (el core probablemente lo recalcula desde el input
   real del host cada frame).
3. **BizHawk + Lua (elegida):** usa mGBA como core igual, no requiere
   compilar nada (app .NET con binarios ya armados, instalada vía winget),
   y su API de Lua está diseñada exactamente para este caso de uso
   (TAS/testing determinista): `joypad.set()` para input por frame,
   `memory.readbyterange()` para volcar regiones de memoria por dirección
   real, `client.screenshot()` para el framebuffer *renderizado* real (PNG
   240x160), y `client.exitCode()` para cerrar limpio al terminar. Corre
   sin ventana visible con `--chromeless`.

**Diseño del harness:** el script Lua (`record_trace.lua`) solo vuelca
bytes crudos + PNGs a un directorio de scratch temporal (nunca a
`tests/golden/`, y nunca se commitea: son datos derivados de la ROM, ver
principio 5). Un script Python separado (`run_trace.py`) calcula los SHA1
de cada región y de los píxeles decodificados del PNG (decodificador PNG
mínimo propio en `png_decode.py`, sin agregar dependencias — no hay Pillow
instalado y no vale la pena para este caso tan acotado), y escribe la traza
final como CSV de hashes (chica, segura de commitear) + un `.meta.json`
con el SHA1 de la ROM usada y los parámetros de grabación, para que
`tests/compare_trace.py` pueda reproducir exactamente las mismas
condiciones al verificar.

**Validado:** determinismo confirmado (dos grabaciones de 30 frames
produjeron CSVs idénticos byte a byte), y `tests/compare_trace.py` detecta
tanto una coincidencia exacta como una divergencia inyectada a propósito en
un frame específico, reportando frame y región exactos.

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

## 2026-10-19 — Las 6 funciones mal delimitadas: RESUELTO, lifting por rango
## de direcciones implementado (actualización del mismo día)

**Implementado el camino identificado abajo.** `ExportPcodeRange.java`
(nuevo, en `tools/lifter/ghidra_scripts/`) exporta P-code pidiendo
instrucciones por `AddressSet` arbitrario (igual patrón que
`ExportRawRange.java`), sin pasar nunca por un objeto `Function` de
Ghidra — así el `OverlappingFunctionException` deja de aplicar, porque
nunca se intenta crear ni modificar ninguna `Function`.

`tools/lifter/lift.py` gana una opción `--range-end <dirección_hex>`:
cuando se pasa, usa `export_pcode_range()` (nueva función) en vez de
`export_pcode()`, pero reusa el mismo `FunctionLifter`/`codegen.py` sin
ningún cambio — el p-code de un rango se parsea exactamente igual que
el de una función (mismo formato de texto), así que no hizo falta
tocar `pcode_parser.py` ni `codegen.py` en absoluto.

`tools/lifter/lift_all.py` (el barrido masivo) gana una tabla
`RANGE_OVERRIDES` con las 6 direcciones y su rango real: para esas 6,
en vez de usar el p-code que ya trae `ExportAllPcode.java` (atado a
`Function.getBody()`, por eso seguía fallando ahí), hace una llamada
extra y puntual a `export_pcode_range()` por cada una. Con esto,
`symbols/lift_status.csv` pasó de 384/390 a **390/390 (100%)** —
`symbols/functions.csv` NO se tocó, los overrides de rango viven solo
en `lift_all.py`.

**Direcciones de fin de rango reales, confirmadas con
`ExportRawRange.java`** (no las que se habían estimado antes de
desensamblar, que asumían que terminaban en `0x08000400`): las 3 de ROM
terminan en `0x080003fc` (el `bx lr` real de `FUN_080003e0` — `0x400`
ya es el primer byte de OTRA rutina sin catalogar, que además hace
`blne 0x080003c8`/`blne 0x080003ac` como llamadas reales a dos de estas
6 funciones, confirmando que sí se usan desde algún lugar del juego
aunque todavía no esté lifteado ese llamador). Las 3 copias de IWRAM
terminan en `0x03003480` (mismo offset relativo).

**Las 6 funciones quedaron decodificadas por completo** (no solo
"compilan", tienen test funcional real cada una): es un decodificador
de prefijo tipo Elias-gamma (prefijo unario de hasta 7 bits + bits
extra, con un camino rápido de "leer N bits de golpe" para cuando el
prefijo satura). Detalle completo, con el ensamblador real línea por
línea, en `docs/HARDWARE.md` ("Las 6 funciones mal delimitadas —
RESUELTO") y en los comentarios de cabecera de
`tests/runtime/test_func_08000334.c`/`test_func_080003ac.c`/
`test_func_080003c8.c`.

**Con esto, la Fase 3 cumple su criterio de salida del CLAUDE.md al
pie de la letra: el 100% de las funciones conocidas traduce a C que
compila.**

---

## 2026-10-19 — Las 6 funciones mal delimitadas: deferidas, requieren nueva
## capacidad de lifting (no es un fix de `symbols/`) [entrada original,
## ver la actualización arriba]

**Contexto:** `symbols/lift_status.csv` marca 6 direcciones (3 en ROM:
`0x08000334`/`0x080003ac`/`0x080003c8`, y sus 3 copias idénticas en IWRAM:
`0x030033b8`/`0x03003430`/`0x0300344c`) como `limites_mal_puestos` — un
`CBRANCH` salta fuera del cuerpo de la función. Se investigó a fondo con
`tools/analysis/ghidra_scripts/ExportRawRange.java` (desensamblado crudo de
un rango de direcciones, sin depender de los límites de función de Ghidra —
nueva herramienta, commiteada).

**Hallazgo real:** es una rutina de lectura de bitstream MSB-primero con
múltiples puntos de entrada y una "cola" compartida (patrón clásico de
compresión Huffman/RLE hecho a mano en ensamblador para GBA): extrae bits de
a uno usando el truco `adds r8,r8,r8` / `ldreq r8,[r0],#4` / `adceqs
r8,r8,r8` (desplazar, recargar 32 bits nuevos cuando el registro llega a
cero, seguir desplazando con acarreo), y salta condicionalmente (`bcc`/`beq`)
hacia código que pertenece a OTRAS 2 funciones ya catalogadas por separado
(`FUN_080003e0`, 32 bytes, y `FUN_080003a0`, 12 bytes — estas 2 SÍ están bien
delimitadas, no aparecen en la lista de errores). Osea: `FUN_08000334`,
`FUN_080003ac` y `FUN_080003c8` comparten físicamente parte del código de
`FUN_080003e0` como "cola" de su propio flujo — sus cuerpos REALES se
solapan.

**Confirmado que NINGUNA de las 384 funciones lifteadas hasta ahora llama a
ninguna de estas 6 direcciones** (`grep` sobre `generated/*.c` sin
resultados) — es código de biblioteca (probablemente de
descompresión/Huffman del AGB SDK) enlazado en la ROM pero no referenciado
por el grafo de llamadas conocido hasta ahora.

**Decisión: NO editar `symbols/functions.csv` todavía.** Se probó
empíricamente extender el cuerpo de `FUN_08000334` para que cubra el rango
compartido con un script de un solo uso
(`Function.setBody()` sobre el `AddressSet` combinado) — Ghidra lo rechaza
con `OverlappingFunctionException: no permite que dos funciones reclamen la
misma dirección`. Esto descarta la opción obvia ("agrandar el tamaño en el
CSV") de raíz: el modelo de "función" de Ghidra (y por herencia, el de nuestro
`ExportPcode.java`/`lift.py` actual, que pide P-code por `Function.getBody()`)
asume cuerpos sin solapar, y este caso real los necesita.

**Camino correcto identificado para cuando se retome:** exportar P-code por
**rango de direcciones** (no por `Function`), igual que
`ExportRawRange.java` ya hace para desensamblado — un `ExportPcodeRange.java`
que tome un `AddressSet` arbitrario en vez de depender de
`FunctionManager.getFunctionAt()`. Esto permite lifter una función con una
copia completa de la "cola" compartida sin que Ghidra se queje (nunca se
crea un objeto `Function` solapado, solo se piden instrucciones/P-code de un
rango). Requiere además extender `lift.py`/`codegen.py` para aceptar un
`(dirección_inicio, dirección_fin)` en vez de solo una dirección. Tamaños
reales ya calculados por si se implementa: `08000334`→204B,
`080003ac`→84B, `080003c8`→56B (los tres terminan en `0x08000400`, el inicio
de la siguiente función real); mismo patrón para las 3 copias en IWRAM.

**Alternativas descartadas:**
- *Fusionar las 3 en una sola función con labels internos, sin exponer las 2
  del medio como funciones separadas*: rompería la llamada real externa
  encontrada en el desensamblado (`0x08000400` hace `blne 0x080003c8` y
  `blne 0x080003ac` como subrutinas independientes) — necesitaríamos que el
  lifter soporte "llamar a una etiqueta interna de otra función ya lifteada",
  más invasivo que exportar P-code por rango.
- *Forzar el tamaño en `symbols/functions.csv` sin tocar Ghidra*: el
  exportador de P-code actual (`ExportPcode.java`) sigue pidiendo
  `Function.getBody()`, así que un tamaño más grande en el CSV no cambiaría
  nada hasta que Ghidra tenga una función con ESE cuerpo — y ya confirmamos
  que Ghidra lo rechaza.
- *Ignorar el hallazgo y dejar las 6 sin lifter*: es la situación actual; se
  documenta en vez de forzar un arreglo a medias, porque ninguna función
  conocida las llama todavía (no bloquea nada de lo demás).

## 2026-10-19 — Fase 4 arranca: bus de memoria real, con 3 cosas explícitamente
## deferidas (no bloquean el resto de la fase)

Primer subsistema del orden sugerido por el CLAUDE.md ("bus de memoria ->
IRQ y VBlank -> DMA -> timers -> BIOS (SWI) -> PPU -> input -> guardado ->
audio"). Implementado en `src/runtime/bus.c` + `bus_init()`/`bus_shutdown()`
nuevos en `bus.h`. Reemplaza mentalmente a
`tests/runtime/mem_test_double.c` como "el bus de verdad" — pero ese doble
de prueba NO se tocó ni se retiró: sigue siendo deliberadamente más simple
(aborta en vez de ignorar errores) y es lo que usan los ~120 tests de
funciones lifteadas de la Fase 3; migrarlos al bus real es una tarea aparte,
no decidida todavía.

**Mapa de direcciones y espejados implementados, tal como los documenta
GBATEK** ("Memory Map" / "Memory Mirrors"): EWRAM (256 KB, espejada cada
256 KB en 0x02000000-0x02FFFFFF), IWRAM (32 KB, espejada cada 32 KB en
0x03000000-0x03FFFFFF), paleta BG/OBJ (1 KB, espejada cada 1 KB en
0x05000000-0x05FFFFFF), OAM (1 KB, espejada cada 1 KB en
0x07000000-0x07FFFFFF), VRAM (96 KB reales — no es potencia de 2 — con el
pliegue documentado: dentro de cada espejo de 128 KB, los últimos 32 KB
repiten los últimos 32 KB reales en vez de seguir creciendo), y ROM
espejada igual en las 3 ventanas de wait-state (0x08000000/0x0A000000/
0x0C000000), cargada del archivo real de usuario (nunca commiteada, ver
CLAUDE.md principio 5).

**Tres cosas deferidas a propósito, cada una documentada en el código con
un TODO que apunta a su paso correspondiente del orden de la Fase 4:**

1. **BIOS (0x00000000-0x00003FFF): en cero, de solo lectura.** No se
   commitea el dump real (es propiedad de Nintendo, y además el hardware
   real protege ese rango contra lecturas fuera de la BIOS). Las SWI se
   resuelven con HLE (alto nivel, sin ejecutar BIOS real) cuando le toque
   el turno — "BIOS (SWI)" es un paso aparte en el orden sugerido, más
   adelante que el bus.
2. **SRAM/EEPROM (0x0E000000-0x0E00FFFF): reservado, sin comportamiento
   real.** Ya se confirmó en Fase 0/1 que este juego usa EEPROM, que NO se
   lee/escribe como SRAM plana sino con un protocolo serie bit a bit vía
   DMA hacia direcciones específicas — implementarlo bien es trabajo del
   paso "guardado" del orden sugerido, no del bus en sí. Por ahora lee 0 e
   ignora escrituras.
3. **Rotación de lecturas no alineadas (quirk real del ARM7TDMI: un LDR a
   una dirección no múltiplo de 4 devuelve la palabra alineada ROTADA
   según los 2 bits bajos de la dirección, no los bytes de esa dirección
   exacta) — NO implementada.** Ninguna de las ~390 funciones lifteadas
   hasta ahora depende de esto (confirmado: ninguna falló un test por este
   motivo). Se prefiere no adivinar/implementar un comportamiento que
   todavía no tiene un caso real que lo necesite y lo pueda verificar —
   mismo criterio que ya se usó varias veces en la Fase 3 (nunca fakear
   contra una especificación sin un caso concreto que la ejercite).

**Alternativa descartada:** reemplazar `mem_test_double.c` por el bus real
en los tests de funciones lifteadas de una sola vez. Se decidió NO hacerlo
en esta tarea — son ~120 tests que ya pasan y dependen de comportamientos
deliberadamente distintos del doble (abortar ante direcciones no
soportadas, por ejemplo, para encontrar bugs de direccionamiento rápido);
mezclar esa migración con el arranque de la Fase 4 hubiera hecho la tarea
mucho más grande de lo necesario (CLAUDE.md principio 3). Se puede retomar
más adelante si hace falta que esos tests reflejen el bus real (ej. cuando
un subsistema empiece a interceptar I/O de verdad y algún test lifteado
necesite ese comportamiento).

## 2026-10-19 — Controlador de IRQ: "levantar" una interrupción no puede
## usar la misma API que un `mem_write16` del juego

**Bug real encontrado escribiendo el primer test** (no de diseño previo,
se detectó al fallar el test antes de confiar en el código): `irq_raise()`
intentó marcar un bit de IF (0x04000202) haciendo
`mem_write16(IF, leido | mask)` — pero `mem_write16` hacia esa dirección
YA implementa la semántica real de "escribir 1 limpia el bit" (ver la
entrada de arranque de Fase 4 en este mismo archivo), así que la llamada
terminaba LIMPIANDO el bit que se quería levantar en vez de ponerlo en 1.
El test falló con `IF==0` donde se esperaba `0x4`, antes de asumir que el
bug estaba en otro lado.

**Causa real:** son dos mecanismos de hardware físicamente distintos que
comparten la misma dirección de memoria. Una escritura de la CPU a IF
(`mem_write16`, lo que hace código de juego lifteado) es un *acknowledge*:
limpia los bits que se escriben en 1. Un periférico real (PPU en VBlank,
un timer desbordando, etc.) *levanta* su propio bit por una vía de
hardware separada que no pasa por esa lógica de ack. No se puede
representar ambos con la misma función de la API pública del bus.

**Decisión:** `bus_raise_if(uint16_t mask)`, nueva función en
`bus.h`/`bus.c`, hace el OR directo sobre los bytes de IF sin pasar por
`write_byte()` (que sigue aplicando el ack solo a escrituras que SÍ pasan
por `mem_write8/16/32`). `irq_raise()` (`src/runtime/irq.c`) llama a esta
función nueva, nunca a `mem_write16`. Solo el código de hardware del
runtime (periféricos) puede llamar a `bus_raise_if()` — código de juego
lifteado nunca la llama (no existe ninguna instrucción ARM/Thumb real que
se traduzca a esto, es una función interna del runtime, no del bus
expuesto al código recompilado).

**Efecto colateral bueno, encontrado al mismo tiempo:** al escribir
`bus_raise_if()` se notó que `mem_read16`/`mem_read32`/`mem_write16`/
`mem_write32` resolvían el bloque completo de 2/4 bytes con un solo
`resolve()`, indexando `p[0..3]` — esto es incorrecto en el borde exacto
del pliegue de VRAM (ver arranque de Fase 4 arriba): un acceso de 16/32
bits que cruza ese borde necesita un offset *distinto* para cada byte
dentro de `g_vram`, no uno solo para los 4. Se corrigió resolviendo byte a
byte (`read_byte()`/`write_byte()` internos) en vez de por bloque — más
lento, pero correcto en el borde; no se encontró con un test que fallara
(es un caso de borde que ningún test ejercita todavía), se corrigió por
inspección al escribir el código nuevo, antes de que se convirtiera en un
bug real silencioso.

## 2026-10-19 — Motor de DMA: separar `irq_service()` de `irq.c` para no
## arrastrar `_user_irq_handler` a todo lo que use el bus

**Contexto:** el motor de DMA (`src/runtime/dma.c`) necesita llamar a
`irq_raise()` cuando un canal con el bit de IRQ habilitado termina su
transferencia — pero `irq.c` (hasta ahora) tenía, en el MISMO archivo,
`irq_service()`, que referencia `func_03001ba0` (una función lifteada de
`generated/`, que no se commitea).

**El problema:** el bus (`bus.c`) ahora llama a `dma_notify_cnt_write()`
incondicionalmente desde `mem_write16`/`mem_write32` (ver la entrada de
IRQ más arriba para el precedente de "el bus intercepta sus propias
direcciones"). Eso significa que **cualquier ejecutable que linkee
`bus.c` necesita además `dma.c`, y `dma.c` necesita `irq.c`** — pero al
estar `irq_service()` en el mismo archivo que `irq_raise()`/
`irq_pending()`, el linker exige resolver `func_03001ba0` para CUALQUIER
ejecutable que linkee `irq.c`, aunque nunca llame a `irq_service()` (así
es como linkea un objeto `.o` en C sin `--gc-sections` +
`-ffunction-sections`: si se linkea el archivo, se tienen que resolver
TODAS sus referencias externas, función por función no). Esto rompía
`test_bus` (que no tiene ninguna razón para conocer `_user_irq_handler`)
en cuanto `dma.c` entraba en escena.

**Decisión:** mover `irq_service()` a un archivo nuevo,
`src/runtime/irq_service.c`, dejando `irq.c` con SOLO `irq_raise()`/
`irq_pending()` (lógica pura de registros, sin dependencias de
`generated/`). `irq.h` no cambia (sigue declarando las 3 funciones
juntas, es la interfaz pública del controlador). Con esto:
- `bus.c`/`dma.c`/`irq.c`: se linkean en `sims_recomp`, `test_bus` y
  `test_dma` sin arrastrar ninguna función lifteada.
- `irq_service.c` + `dispatch.c` + `generated/func_03001ba0.c` (+ su
  cadena): solo se linkean donde hace falta la cadena completa
  (`test_irq`).

**Alternativa descartada:** compilar con `-ffunction-sections` +
`--gc-sections` para que el linker descarte funciones no usadas dentro
de un mismo archivo. Soluciona el síntoma pero no la causa, agrega una
dependencia de flags de build a todo el proyecto por un problema de
organización de código, y oculta la señal real (que `irq_service()` es
conceptualmente una pieza aparte, con una dependencia que las otras dos
funciones no tienen) detrás de una opción de compilador.

## 2026-10-19 — Motor de timers: bug real de TEST (no del motor), estado
## que se filtraba entre escenarios

**Contexto:** al escribir el primer test del motor de timers
(`tests/runtime/test_timer.c`), dos de los 6 escenarios fallaron al
primer intento.

**Causa real, confirmada antes de tocar el motor:** `timer.c` guarda el
valor de recarga (`reload`) como estado INTERNO persistente (no vive en
ningún registro de memoria visible — es, a propósito, la representación
del "latch" real de hardware que GBATEK documenta). El helper
`reset_timers()` del test apagaba los 4 canales (`CNT_H = 0`) entre
escenarios pero NO volvía a escribir `CNT_L` a 0 — así que el `reload`
de un escenario quedaba pegado para el siguiente. Dos síntomas
concretos:
1. El escenario de cascada usó `TM0CNT_L = 0xFFFF` (para forzar un
   desborde en el primer tick) y después, en el MISMO escenario, nunca
   apagó TM0 antes de pedirle al motor que avanzara 5000 ciclos más —
   con recarga `0xFFFF`, CADA tick individual desborda de inmediato, así
   que esos 5000 ciclos desbordaron 5000 veces, cascadeando 5000
   incrementos hacia TM1 (el valor obtenido, `0x1393` = 5011 = 11 + 5000,
   confirma exactamente esto).
2. El escenario siguiente (`FUN_08049870` real) heredó ese mismo
   `reload = 0xFFFF` de TM0 sin darse cuenta — al arrancar el timer real
   vía la función lifteada, el motor recargó el contador a `0xFFFF`
   (correcto, fiel al estado que de verdad tenía) y un solo tick lo hizo
   desbordar de inmediato en vez de llegar a `1` como esperaba el test.

**No es un bug del motor:** en ambos casos el motor hizo exactamente lo
que su propio estado interno (fielmente mantenido) decía que tenía que
hacer — el error fue del arnés de prueba, por no re-inicializar un
estado que vive fuera de los registros visibles. Corregido agregando la
limpieza de `CNT_L` (que sí resetea `reload` a 0) a `reset_timers()`, y
apagando explícitamente TM0 antes de la comprobación de "TM1 no se
mueve por ciclos propios" en el escenario de cascada.

**Lección reforzada (ya aplicada varias veces en Fase 3, ahora en
infraestructura de runtime):** cuando una pieza del motor mantiene
estado que NO es visible en un registro de memoria (aquí, el `reload`
latcheado), cualquier arnés de prueba que reutilice el mismo proceso
entre escenarios tiene que limpiarlo explícitamente — no alcanza con
resetear solo lo que se ve por `mem_read`.

## 2026-10-19 — HLE de BIOS: dos bugs reales encontrados (uno de la
## herramienta de inventario, otro del lifter) antes de implementar nada

**Contexto:** quinto subsistema de la Fase 4 ("BIOS (SWI)"). Antes de
implementar cualquier HLE, se hizo un inventario real de que SWI usa
el juego, en vez de adivinar cuales implementar.

**Bug 1 (herramienta de inventario):**
`tools/analysis/ghidra_scripts/FindSwiCalls.java`, primera versión,
buscaba solo el mnemónico `swi` (como Ghidra nombra la instrucción en
modo ARM) — encontró 2 sitios, ambos `swi 0x06` (Div) dentro del mixer
Sappy/M4A sin liftear. **Esto hizo pensar, incorrectamente, que el
juego mismo nunca llamaba a la BIOS directo.** Corregido buscando
también `svc` (como Ghidra nombra la MISMA instrucción en modo
Thumb) — el inventario real es **11 sitios**, no 2: un cluster de
wrappers triviales en `0x0804c8c0`-`0x0804c8f0` (CpuSet, CpuFastSet,
Div, LZ77UnCompVram, ObjAffineSet, RLUnCompVram, VBlankIntrWait) que
varias partes YA LIFTEADAS del juego llaman.

**Consecuencia real, no anticipada:** `FUN_0804c8c4` y `FUN_0804c8ec`
se habían documentado en Fase 3 como "no-ops reales" (2-6 bytes,
`bx lr`) — NO era un error de esa investigación en sí, sino un efecto
secundario correcto bajo el lifter de esa época: como CALLOTHER se
ignoraba SIEMPRE sin distinguir el userop, la instrucción `svc` real
se descartaba en silencio, y la función SE COMPORTABA como no-op desde
afuera. Al agregarle traducción real a `swi`/`svc` (ver bug 2 abajo),
3 tests YA COMMITEADOS de Fase 3 que linkeaban `FUN_0804c8c4` como
implementación real (no stubeada) empezaron a ejercitar una copia de
memoria real (`CpuSet`) en vez de ningún efecto:
`test_func_08047724`, `test_func_08016a48`, `test_func_08039e78`.
**Decisión (confirmada con el usuario vía pregunta explícita dado el
tamaño del hallazgo):** corregir los 3 tests para verificar el efecto
real (confirmado con los argumentos reales del literal pool: copian
200, 528+848, y 336+228 bytes respectivamente de ROM a IWRAM) en vez
de dejarlos pasando por casualidad (no afirmaban nada sobre el
contenido de memoria, así que seguían "pasando" con el comportamiento
nuevo sin detectarlo — un hallazgo metodológico aparte: un test que
solo verifica registros de retorno puede quedar ciego a un cambio de
comportamiento real si la función bajo prueba empieza a tener efectos
secundarios que el test nunca consultó).

**Bug 2 (el lifter mismo), encontrado ANTES de que afectara ningún
test real:** el campo "comentario" de `swi`/`svc` tiene un ancho
DISTINTO según el modo — ARM (instrucción de 4 bytes) usa 24 bits con
el número real en el byte alto (`>>16` hace falta); Thumb (2 bytes)
usa 8 bits completos, YA es el número directo. El primer intento de
`codegen.py` aplicó `>>16` siempre (asumiendo ARM), dando SWI 0
(SoftReset) en vez de 11 (CpuSet) para toda instrucción Thumb. Se
encontró releyendo el `.c` generado de `FUN_0804c8c4`
(`bios_swi(cpu, (uint32_t)(UINT32_C(0xb) >> 16))`, evidentemente mal)
inmediatamente después de re-liftear el barrido completo, antes de
que este bug llegara a ejecutarse mal en un test. Corregido usando
`insn.length` (ya disponible en el parser) para decidir el ancho:
longitud 4 = ARM (`>>16`), longitud 2 = Thumb (directo).

**Decisión de alcance (confirmada con el usuario):** implementar HLE
real solo para las 3 SWI deterministas sin dependencia de un loop de
ejecución (Div, CpuSet, CpuFastSet). Deferir explícitamente:
- `VBlankIntrWait`/`Halt`/`Stop`/`IntrWait` (`0x02`-`0x05`): necesitan
  "esperar" de verdad hasta el próximo IRQ — no existe ningún loop de
  ejecución real todavía, es trabajo de la Fase 5.
- `ObjAffineSet` (`0x0F`): necesita la tabla de seno real de la BIOS,
  que no se shippea (CLAUDE.md principio 5) — una aproximación con
  `math.h` no sería verificable contra hardware real sin ella.
- `LZ77UnCompVram`/`RLUnCompVram` (`0x12`/`0x15`): algoritmos de
  descompresión reales, trabajo considerable, sin ningún llamador
  confirmado más allá del wrapper trivial todavía.

**Alternativa descartada:** implementar también ObjAffineSet con una
aproximación matemática estándar (`sin`/`cos` de `math.h`) en vez de
la tabla real de la BIOS. Se descartó porque el resultado NO sería
bit-exacto contra hardware real (la tabla de la BIOS es una
aproximación de punto fijo específica, no la función trigonométrica
exacta) y no hay forma de verificarlo sin esa tabla — hubiera sido
"inventar" un comportamiento sin poder confirmarlo, en contra del
CLAUDE.md principio 2.

## 2026-10-19 — PPU: alcance del primer corte (timing real, no píxeles
## todavía) + bug real de doble incremento de línea

**Decisión de alcance:** "PPU" es, de lejos, el subsistema más grande
del orden sugerido por el CLAUDE.md — incluye timing de scanline,
fondos (modos de texto y afines), sprites (OAM), ventanas, mosaico y
blend, compositado final a framebuffer. Se decidió partirlo: este
primer corte es SOLO el contador de scanline/dot real (`VCOUNT`/
`DISPSTAT`) y el disparo de VBlank/HBlank/VCount-match — exactamente lo
que IRQ y DMA (sesiones anteriores de esta misma fase) dejaron
explícitamente deferido ("no existe ningún contador de scanline
todavía"). La renderización real de píxeles (fondos/sprites/blend) es
un bloque mucho más grande, para sesiones futuras — mismo criterio de
tareas chicas que el resto de la Fase 4 (CLAUDE.md principio 3).

**Beneficio real inmediato de este corte:** cierra DOS cosas que
quedaron deferidas en pasos anteriores sin trabajo extra — el motor de
DMA ya soportaba los modos de inicio VBlank/HBlank en su lógica de
registros, solo le faltaba quién los disparara; `dma_trigger_timing()`
(nueva, en `dma.c`) reusa el mismo `run_transfer()` interno que ya
existía para el modo inmediato.

**Bug real de diseño encontrado por el primer test (no por inspección
esta vez):** `advance_line()` calculaba la línea nueva como
`ppu_current_line() + 1`, pero `ppu_step()` YA actualiza
`g_frame_cycle` al valor de la línea siguiente ANTES de llamar a
`advance_line()` — así que `ppu_current_line()` en ese punto ya
reflejaba la línea correcta, y sumarle 1 la duplicaba. El síntoma fue
sutil: los asserts que comparaban contra `ppu_current_line()`
directamente (ej. "llegó a la línea X") pasaban igual, porque esa
función siempre fue fiel a `g_frame_cycle`; los que dependían del valor
interno `line` usado DENTRO de `advance_line()` (la bandera de VBlank,
el VCount-match, y el propio registro `VCOUNT` escrito con ese valor)
quedaban una línea adelantados. Se encontró con 2 de los primeros 6
asserts fallando (`VBlank sigue prendido en la línea 226` y la bandera
de VCount-match) — se leyó el código paso a paso para la transición
línea0→línea1 a mano, confirmando el doble incremento, antes de
"corregir" cualquier assert. Corregido eliminando el `+1` — `line =
ppu_current_line();` directo.

**Bug real de TEST (no del motor), encontrado después del bug
anterior:** el escenario de integración con DMA armó `DMA0CNT_H` sin
el bit de 32 bits (`DMA_CNTH_32BIT`), así que el motor hizo
correctamente una transferencia de 16 bits — el test esperaba el word
completo de 32 bits. Corregido agregando el bit que faltaba al armar
el escenario, no el motor (que ya hacía exactamente lo que el registro
armado decía).

**Deferido a propósito, igual que los pasos anteriores:**
- `DISPCNT` (modo de video, capas activas): no se lee ni usa todavía —
  es trabajo de la renderización real.
- Modo de inicio "Especial" de DMA (`0x3`: FIFO de audio en DMA1/2,
  video capture en DMA3): sigue sin disparador, necesita el paso de
  audio o una implementación de video capture que no se ha investigado.
- Bits de `DISPSTAT` 0-2 (banderas de estado) NO están protegidos
  contra una escritura de software que las pisara directo — no hay
  evidencia todavía de ningún código real del juego que escriba
  `DISPSTAT` sin hacer antes un read-modify-write (confirmado en
  `FUN_0801f8a8`), así que no se implementó la protección a propósito
  (mismo criterio de "no proteger contra un caso sin evidencia real"
  usado en toda la Fase 4) — documentado como simplificación conocida.

## 2026-10-19 — Fondos en modo texto: investigación de DISPCNT sin
## resultado concreto, pivot a infraestructura genérica probada con
## datos sintéticos

**Contexto:** "modo de video y fondos", continuación del timing real
de la PPU. Antes de implementar el renderizador, se intentó encontrar
dónde el juego configura `DISPCNT` (0x04000000) — siguiendo el mismo
criterio de todo la Fase 4, anclar contra datos reales antes de
implementar.

**Investigación, sin resultado concreto:**
- `tools/analysis/scan_io_register_hits.py --all` (la herramienta de
  triage de Fase 3, que ya tiene `REG_DISPCNT` en su tabla) no encontró
  NINGÚN hit en las 390 funciones ya lifteadas — ninguna carga
  `0x04000000` desde un literal pool.
- Se buscó también la variante de "dirección calculada por
  desplazamiento de bits" (`mov r0,#4; lsl r0,r0,#24`, patrón típico
  para direcciones redondas como esta) vía grep de
  `mem_write16(cpu->rX, ...)`/`mem_write32(cpu->rX, ...)` directo
  (sin pasar por un literal pool) en los 390 `.c` generados — cero
  resultados: ninguna función escribe a una dirección que sea
  simplemente un registro sin ningún offset.
- Se escaneó la ROM entera (no solo las funciones catalogadas) buscando
  palabras de 32 bits con el valor exacto `0x04000000` — 27 hits, pero
  todos en regiones de datos (gráficos/paletas comprimidas lejanas,
  `0x08d7xxxx`) o sin ninguna referencia real registrada por Ghidra
  (`tools/analysis/ghidra_scripts/CheckRefsTo.java`, nuevo) — no
  concluyente, dado que el análisis con `-noanalysis` no genera
  referencias nuevas para confirmar o descartar candidatos.
- Se investigó `FUN_0800d3b0` (280 bytes, ~766 líneas — mucho más grande
  de lo que sugería su descripción anterior de Fase 3, "init de
  fondos") a fondo lo suficiente para confirmar que SÍ escribe
  `BG0CNT`/`BG0HOFS`/`BG0VOFS`/`BG2PA`/`BG3PA` reales, operando sobre
  el mismo array de structs en `0x03002EF8` que usa `FUN_0800d17c` (las
  "sims") — pero NO escribe `DISPCNT`. No se terminó de trazar
  completo (es otra función grande, candidata a deferir por completo
  como `FUN_0801f680`).

**Conclusión:** `DISPCNT` probablemente se configura en código todavía
no catalogado (como el hueco `0x08000400`-`0x08000618` o el SWI
huérfano en `0x0804be06`, ambos ya encontrados esta fase) — seguir
buscando sin más pistas concretas no es un buen uso del tiempo ahora.

**Decisión de pivot:** implementar el renderizador de fondos en modo
texto como infraestructura GENÉRICA, fiel a GBATEK ("BG Control"/"BG
Text Screen"), probada con datos SINTÉTICOS en vez de esperar a
encontrar un llamador real — mismo criterio ya usado para `CpuSet`/
`CpuFastSet` en el paso de BIOS (sin llamador confirmado en ese momento
tampoco, y la implementación resultó correcta igual, verificada contra
GBATEK). Un renderizador de hardware no necesita saber QUÉ función del
juego configuró los registros — solo necesita interpretarlos
correctamente en el momento de dibujar, sea cual sea su origen. Cuando
se descubra la función real que configura `DISPCNT`/los `BGxCNT`
restantes (quizás al investigar el hueco sin catalogar, tarea aparte),
el renderizador ya va a funcionar sin cambios.

**Alcance de lo implementado** (`src/runtime/bg_render.c`): UNA capa de
fondo en modo texto por llamada (sin mezclar con otras capas ni con
sprites, sin prioridad, sin mosaico, sin ventanas, sin blend — eso es
compositado multi-capa, tarea aparte). Soporta los 4 tamaños reales de
mapa (incluida la selección real de bloque de pantalla por cuadrante
para 64x32/32x64/64x64), 4bpp y 8bpp, flip horizontal/vertical, y
scroll con wraparound real. Los modos afines (1/2) quedan fuera.

**Limitación conocida, documentada a propósito:** el valor de retorno
`BG_PIXEL_TRANSPARENT` (`0xFFFF`) coincide numéricamente con un color
real válido (blanco) — no hay ambigüedad mientras se prueba una capa
aislada (como en estos tests), pero un futuro compositor multi-capa
necesita un canal de transparencia separado, no reusar este sentinel.

## 2026-10-19 — Sprites: verificar contra documentación real en vez de
## memoria sin chequear (quirk real no obvio)

**Contexto:** al diseñar el renderizador de sprites (OBJ), antes de
escribir una sola línea, surgió un detalle de hardware genuino que no
convenía adivinar: ¿el número de tile de un sprite en modo 256 colores
(8bpp) se direcciona igual que en los fondos (escalando el tamaño del
"paso" según la profundidad de color, 32 bytes en 4bpp vs 64 en 8bpp,
como ya se implementó en `bg_render.c`) o de otra forma?

**Se verificó contra la documentación real (`WebSearch`/`WebFetch`,
gbatek.htm vía mirror + gbadev.net/gbadoc/sprites.html +
gbadev.net/tonc/objbg.html) en vez de confiar en memoria sin
comprobar** — resultado real, confirmado por 2 fuentes independientes:
**los sprites SIEMPRE direccionan sus tiles en "granos" de 32 bytes,
incluso en 8bpp** (al revés que los fondos). Un tile de 256 colores
(64 bytes) ocupa 2 granos consecutivos, así que el número de tile debe
ser PAR en ese modo — pero la fórmula de dirección sigue siendo
`OBJ_VRAM_BASE + numero_de_tile * 32`, nunca `* 64`. Si se hubiera
usado la misma fórmula que los fondos (plausible por simetría, pero
incorrecta) todos los sprites de 8bpp habrían quedado leyendo memoria
equivocada — un bug real evitado por chequear la fuente antes de
implementar, no por un test que fallara después.

**También se confirmó (mismas fuentes) un detalle que la memoria
tenía mal inicialmente:** los bits de flip horizontal/vertical de
`attr1` son **9 y 10** (no 12/13, como se había asumido al empezar a
diseñar) — y esos mismos bits (9-13, 5 bits) forman el índice de grupo
de parámetros afines cuando el sprite está en modo rotación/escala.
Se corrigió ANTES de escribir código, no después.

**Paleta de OBJ separada de la de fondos:** `0x05000200`-`0x050003FF`
(la mitad ALTA de Paleta RAM) es exclusiva de sprites — la mitad baja
(`0x05000000`) es de fondos. Dos paletas de 256 colores independientes,
no una compartida.

**Decisión de alcance, mismo criterio que `bg_render.c`:** implementado
`obj_render_sprite()` como pieza genérica fiel a GBATEK, probada con
datos sintéticos (sin llamador real confirmado, mismo motivo que
fondos — no se encontró `DISPCNT` todavía). Renderiza UN sprite por
llamada, con transparencia real (no pisa lo que ya había en el
framebuffer, para poder componer varios sprites llamando la función
varias veces). **Deferido a propósito:** sprites afines (rotación/
escala, bit8 de `attr0`), mosaico, modo semi-transparente/ventana OBJ,
y el compositado de prioridad entre sprites y fondos (mismo bloque
grande que el compositado multi-capa de fondos, ya deferido).

## 2026-10-19 — Compositor multi-capa: reglas de empate verificadas
## contra documentación real, cierra el bloque de "PPU" de esta fase

**Contexto:** última pieza del sexto subsistema ("PPU"): combinar los
fondos (`bg_render.c`) y los sprites (`obj_render.c`), ya implementados
por separado, en un único framebuffer respetando prioridad real de
hardware.

**Verificado contra documentación real antes de implementar** (mismo
criterio que sprites, no memoria sin chequear — hubo un resultado de
búsqueda inicial AMBIGUO que exigía confirmar con una fuente directa):
- A igual prioridad numérica entre un sprite y un fondo, **el sprite
  siempre gana** y se dibuja encima — confirmado con una cita textual
  de GBATEK ("the OBJ becomes higher priority and is displayed on top
  of that BG layer").
- Entre fondos con la misma prioridad: **BG0 > BG1 > BG2 > BG3**.
- Entre sprites con la misma prioridad: gana el de **índice OAM más
  bajo** (confirmado, no solo asumido por simetría con el orden de
  fondos).
- El color de **"backdrop"** (lo que se ve donde ningún fondo ni
  sprite cubre un píxel) es la entrada 0 de la paleta de fondos
  (`0x05000000`) — NO negro ni blanco fijo, un color real configurable.

**Algoritmo implementado** (`src/runtime/compositor.c`): de atrás
(prioridad 3) hacia adelante (prioridad 0); dentro de cada nivel,
primero los fondos en orden BG3→BG0 (para que BG0 quede encima de los
otros fondos de la misma prioridad) y DESPUÉS los sprites en orden de
índice OAM 127→0 (para que el índice más bajo quede encima de otros
sprites Y de los fondos de esa misma prioridad) — un simple
"pintor" de atrás hacia adelante con sobreescritura selectiva alcanza
para cumplir las reglas de empate exactas sin necesitar un árbol de
prioridades explícito.

**Reuso de código SIN modificar su comportamiento ya probado:**
`bg_render_text_layer()` escribe TODOS los píxeles (incluido el
sentinel de transparencia) — el compositor la llama contra un buffer
TEMPORAL propio y después copia al framebuffer real solo los píxeles
que no son el sentinel, en vez de cambiar la función en sí (que
rompería su propio test, que verifica explícitamente ese sentinel).
`obj_render_sprite()` ya tenía la semántica correcta (salta los
píxeles transparentes sin tocar el framebuffer), así que se llama
directo sobre el framebuffer real sin ningún paso intermedio.

**Alcance:** soporta los modos de video 0 (BG0-3 todos de texto) y 1
(BG0/BG1 de texto, BG2 queda sin dibujar por ser afín). Los modos 2
(ambos fondos afines) y 3-5 (bitmap) no dibujan ningún fondo todavía
— en esos modos solo se verían los sprites sobre el backdrop. Se
descartó ajustar `OBJ_VRAM_BASE` para los modos bitmap (que en
hardware real pasa a `0x06014000`): como esos modos tampoco tienen
fondo implementado, es un límite consistente y documentado, no una
inconsistencia a medio resolver.

**130/130 tests en total. Con esto el bloque de "PPU" de la Fase 4
tiene sus 4 piezas centrales (timing real, fondos, sprites,
compositado) funcionando juntas.**

## 2026-10-20 — Input: semántica invertida de KEYINPUT, nada lo llama
## todavía (loop real es Fase 5)

Séptimo subsistema, el más chico de la fase. Lo único no obvio:
`KEYINPUT` tiene bit en **0 = presionado** (GBATEK) — al revés de
cualquier API "humana" razonable. Se decidió que `input_set_keys()`
reciba la máscara intuitiva (1=presionado) y la invierta internamente
antes de escribir el registro real, en vez de forzar a cada futuro
llamador (el loop de SDL de Fase 5) a acordarse de invertir él mismo.
`input_check_irq()` implementa las dos condiciones reales de `KEYCNT`
(OR/AND) tal cual GBATEK, sin atajos.

**Deferido a propósito, consistente con el resto de la fase:** nada
llama a estas dos funciones de forma automática todavía — igual que
`timer_step()`/`dma_trigger_timing()`, son primitivas listas para el
main loop real de Fase 5, no un loop en sí. **131/131 tests en
total.**

## 2026-10-20 — EEPROM: protocolo verificado contra GBATEK, diseño
## agnóstico al tamaño real del chip (no se pudo confirmar cuál usa
## este juego)

Octavo subsistema ("guardado"). El protocolo bit-serie de EEPROM
(GBATEK "GBA Cart Backup EEPROM") se verificó contra documentación
real ANTES de escribir código — mismo criterio que sprites/
compositor. El puerto fijo (`0x0DFFFF00`-`0x0DFFFFFF`) cae DENTRO del
rango de espejo de ROM wait-state-2 que `bus.c` ya mapeaba desde el
paso "bus de memoria" — se resolvió agregando el chequeo de EEPROM
ANTES del chequeo de ese rango en `resolve()`, nunca modificando el
rango de ROM en sí.

**No se pudo confirmar si el chip real de este juego es de 512 bytes
(6 bits de dirección) o 8 KB (14 bits).** Se intentó: búsqueda directa
(sin resultado concreto) y revisar `DaBrown95/tsbodp` en GitHub (un
intento de decompilación de este juego asistido por IA) — descartado
como fuente porque el propio repo se autodescribe como experimental/
no confiable, y el CLAUDE.md prohíbe apoyarse en fuentes sin verificar.
**Decisión:** en vez de adivinar o hardcodear uno de los dos tamaños
(lo cual violaría el principio de "nunca hacer trampa para que algo
calce"), el controlador infiere el ancho real de dirección de la
cantidad real de bits que trae cada pedido (9/17=lectura, 73/81=
escritura) — exactamente lo que tendría que hacer un driver real
frente a cualquiera de los dos chips, así que es correcto sin importar
cuál termine siendo el real. Si en algún momento se confirma el chip
exacto (ej. leyendo el header real de la ROM o un driver conocido),
esto sigue funcionando sin cambios — simplemente nunca se ejercitará
la otra rama.

**Problema de diseño evitado por inspección (no por un test que
fallara):** el pedido de escritura puede llegar a 81 bits, más de lo
que entra en un `uint64_t` con margen cómodo para operar bit a bit sin
cuidado — se evitó por completo acumulando en un entero ancho,
procesando el bitstream bit por bit con un helper (`request_bit_at()`)
en su lugar. **132/132 tests en total.**

## 2026-10-20 — Audio (DMA Sound): alcance acotado a canales A/B,
## cierra la Fase 4 completa — bug real de GBATEK encontrado antes de
## escribir el test (CNT_L ignorado + persistencia de SAD)

Noveno y último subsistema. **Alcance deliberadamente acotado a DMA
Sound (canales A/B)**, no a los 4 canales PSG clásicos: el pipeline
real de audio de este juego ya se había confirmado en Fase 1
(VBlank → secuenciador → mixer → Timer1 → DMA1/DMA2 → FIFO_A/FIFO_B,
ver `docs/HARDWARE.md`), y no hay evidencia de que el juego use PSG
en ningún punto investigado hasta ahora. Implementar los 4 canales PSG
sin evidencia de uso real sería trabajo especulativo, en contra del
criterio de "una tarea por vez, con verificación" del CLAUDE.md.

**Verificado contra GBATEK antes de implementar** (mismo criterio que
sprites/EEPROM): direcciones y bits de `SOUNDCNT_H`/`SOUNDCNT_X`/
`SOUNDBIAS`/`FIFO_A`/`FIFO_B`, capacidad real del FIFO (32 bytes/8
words), y umbral real de "medio vacío" (16 bytes) que dispara la
recarga.

**Bug real de diseño encontrado y corregido ANTES de escribir un solo
test** (la verificación contra documentación, no un test fallando,
atrapó esto): la sección de GBATEK sobre "Sound DMA Transfers using
Timer/FIFO" dice dos cosas que el diseño inicial (copiado del patrón
ya usado para EEPROM) no cubría:
1. El pedido real de recarga **siempre mueve exactamente 4 words (16
   bytes), ignorando el campo de cantidad (`CNT_L`) del canal por
   completo** — no es "la cantidad que el canal diga", es un valor fijo
   de hardware.
2. La **dirección fuente (`SAD`) tiene que persistir** de un pedido de
   recarga al siguiente. El motor genérico de `dma.c` nunca escribía
   de vuelta `SAD`/`DAD` tras una transferencia (no hacía falta: el
   único uso previo de modo repeat, en `test_ppu.c`, usa `count=1` y
   el propio test reescribe la RAM en el mismo lugar antes de cada
   disparo). Sin corregir esto, cada recarga real releería siempre
   desde el mismo byte inicial — un buffer de sonido más largo que 16
   bytes nunca terminaría de reproducirse completo, silenciosamente
   mal sin que ningún test ingenuo lo detectara.

**Corrección acotada exactamente al camino que la necesita:** dentro
de la intercepción de `FIFO_A`/`FIFO_B` en `run_transfer()` (`dma.c`),
se chequea el campo de timing del canal; si es "Especial" (3 — el
único que usa el disparo real `dma_trigger_channel_if_matching()`), se
ignora `CNT_L`, se mueven exactamente `AUDIO_FIFO_REFILL_WORDS` (4)
words, y se escribe la dirección fuente avanzada de vuelta en `SAD`.
Fuera de timing "Especial" (ej. un llenado inicial completo por DMA
inmediata, patrón real de driver antes de arrancar el streaming) se
sigue respetando `CNT_L` normalmente, sin la persistencia de `SAD` (es
un pedido de una sola vez). **Deliberadamente no se generalizó** la
persistencia de `SAD`/`DAD` a todo el motor de DMA — no hay evidencia
todavía de que el modo repeat de HBlank/VBlank (usado para efectos de
scroll, no de audio) la necesite, y hacerlo sin esa evidencia sería
alcance especulativo.

**Test real de punta a punta** (`tests/runtime/test_audio.c`, nunca
llama a las funciones de `audio.c` directo salvo las dos que SON la
interfaz real con `timer.c`/el mixer): confirma el disparo real de DOS
recargas sucesivas con contenido distinto en cada una, probando que la
segunda no relee el bloque de la primera — la prueba directa de que la
persistencia de `SAD` funciona. **133/133 tests en total — con esto
los 9 subsistemas del orden de la Fase 4 (bus, IRQ/VBlank, DMA,
timers, BIOS, PPU, input, guardado, audio) están implementados y
probados, cerrando la fase (ver `docs/PROGRESS.md`).**

## 2026-10-20 — Fase 5: el código lifteado avanza instantáneo, el
## hardware solo avanza en los puntos reales donde el juego espera a
## la BIOS — `VBlankIntrWait` es el único con llamador real confirmado

**Contexto:** primera pieza de la Fase 5 ("primer frame y
jugabilidad"). Antes de escribir código hubo que resolver una decisión
de arquitectura real, no solo chica: ¿cómo se entrelaza la ejecución
de las ~390 funciones lifteadas (que corren como llamadas a C
normales, instantáneas) con el tiempo real de hardware (PPU/timers/
DMA, que necesitan avanzar en ciclos reales)?

**Decisión:** el lifter (Fase 3) nunca emitió información de costo en
ciclos por instrucción — el p-code de Ghidra que usa como entrada no
la trae de forma directamente utilizable para esto, y agregarla
retroactivamente a las ~390 funciones ya lifteadas sería una tarea
enorme fuera de alcance. Alternativa descartada: reescribir el lifter
para contar ciclos por instrucción (Opción B) — inviable sin rehacer
buena parte de la Fase 3. **Opción elegida (A):** tratar el código
lifteado como si ejecutara en tiempo cero, y avanzar el hardware real
SOLO en los puntos donde el juego real le cede el control a la BIOS
para esperar algo. Se investigó cuáles de esos puntos tienen de verdad
un llamador real en esta ROM (`tools/analysis/ghidra_scripts/
FindSwiCalls.java`, ya corrido en la Fase 4): de toda la familia
Halt/Stop/IntrWait (`swi 0x02-0x05`), **únicamente `VBlankIntrWait`
(0x05) tiene un llamador real confirmado** (`FUN_0804c8ec`, el no-op
aparente de `main()` que en realidad es este wrapper — ver "HLE de
BIOS" en `docs/HARDWARE.md`). Esto no es una limitación arbitraria: es
precisamente la confirmación de que esta arquitectura es correcta para
ESTE juego — su propio bucle principal literalmente solo usa
`VBlankIntrWait` para sincronizarse, lo que es exactamente el único
punto de sincronización que esta arquitectura necesita.

**Confirmación adicional de que esto es el diseño correcto, no un
atajo:** el slot de VBlank en la tabla real de 13 sub-handlers apunta
a `FUN_0801f680` — la función de **lógica de juego** (gestión de
"sims", 8 subsistemas) que hace avanzar la simulación un paso por
frame. Es decir, el mecanismo de hardware real (VBlank IRQ →
`_user_irq_handler` → sub-handler) **es** el mecanismo por el cual el
juego real avanza su lógica una vez por frame — `VBlankIntrWait` no es
un atajo que inventamos, es el punto de sincronización real que el
juego ya usa.

**Implementado:** `src/runtime/scheduler.c`/`scheduler.h`
(`scheduler_wait_vblank()`) + el caso `swi 0x05` en
`src/runtime/bios.c` — detalle técnico completo en
`docs/HARDWARE.md` ("Fase 5 — Scheduler real y VBlankIntrWait").

**Decisión de diseño menor, mismo criterio que la división por cero de
la BIOS (Fase 4):** NO se reproduce el cuelgue real de hardware que
pasaría si un juego llamara `VBlankIntrWait` sin haber habilitado antes
el IRQ de VBlank — sin llamador real en esta ROM que dependa de ese
comportamiento, reproducirlo fielmente solo agregaría riesgo de dejar
el runtime colgado sin ninguna señal clara de por qué.

**Hallazgo real durante el testing (no un bug de este runtime —
confirmado leyendo los bytes reales de la ROM):** `_user_irq_handler`
reescribe `IE` después de CADA despacho con una máscara fija
(`0x20F4`, en su propio literal pool de IWRAM `0x03001ce0`) que NO
incluye `VBlank`/`HBlank`/`Timer0`/`DMA0-3`/`Keypad` — tras servir
`VBlank`, `IE` queda en 0 para ese bit. El primer intento de test
(`tests/runtime/test_bios.c`) asumía que una segunda llamada a
`VBlankIntrWait` sin re-armar `IE` a mano debía volver a despachar
igual — **falló, y se investigó la causa raíz en vez de ajustar el
test para que "pasara igual"** (CLAUDE.md principio 2): se leyó el
literal pool real byte a byte desde la ROM (offset dentro del blob que
la copia DMA3 real puebla en IWRAM, ya documentado en Fase 3) y se
confirmó que es comportamiento REAL, no una falla de `scheduler.c`. El
test se corrigió para re-armar `IE` entre llamadas (lo que un juego
real también necesita hacer en algún punto de su propio código, sin
investigar todavía dónde). Detalle completo en `docs/HARDWARE.md`,
sección "Controlador de IRQ".

**133/133 tests en total** (se extendió `tests/runtime/test_bios.c`
existente en vez de agregar un test nuevo — ahora condicional a los 3
`.c` generados que necesita, mismo patrón que `test_irq`).

## 2026-10-20 — Fase 5: tabla de dispatch autogenerada (no reemplaza
## la tabla chica a mano, convive con ella)

**Contexto:** `src/runtime/dispatch.c` (el dispatcher real para saltos
indirectos) tenía desde la Fase 3 una `DISPATCH_TABLE` mantenida 100% a
mano, con **una sola entrada** (`func_0801fa28`, la VCount) — su propio
comentario de cabecera ya marcaba esto como pendiente: "todavía no hay
automatización que la genere sola a partir de symbols/functions.csv".
Sin resolver esto, cualquier intento de ejecutar código lifteado real
más allá de los pocos casos investigados a mano en Fase 3/4 (saltos
indirectos a direcciones no registradas) abortaría de inmediato.

**Decisión: NO tocar `src/runtime/dispatch.c`.** Sigue siendo la tabla
chica a mano, y la siguen usando los ~90 tests de funciones
individuales (`add_lifted_function_test(... REAL_DISPATCH)`) que solo
necesitan linkear un puñado de funciones, no las ~390 completas —
cambiar ese archivo para incluir las 390 forzaría que CADA uno de esos
~90 tests linkee los 390 `.c` de `generated/`, un cambio de alcance
mucho mayor al problema que resuelve cada uno de ellos.

**En cambio: `tools/lifter/gen_dispatch_table.py` (nuevo)** lee
`symbols/functions.csv`, chequea cuáles de esas direcciones YA tienen
un `generated/func_<dirección>.c` real, y escribe
`generated/dispatch_table.c` — una implementación COMPLETA alternativa
de `dispatch_call()` (mismo nombre de función, mismo header
`dispatch.h`, intercambiable con `dispatch.c` a nivel de link, mismo
patrón ya establecido por `dispatch_stub.c`/`dispatch_record_stub.c`).
**Este archivo de salida vive en `generated/` (gitignored) y no se
commitea** — aunque no embebe datos de la ROM en sí, es código
DERIVADO de qué funciones existen localmente en ese momento, mismo
criterio que el resto de `generated/` (CLAUDE.md principio 5); hay que
volver a correrlo cada vez que se lifteen funciones nuevas, igual que
`lift.py`/`lift_all.py`.

**Nueva función en la API: `dispatch_is_registered(addr)`** (agregada
a `dispatch.h`, implementada en las 4 variantes de `dispatch_call()`
que ya existían, incluida la nueva) — busca en la tabla SIN llamar
nada. Permite un test real y seguro de la tabla completa
(`tests/runtime/test_dispatch_table.c`) que verifica las 390
direcciones de `symbols/functions.csv` (leído en tiempo de ejecución,
nunca se desincroniza de la lista real) sin tener que EJECUTAR las 390
funciones con un `CpuState`/memoria arbitrarios — varias asumen una
pila o punteros válidos que un setup genérico no puede garantizar, y
la corrección de cada función individual ya se verifica en su propio
test de Fase 3 con el setup real que le corresponde; el alcance de
este test es solo "¿la tabla conoce esta dirección?", no "¿la función
hace lo correcto?".

**Test nuevo** (`test_dispatch_table`, condicional a que exista
`generated/dispatch_table.c`, mismo patrón `if(EXISTS)` ya usado en
todo el CMakeLists): confirma las 390/390 direcciones registradas, más
dos casos puntuales ya confirmados (VCount, `_user_irq_handler`) y una
dirección inventada que correctamente NO aparece. **134/134 tests en
total.**

## 2026-10-20 — Fase 5: primer intento real de boot completo —
## encontrado (no resuelto) el primer bloqueo real, un cuelgue dentro
## de una función sin investigar (`FUN_0804ca80`)

**Contexto:** con `VBlankIntrWait` real y la tabla de dispatch completa
ya en su lugar, se intentó por primera vez ejecutar la cadena de
arranque real de punta a punta: `func_08000000` (entry point) con el
bus/DMA/IRQ/timers/PPU/BIOS reales y las 390 funciones lifteadas
linkeadas (`tests/runtime/test_boot.c`, nuevo — exploratorio a
propósito, igual que describe el CLAUDE.md para esta fase: "corrigiendo
la primera divergencia cada vez").

**Lo que SÍ funciona, confirmado con un backtest real (gdb, ver
abajo):** la cadena completa corre de verdad hasta una profundidad
considerable sin abortar ni crashear — `func_08000000` →
`func_080000c0` → `func_080000ec` (el memcpy real ROM→IWRAM/EWRAM) →
`dispatch_call` real → `func_08025c0c` (`main`, con sus 29 funciones
reales de inicialización) → varias funciones reales encadenadas
(`func_08037c0c` → `func_08037f54` → `func_0803801c` → `func_0804ccb0`
→ `func_0804cc78`) antes de llegar al bloqueo. Esto confirma que la
arquitectura completa (bus, dispatch, BIOS, el copy-to-IWRAM real)
funciona de punta a punta para la parte que alcanzó a ejecutar.

**El bloqueo: `FUN_0804ca80` (928 líneas, nunca investigada) no
termina.** Diagnosticado adjuntando `gdb` al proceso colgado (no con un
debugger paso a paso desde el principio — más rápido para una primera
foto del problema): dos capturas de backtrace con 3 segundos de
diferencia muestran el mismo punto de la pila de llamadas, con el PC
moviéndose DENTRO de un rango acotado de líneas (572-868 del archivo
generado) que corresponde a un `goto` hacia atrás real (confirmado
leyendo el `.c` generado, no una suposición) — un loop real, no una
sucesión de llamadas distintas. El cuerpo del loop compara dos valores
de 16 bits relativos a `sp` (no registros de hardware ni memoria
mapeada) — tiene la forma de una rutina de ordenamiento/inserción
sobre datos locales de la pila, consistente con lo que `docs/HARDWARE.md`
ya tenía anotado como "sin investigar" para esta misma cadena
(`FUN_0803801c` itera `count` veces llamando a `FUN_0804ccb0`, que a su
vez llega a esta función).

**No resuelto en esta sesión — queda documentado para la próxima.**
Hipótesis sin confirmar (ninguna descartada ni asumida como cierta):
(a) un bug real en el lifter que traduce mal alguna instrucción de esta
función específica, (b) una divergencia ACUMULADA de una función
anterior en la cadena (ej. `count` en `FUN_0803801c` llega con un valor
real distinto al esperado, o un parámetro empaquetado se interpreta
mal), o (c) simplemente una rutina real grande/lenta que, con el
`count` real de esta ROM, tarda mucho más de lo que alcanzó a correr en
esta sesión (no necesariamente infinita). Investigar esto a fondo
(leer el resto de la función, decodificar los literal pools que usa en
`0x804ca9c` y `0x804cb6c`, y confirmar el valor real de `count` que
llega desde `FUN_0803801c`) es la tarea pendiente más inmediata de la
Fase 5.

**`tests/runtime/test_boot.c` queda commiteado tal cual, FALLANDO a
propósito por timeout de CTest** (`set_tests_properties(boot PROPERTIES
TIMEOUT 30)`) — un fallo real y honesto en vez de dejar que cuelgue la
suite entera en cualquier corrida futura de `ctest`, y en vez de sacar
el test del árbol para "esconder" el problema (CLAUDE.md principio 2:
nunca hacer trampa para que algo "pase"). El resto de la suite sigue en
verde (134/134); este test nuevo es el único rojo, a propósito,
documentando el estado real.

## 2026-10-20 — Fase 5: RESUELTO el cuelgue de `FUN_0804ca80` — bug
## real de hardware en `save.c` (rango angosto de puerto EEPROM),
## confirmado contra GBATEK

**Causa raíz real, no una suposición:** instrumentando el loop con
`gdb` (breakpoints por línea del `.c` generado, imprimiendo registros
reales en cada vuelta — mucho más rápido y confiable que seguir el
p-code a mano) se encontró que la dirección REAL leída dentro del loop
es `0x0D000000` (no `0xD0000000` como una primera lectura apurada del
código generado sugería — error de un dígito hex en la inspección
manual, corregido con el valor real impreso por `gdb`). Esa dirección
es un sondeo DIRECTO (no DMA) de "EEPROM lista" — EXACTAMENTE el mismo
protocolo que `save_read_port_direct()` ya implementa, pero
`save_is_eeprom_port()` solo reconocía `0x0DFFFF00`-`0x0DFFFFFF` (el
puerto "angosto").

**Verificado contra GBATEK antes de tocar código** (no se adivinó el
rango nuevo): "On carts with 16MB or smaller ROM, EEPROM can be
alternately accessed anywhere at D000000h-DFFFFFFh" — el chip EEPROM
se conecta al bit0 del bus de datos y al bit MÁS ALTO del bus de
dirección de ROM (no al resto); el decodificador de direcciones
literalmente NO mira los demás bits. **Esta ROM es de exactamente 16
MB** (`rom/baserom.gba`, 16777216 bytes — confirmado con
`os.path.getsize`), coincidiendo EXACTO con el caso "16MB o menos" que
documenta GBATEK, y el juego usa el extremo angosto de ese rango ancho
(`0x0D000000`) en vez del `0x0DFFFF00` que usan otros SDKs/juegos por
convención propia — ambos son accesos reales válidos al mismo chip, la
única diferencia es qué dirección exacta dentro del rango libre eligió
el compilador de este juego en particular.

**Corregido:** `EEPROM_PORT_BASE` en `src/runtime/save.h` pasa de
`0x0DFFFF00` a `0x0D000000` (el límite superior, `EEPROM_PORT_END` en
`0x0E000000`, no cambia). Sin romper ningún test existente:
`0x0DFFFF00` ya es un subconjunto del rango nuevo, así que
`tests/runtime/test_save.c` (que usa esa dirección angosta para sus
transferencias DMA reales) sigue pasando sin cambios.

**Resultado: el primer intento real de boot (`test_boot`) YA NO SE
CUELGA.** Avanza más allá de `FUN_0804ca80` (que en realidad era un
`VSync`/espera de EEPROM-listo perfectamente real y correcto, no un
bug de lifter ni de lógica de juego) y encuentra un bloqueo distinto,
mucho más simple de resolver: un salto a `0x03000BF0` (dirección de
IWRAM) que no está en `symbols/functions.csv` — una función real,
copiada a IWRAM por el mismo memcpy ya confirmado (ROM `0x08FDA478` →
IWRAM `0x03000000`, 5552 bytes), nunca antes descubierta por el
análisis estático (igual que `_user_irq_handler` en su momento). Su
dirección real en ROM es `0x08FDA478 + 0xBF0 = 0x08FDB068` —
pendiente: agregarla a `symbols/functions.csv` y liftearla (tarea de
Fase 1/3 clásica, no de Fase 5 en sí).

## 2026-10-20 — `FUN_03000bf0` lifteada (helper real del mixer Sappy/
## M4A), un bug real del lifter encontrado y corregido DOS veces, y un
## error real cometido y recuperado durante el proceso (transparencia
## completa, no se esconde nada)

**`FUN_03000bf0` identificada y lifteada.** Modo ARM (confirmado:
empieza EXACTO donde termina `FUN_03000b38`, 184 bytes, y el siguiente
vecino conocido es `FUN_03000c48` — sin huecos, mismo patrón contiguo
que el resto del blob IWRAM de la copia 1). Tamaño real: 88 bytes
(`0x03000c48 - 0x03000bf0`). Resultó ser un helper chico del mixer
Sappy/M4A (escribe un campo de 5 bits en 4 structs de 8 bytes
contiguos, justo antes de `FUN_03000c48`, el mixer de 1048 bytes) —
lógica de motor de sonido, no infraestructura de hardware, consistente
con estar DENTRO del mismo blob IWRAM que el resto del pipeline de
audio ya documentado.

**Para liftearla hizo falta que Ghidra tuviera una función real
definida en esa dirección de IWRAM** — no alcanza con que
`symbols/functions.csv` la liste, Ghidra necesita haberla
`disassemble()`+`createFunction()` sobre bytes reales. Nuevo script
`tools/analysis/ghidra_scripts/SeedFunctionAt.java` (ya existía de una
sesión anterior, reusado) hace esto para una dirección puntual.

**Error real cometido durante el proceso, y cómo se recuperó (sin
esconderlo):** para sembrar `0x03000BF0`, el primer intento construyó
un dump sintético de IWRAM cubriendo SOLO la copia 1 (5552 bytes desde
ROM `0x08FDA478`, el resto en cero) y lo importó con
`ImportIwramSnapshot.java` — que **reemplaza el bloque IWRAM
ENTERO**, no lo combina con lo que había. Esto borró el snapshot real
(capturado con BizHawk en una sesión de Fase 1 anterior, nunca
guardado en disco — era un archivo de scratch temporal) que cubría
OTRAS funciones IWRAM reales fuera del rango de la copia 1 (ej.
`_user_irq_handler` en `0x03001ba0`, y varias en `0x03003xxx`
pobladas por un mecanismo todavía sin identificar). Resultado:
`tools/lifter/lift_all.py` pasó de 390/390 a 371/391 (18 funciones
reales dejaron de poder re-lifterarse).

**Intento de arreglo que lo empeoró todavía más:** para recuperar una
captura REAL de IWRAM, se corrió `tools/trace/run_trace.py` (BizHawk
real, SÍ disponible en este entorno) y se consiguió un dump real de
32KB — pero al reimportarlo se usó
`tools/analysis/run_ghidra_analysis.py --overwrite --iwram-dump ...`,
que hace un **`-import` completo con `-overwrite`**: NO actualiza el
proyecto existente, lo **destruye y lo vuelve a crear desde cero**,
corriendo el auto-análisis de Ghidra de nuevo desde el principio. Esto
sobreescribió **todo** el refinamiento manual acumulado a lo largo de
las Fases 1 y 3 (decenas de `SeedFunctionAt.java` puntuales para
destinos de `BRANCHIND` resueltos a mano, correcciones de límites de
función, etc. — trabajo investigativo de varias sesiones, no
reproducible con un solo comando). Consecuencias reales, descubiertas
recién al verificar con la suite completa (no se dieron por buenas
sin probar):
1. `symbols/functions.csv` quedó SOBREESCRITO por el postScript
   `ExportFunctionsCsv.java` (327 funciones "redescubiertas" solo con
   auto-análisis, perdiendo las 391 curadas) — **recuperado con
   `git checkout -- symbols/functions.csv`** (el archivo SÍ está
   commiteado, a diferencia de `generated/`/`build/`) y volviendo a
   aplicar a mano la única adición legítima (`FUN_03000bf0`).
2. `lift_all.py` cayó a 323/391 (68 funciones reales "perdidas" de la
   vista de Ghidra, ya no reconocidas como funciones aunque los bytes
   siguieran ahí).

**Recuperación real, sin adivinar ni regenerar nada a ciegas:**
`symbols/functions.csv` (ya restaurado desde git) es la fuente de
verdad real de qué direcciones+modo son funciones reales conocidas —
no hacía falta "redescubrir" nada, solo decirle a Ghidra de nuevo
dónde ya se sabía que había una función. Script nuevo
`tools/analysis/ghidra_scripts/SeedAllFromCsv.java`: lee
`symbols/functions.csv` completo y vuelve a sembrar (disassemble +
createFunction, idempotente) cada una de las 391 entradas en una sola
corrida. Resultado: `lift_all.py` volvió a 391/391 de punta a punta.

**Verificación real post-recuperación (no se asumió que "391/391 al
generar" significara "correcto"):** al correr la suite completa con
todo recompilado, aparecieron 4 regresiones reales
(`bios`/`irq`/`test_func_03001ba0`/`test_func_0803a41c`) — **un
segundo bug real, distinto, en el fix del heurístico de `BRANCHIND`**
(ver el punto siguiente), no relacionado con el incidente de Ghidra en
sí. Encontrarlas y corregirlas ANTES de dar por cerrado este episodio
es exactamente el criterio de "nada se da por bueno sin una prueba"
del CLAUDE.md — no se commiteó nada hasta que la suite completa volvió
a estar en 134/135 verde (el único rojo es `test_boot`, que avanza más
lejos que antes, el estado esperado).

## 2026-10-20 — Heurístico de `BRANCHIND` corregido una SEGUNDA vez:
## el primer arreglo (misma fecha, más arriba) fue demasiado amplio

**El primer intento de arreglo** (quitar la condición `_is_last_op`,
dejar solo `saves_lr`) resolvió el caso real que lo motivó
(`FUN_08049968`, un retorno anticipado legítimo) pero **rompió
`_user_irq_handler` de verdad**: esa función TAMBIÉN guarda `lr` (para
su propio epílogo, más adelante), pero tiene un `BRANCHIND` ANTERIOR
que es un **despacho real** a la tabla de 13 sub-handlers (lee
`tabla[índice]` de memoria, arma un nuevo `lr` de retorno, y salta
ahí) — `saves_lr` solo no alcanza para distinguir "esto es un
`pop+bx`" de "esto es un despacho a una dirección leída de una tabla".

**Corrección precisa (sin volver al heurístico viejo, que SÍ tenía el
bug original):** nueva función `_is_stack_pop_then_branch()` en
`tools/lifter/codegen.py` — un `BRANCHIND` es un retorno real solo si,
ADEMÁS de `saves_lr`, la instrucción INMEDIATAMENTE ANTERIOR (en orden
de programa, no la última del archivo) hace un `LOAD` cuya dirección
referencia el registro `sp` en algún punto de su cómputo — el `pop`
real que puso el valor en el registro branchado. Verificado
estructuralmente en ambos casos reales antes de aplicar el cambio (no
se adivinó):
- `FUN_08049968` (retorno real): la instrucción anterior hace
  `mult_addr = sp; r0 = mem_read32(mult_addr)` — SÍ tiene `LOAD` y SÍ
  referencia `sp`.
- `_user_irq_handler` (despacho real): la instrucción anterior arma
  `push {lr}` (solo `STORE`, nunca un `LOAD`) para preparar el
  retorno DESPUÉS del sub-handler — no pasa el chequeo, clasificado
  correctamente como despacho.

**134/135 tests en total tras la corrección** (el único rojo,
`test_boot`, sigue avanzando más lejos en la cadena real de boot cada
vez que se resuelve un bloqueo — ya no es una regresión, es el
bloqueo siguiente real: un salto a `0x08027EE0` sin liftear
todavía).

## 2026-10-20 — Fase 5: 6 funciones reales más descubiertas y
## lifteadas (`discover_and_lift.py` nuevo), un segundo cluster de
## "límites mal puestos" encontrado (igual que Fase 3) y dejado para
## investigar con cuidado, no apurado

**Patrón mecánico automatizado.** Cada vez que `test_boot` avanza y
encuentra un `dispatch_call` sin resolver, hace falta: sembrar la
dirección en el proyecto de Ghidra EXISTENTE (`-process`, NUNCA
`-overwrite` — ver el incidente de la sesión anterior), consultar su
tamaño real, agregarla a `symbols/functions.csv`, liftear, y
regenerar la tabla de dispatch. `tools/lifter/discover_and_lift.py`
(nuevo) automatiza esto en un solo comando, dejando la verificación
(reconstruir + correr `test_boot`) como paso manual aparte — nunca se
asume que "liftea sin error" sea suficiente por sí solo.

**6 funciones reales descubiertas y lifteadas con este flujo:**
`0x08027ee0` (THUMB, 4 bytes — un thunk trivial "`bx lr`", default de
alguna tabla de callbacks), `0x08023f34` (THUMB, 202 bytes),
`0x0800d864`/`0x0800d890` (THUMB, 38/80 bytes, secuenciales),
`0x0800dfcc` (THUMB, 40 bytes), `0x080240ac` (THUMB, 34 bytes).
Ninguna introdujo dependencias directas nuevas sin resolver.

**Bug real encontrado por el propio flujo automatizado (no por un test
fallando): modo equivocado al sembrar `0x03003370`.** El script asumió
THUMB (el modo dominante en casi todo el código de juego), pero esta
dirección cae en la zona de IWRAM donde TODOS los vecinos confirmados
son ARM (`030033b8`, `03003424`, etc.) — Ghidra, en modo THUMB
equivocado y sin auto-análisis completo, calculó un cuerpo de 608
bytes que se comía por encima a `FUN_030033b8` (ya bien delimitada
desde Fase 3). **Encontrado por inspección antes de confiar en el
resultado** (el tamaño calculado, sumado a la dirección, superaba la
próxima función ya conocida) — se agregó un chequeo de seguridad
automático a `discover_and_lift.py` para esto exactamente (compara el
cuerpo calculado contra la próxima dirección conocida, y se niega a
agregar la entrada si hay solapamiento). Corregido re-sembrando en
modo ARM con `tools/analysis/ghidra_scripts/ReseedFunctionAt.java`
(nuevo — a diferencia de `SeedFunctionAt.java`, SIEMPRE limpia el
desensamblado existente antes de re-sembrar, necesario porque Ghidra
no pisa un desensamblado ya existente aunque esté en el modo
equivocado) y acotando por `--range-end` (igual técnica que los 6
"límites mal puestos" de Fase 3) a `030033b8`, su vecino real
inmediato — `FUN_03003370` (ARM, 72 bytes) termina con su propio
`dispatch_call()`+`return` real antes de ese límite, sin levantar
`MalformedFunctionBoundaryError` (que sí hubiera indicado un solape
real de control de flujo, no solo de dirección de memoria).

**Segundo cluster real de "límites mal puestos" encontrado — NO
resuelto todavía, a propósito.** El siguiente salto sin resolver
(`0x030034b0`) se intentó sembrar igual que los anteriores, pero
`lift.py` levantó `MalformedFunctionBoundaryError` real: un `CBRANCH`
salta hacia ATRÁS a `0x03003498`, antes del inicio declarado. Se
investigó el desensamblado CRUDO del rango completo (`ExportRawRange.java`
`03003480`-`03003600`, ya existente en el repo) en vez de adivinar un
rango más grande a ciegas: **es una rutina real de descompresión
(LZ77/RLE), con VARIOS puntos de entrada compartiendo el mismo cuerpo
(`0x03003480`, `0x03003498`, `0x030034b0`, y probablemente más),
que llama repetidamente a los MISMOS 3 lectores de bitstream
Elias-gamma ya identificados en Fase 3** (`bl 0x030033b8`/
`0x03003430`/`0x0300344c` — las funciones "mal delimitadas" originales
resultan ser, ahora se confirma, las PRIMITIVAS de bits que esta
rutina más grande usa, no un cluster aislado). Mapear correctamente
TODOS los puntos de entrada reales y el verdadero final de la rutina
es un trabajo real de investigación — como el cluster original de
Fase 3, no algo para resolver a las apuradas con el flujo mecánico
automatizado. **La entrada incorrecta (sembrada en modo ARM con un
cuerpo de 492 bytes, antes de descubrir el problema) se sacó de
`symbols/functions.csv` — no queda nada a medio resolver commiteado.**

**134/135 tests en total** (sin cambios de este episodio — el único
rojo sigue siendo `test_boot`, ahora deteniéndose en `0x030034B0`,
documentado como el siguiente paso real de investigación, no un
bloqueo mecánico más).

## 2026-10-20 — Fase 5: resuelto el cluster de descompresión —
## `entry_addr` nuevo en el lifter (un punto de entrada real puede
## empezar DENTRO de un rango exportado, no solo al principio)

**Investigación completa del cluster, con el desensamblado real (no
adivinado):** `tools/analysis/ghidra_scripts/ExportRawRange.java`
sobre `0x03003480`-`0x03003800` mostró la rutina completa. El final
real es `0x03003698` (`bx lr`, después de un `ldmia sp!,{...,lr}` que
restaura el banco completo de registros — la función siguiente,
genuina y sin relación, arranca recién en `0x030036d0` con su propio
prólogo `stmdb sp!,{...}`). `0x03003480` en sí mismo no es una función
nueva: es exactamente el mismo `bx lr` compartido que ya usan las 3
funciones "mal delimitadas" de Fase 3 como su propio final (su
`--range-end` YA apunta ahí) — confirma que esas 3 son la pieza de
bits de ESTA rutina de descompresión más grande, no algo aparte.

**El verdadero problema: `0x030034b0` (el único punto de entrada real
llamado desde afuera, confirmado por `grep` — nada más en
`generated/*.c` referencia ningún otro punto de este rango) salta
hacia ATRÁS, dentro de su propio flujo, a direcciones ANTERIORES a sí
mismo** (`0x03003498`, y más atrás todavía a `0x03003484`) — ninguna
de las dos es un punto de entrada real por sí sola (nada externo las
llama), son simples etiquetas de loop internas de la MISMA rutina.
Esto es distinto del patrón original de Fase 3 (ahí, cada una de las 3
funciones tenía su PROPIO flujo interno autocontenido, sin saltar
antes de su propio inicio) — acá hace falta que el RANGO exportado
arranque antes (`0x03003484`) de donde la ejecución real empieza
(`0x030034b0`) para que esos saltos reales hacia atrás no disparen
`MalformedFunctionBoundaryError` (que es real, no un límite mal
puesto).

**Extensión nueva y bien justificada del lifter (no un parche): `entry_addr`
en `FunctionLifter` (`tools/lifter/codegen.py`) + `--range-start` en
`tools/lifter/lift.py`.** Cuando el punto de entrada real (lo que
`dispatch_call()`/`symbols/functions.csv` necesitan) es DISTINTO del
primer byte del rango que hace falta pedirle a Ghidra, la función C
generada arranca con un `goto L_<entry_addr>;` sintético que salta
directo ahí, dejando el preámbulo intermedio (`0x03003484`-`0x030034ac`
en este caso) como código presente pero NUNCA ejecutado en una llamada
nueva desde afuera — solo alcanzable más adelante vía los `goto` reales
hacia atrás del propio código, exactamente como ya ejecutaría el
hardware real. Saltar sobre declaraciones de variables con
inicializador (no VLA) es C válido — mismo principio ya usado en
`dma.c`/`bus.c` para el patrón "goto after_transfer". **`lift_all.py`
actualizado:** `RANGE_OVERRIDES` ahora guarda `(range_start, range_end)`
por entrada (antes solo `range_end`, con `range_start` siempre igual a
la dirección) — las 6 entradas originales de Fase 3 quedan con
`range_start == direccion` (sin cambio de comportamiento, verificado
con sus propios tests).

**`FUN_030034b0` lifteada** (`--range-start 03003484 --range-end
03003698`): 488 bytes reales desde el punto de entrada. Compila
limpio, ninguna dependencia nueva sin resolver (solo llama a las 3
primitivas de bits ya conocidas). `lift_all.py` vuelve a 399/399 de
punta a punta; **134/135 tests, sin regresiones** (los 6 tests de
funciones del cluster original de Fase 3 — `030033b8`/`03003430`/
`0300344c`/`08000334`/`080003ac`/`080003c8` — siguen pasando sin
cambios, confirmando que el refactor de `RANGE_OVERRIDES` a tuplas no
rompió nada existente). `test_boot` avanza más allá de `0x030034B0` y
se detiene en un bloqueo nuevo, simple (`0x08024190`).

## 2026-10-21 — Fase 5: cuatro bugs reales arreglados y verificados
## (hook de sincronización en medio de un loop, corrupción de registros
## por una interrupción simulada, `return` espurio en BRANCHIND,
## modo ARM/THUMB mal puesto en `_user_irq_handler`) — sesión larga,
## investigación con BizHawk real como referencia

Continuación mecánica de Fase 5 (discover_and_lift.py) hasta 0x0801f970
— ahí el flujo mecánico se detuvo porque dio con un **cuelgue real, no
una dirección sin resolver**. Lo que sigue es la investigación completa
de ese cuelgue, hecha con cuidado (no forzada) porque tocó el núcleo de
cómo nuestro modelo sincroniza tiempo de hardware con código lifteado.

**Hallazgo 1 — `FUN_0801f970` es un segundo "esperar VBlank", paralelo
al de la BIOS, que el único punto de sincronización existente
(`scheduler_wait_vblank()`, enganchado solo a `swi 0x05`) no cubre.**
Investigado con evidencia cruzada (igual criterio que los handlers de
IRQ ya confirmados en Fase 1): limpia bit0 de un flags-word de software
en IWRAM `0x03001da0` y hace polling de ese mismo bit — el bit que el
handler real de VBlank (`FUN_0801f680`) de verdad pone en 1 (confirmado
leyendo su literal pool completo, no solo los primeros bytes: ORea bit
0x1 en `0x03001da0` justo al lado de su ACK real a `REG_IF` y su OR
real al `INTR_CHECK` de la BIOS en `0x03007ff8`) — la MISMA convención
de bits ya confirmada para VCount/HBlank/Timer0/Timer3. Como esta
función es llamada DIRECTO por otro código lifteado (no vía
`dispatch_call`, el lifter resuelve un `bl` a una dirección ya conocida
como llamada C directa), el hook de BIOS nunca la ve.

**Fix 1 — segundo punto de sincronización, vía un hook liviano, sin
forzar `scheduler.c`/`ppu.c` sobre tests que no lo necesitan.**
`scheduler_is_wait_primitive()`/`scheduler_presync_if_wait_primitive()`
(`src/runtime/scheduler.c`) registran direcciones conocidas de "esperar
una interrupción ya ocurrida"; un nuevo módulo chico y sin dependencias
pesadas, `src/runtime/dispatch_hook.c`/`.h` (mismo patrón que
`bios_set_vblank_wait_hook`), desacopla `generated/dispatch_table.c`
(que SÍ necesita llamar al hook) de tener que linkear `scheduler.c`
completo — solo `test_boot.c` lo registra de verdad
(`dispatch_set_presync_hook(scheduler_presync_if_wait_primitive)`);
`test_dispatch_table` queda con el hook en `NULL`, sin costo. Nuevo
parámetro `presync_addrs` en `FunctionLifter`/`lift.py --presync-at`
(`tools/lifter/codegen.py`): **el presync va en la dirección del
CHEQUEO del bit (la etiqueta del loop, `0x0801f980`), nunca en el
inicio de la función** — la función primero LIMPIA su propio flag
pendiente (de una espera anterior) y recién después hace polling; poner
el presync antes de esa limpieza dejaría el bit prendido por el IRQ
real para que la propia función lo apague sin haberlo visto nunca.

**Hallazgo 2 (encontrado al verificar el Fix 1 con gdb) — el presync
corrompía registros del código interrumpido.** El hook corre el IRQ
real DENTRO del mismo `CpuState` que el loop de `FUN_0801f970` todavía
está usando (`r3`, seteado como constante ANTES de entrar al loop, para
comparar contra el bit en cada vuelta) — el handler de IRQ usa `r0-r3`
libremente, como cualquier código real. En hardware real esto nunca
pasa: una interrupción asíncrona preserva el contexto completo del
código interrumpido automáticamente (banking de CPU + el push/pop
propio del handler) — muy distinto de un `swi` real (sí puede destruir
`r0-r3`/`r12`, es la convención real de llamada, por eso
`scheduler_wait_vblank()` en sí NO necesita este guardado para el
camino de `bios_set_vblank_wait_hook`). **Fix 2:** guardar y restaurar
el `CpuState` completo alrededor de la llamada al scheduler, específico
a `scheduler_presync_if_wait_primitive()` (no al `scheduler_wait_vblank`
genérico) — los efectos en MEMORIA (el bit en `0x03001da0`, IE, etc.)
siguen persistiendo normalmente, solo los registros del código
interrumpido quedan protegidos. Confirmado con gdb: la primera llamada
al loop ya sale correctamente en una sola iteración tras este fix.

**Hallazgo 3 — un `return;` espurio en el lifter dejaba código real ya
traducido como inalcanzable.** Con los fixes 1 y 2, la función sigue
atascada en una SEGUNDA invocación (la misma `FUN_0801f970`, llamada
dos veces seguidas desde `FUN_0803961c`) porque las 3 interrupciones
recién habilitadas (VBlank+VCount+Timer1) se sirven en la misma vuelta
de reloj y dejan `IE=0` sin que nada lo restaure. Investigando
`_user_irq_handler` (`0x03001ba0`) se encontró que su `BRANCHIND` de
despacho genuino (comentado desde Fase 5 temprana como el caso real que
justificó `_is_stack_pop_then_branch()`) generaba
`dispatch_call(...); return;` — el `return;` de más. Un despacho
genuino (`bx` a una dirección leída de tabla, no un `pop{pc}`) es, en
la práctica, una LLAMADA que sí vuelve (el `lr` fue guardado en pila
ANTES, el sub-handler hace su propio `pop{pc}` que retoma la ejecución
JUSTO DESPUÉS de este punto) — `dispatch_call()` ya ejecuta
sincrónicamente el sub-handler completo antes de seguir, así que dejar
caer el flujo a la instrucción siguiente (igual que `CALLIND`) es lo
correcto. **Fix 3:** sacar ese `return;` en `tools/lifter/codegen.py`.
Confirmado con el archivo generado: había 174 líneas de código YA
TRADUCIDO después del punto de corte, nunca alcanzable — incluida,
parcialmente, la restauración real.

**Hallazgo 4 — el tamaño registrado de `_user_irq_handler` (318 bytes)
estaba mal: la cola real (296 bytes) estaba analizada en el MODO
EQUIVOCADO.** Verificado contra BizHawk real (`tools/trace/ie_probe.lua`,
nuevo: usa `event.onmemorywrite`/`event.onmemoryexecute` — la API real
expuesta por esta versión de BizHawk, no `memory.registerwrite/exec`
que no existe acá) con `event.onmemorywrite` + `emu.getregisters()`
para capturar el PC real de cada escritura a `IE`: el juego real
restaura `IE` al valor completo (`0x15`) inmediatamente después de
apagar el bit servido — nuestra traducción nunca lo hacía. Con el Fix 3
aplicado, el c-code SÍ llegaba hasta esa zona (`0x03001ca0`-`0x03001cc8`)
pero generaba código sin sentido (`r0=r0&r0` repetido, saltos a
direcciones que no correspondían). Confirmado con un volcado crudo de
palabras (`DumpDwords.java`, nuevo) que esa dirección es
`0xE8BD4000` = `pop {lr}` ARM real, no lo que el análisis (heredado de
una sesión anterior) tenía como THUMB. Re-sembrado en modo ARM
(`ReseedFunctionAt.java`, ya existente) + `--range-end 03001cc8` (el
`bx lr` real, el verdadero final): el c-code resultante SÍ tiene la
restauración real (`ldmia sp!,{r0,r1,r2,r3,lr}` seguido de
`strh r2,[r3,#0x0]` — exactamente el PC observado en BizHawk,
`0x03001CC0`, con el offset de pipeline ARM de +8 ya conocido).
**`symbols/functions.csv` corregido: 296 bytes, no 318.**
`RANGE_OVERRIDES` en `tools/lifter/lift_all.py` ahora incluye
`0x03001ba0: (0x03001ba0, 0x03001cc8)`.

**Efecto colateral correcto, no una regresión:** `tests/runtime/
test_func_03001ba0.c` empezó a fallar (esperaba `IME=1` al final, con
`IME` nunca inicializado antes de la llamada) — el código real
RESTAURA `IME` al valor que tenía al entrar, y `IME=0` nunca sería un
estado real alcanzable (`irq_pending()` exige `IME&1` para siquiera
invocar el handler). Corregido el test para setear `IME=1` antes de
llamar, documentando por qué. **134/134 tests, 0 regresiones reales**
tras los 4 fixes.

**Con los 4 fixes, `test_boot` avanza mucho más lejos: llega hasta
`swi 0x05` (VBlankIntrWait) REAL, dentro del loop principal de
`main()`, sirviendo VBlank de verdad a través de la cadena completa de
dispatch** (confirmado con gdb: `bounded_vblank_wait` → `bios_swi` →
`scheduler_wait_vblank` → `irq_service` → `_user_irq_handler` →
`FUN_0801f680` real). Se sigue el flujo mecánico de
`discover_and_lift.py` por 8 funciones más (`0802401c`, `080240d4`,
`08037c5c`, `080412b0`, `080412bc`, `080498a0`, `08037ed4`, `030009b0`
— todas chicas, sin incidentes) hasta un nuevo bloqueo real: `func_030009b0`
(dentro de la cadena de audio llamada desde `FUN_0801f680`) hace un `bl`
cuyo target resuelto por Ghidra es `0x030004da` — una dirección que,
decodificada bit a bit (`DumpHalfwords.java`, nuevo), cae A MITAD de
una instrucción ARM coherente (`stmdbne sp!,{lr}`, parte de una función
ARM real que empieza en `0x030004b4`). El destino correcto casi
seguro es `0x030004b4` mismo (38 bytes antes) — sugiere que Ghidra no
fusionó correctamente un idiom de "BL Thumb largo" (dos
medias-instrucciones de 16 bits) sin el analizador de constantes
completo (`-noanalysis`, usado en todos los scripts de `tools/lifter/`
para no tocar el proyecto). Se probó un analizador acotado por rango,
no destructivo (`AnalyzeRange.java`, nuevo: `AutoAnalysisManager.
reAnalyzeAll()` sobre un `AddressSet` chico, no todo el binario), sin
resolverlo todavía. **`symbols/functions.csv` quedó limpio** (la
entrada provisional de `0x030004da` que se había agregado para
investigar se sacó antes de terminar la sesión) — este es el próximo
paso real de investigación, no un bloqueo mecánico más.

**134/134 tests** (test_boot sigue siendo el único rojo por diseño,
ahora deteniéndose mucho más adentro del juego real que al principio de
esta sesión).

## 2026-10-21 (continuación) — `0x030004da` resuelto: no era un `BL`
## sin fusionar, es una rutina de audio compartida con múltiples
## puntos de entrada, alcanzada por SALTO INDIRECTO (no `bl` fijo)

El bloqueo de `0x030004da` se investigó hasta el fondo. Lo que parecía
un "par BL Thumb de 32 bits sin fusionar" resultó ser otra cosa: la
instrucción real en `func_030009b0` es un simple `b 0x030004da`
(branch incondicional de 16 bits, confirmado reproduciblemente con
`ExportRawRange.java` tras limpiar y re-sembrar la zona en THUMB desde
cero) — **no un `bl`, un `b`.** `FUN_030004da` es una función THUMB
real y bien delimitada de 10 bytes (`add r5,r7,r2` / una instrucción
rara / `asr r7,r5,#0x4` / `mov r0,#0x88` / `b 0x03000024`), lifteada y
agregada a `symbols/functions.csv`.

**La instrucción rara del medio (`bl #0xe3c`, decodificación confirmada
bit a bit: `0xFF1E` tiene el patrón real de BL_lo, `11111xxxxxxxxxxx`)
es un BL_lo real SIN su BL_hi correspondiente** — no fusionado porque,
en este camino de ejecución, nunca se ejecuta (se llega aquí por un
`b` directo, saltándose donde debería estar el BL_hi). El lifter lo
traduce fielmente como manda el hardware real: `temp = lr_actual +
(offset_lo<<1)`, usando el valor de LR que YA estaba ahí, sin importar
su origen — confirmado que esto es la traducción correcta (no un bug),
rastreando el LR real con gdb: **`func_03000c48` (el mixer de audio,
1048 bytes) NO llama con un `bl` de dirección fija — llama por SALTO
INDIRECTO** (`mov lr,pc` / `bx r6`, el idiom ARM clásico pre-BLX para
llamar a una dirección en un registro, típicamente una tabla de
function-pointers de "voces"/canales de audio). El `lr` que esa
llamada deja (`0x03000DE0`, confirmado con gdb: `cpu->lr` al entrar a
`FUN_030004da` es exactamente ese valor) sumado al offset fijo de la
instrucción (`0xe3c`) da `0x03001C1C` — **una dirección que cae en
medio del código de `_user_irq_handler`** (en su cadena de chequeos de
prioridad, no un punto de entrada obvio).

**No resuelto del todo — queda como hipótesis fuerte, no confirmada:**
esto sería OTRO caso de rutina real con múltiples puntos de entrada
compartidos (mismo patrón que el cluster de descompresión y
`FUN_0801f7d6`), donde el mixer de audio reutiliza deliberadamente una
sub-parte del código de `_user_irq_handler` por sus efectos
matemáticos/de registro, no por su propósito original de servir una
interrupción — un patrón de reutilización extrema de código, coherente
con el estilo ya visto en esta ROM, pero sorprendente (el audio
tocando código de IRQ no es intuitivo) y sin confirmar con una segunda
fuente de evidencia independiente todavía. **Confirmarlo de verdad
requeriría mapear la tabla completa de function-pointers que usa el
`bx r6` del mixer** (encontrar TODAS las "voces" que saltan a rutinas
de esta familia, no solo la que alcanzamos en esta ejecución
particular de `test_boot`) — trabajo de investigación de la misma
escala que el resto de esta sesión, dejado para una sesión futura con
tiempo dedicado. **`symbols/functions.csv` tiene `FUN_030004da`
agregada** (es una traducción correcta y verificada en sí misma); no
se agregó nada para `0x03001C1C` — eso queda pendiente.

**134/134 tests siguen en verde.** `test_boot` avanza hasta este punto
(un paso más adentro de la cadena de audio real que antes) y se
detiene ahí, documentado como el siguiente paso real de investigación.

## 2026-10-21 (continuación) — `0x03001C1C` confirmado: código real
## compartido entre audio e IRQ, pero `test_boot` lo alcanza con
## contexto equivocado — LÍMITE REAL de la arquitectura de timing
## ya documentada, no un bug nuevo

Se mapeó la tabla completa de function-pointers del mixer de audio
(`FUN_03000c48`, cargada vía el literal `0x03001078` → `0x08D6F4A4`,
confirmado idéntico en Ghidra y en nuestra ejecución real con gdb): 16
entradas reales de 4 bytes (64 bytes), agrupadas en 2 bloques de 8
"slots" — después de la entrada 15 el contenido es literalmente un
string de metadata RCS/CVS (`$Id: ...`) de una librería de audio
comercial, confirmando que la tabla termina exactamente ahí. El índice
real se calcula como la SUMA de dos bytes de la estructura del canal
(`struct[0x20] + struct[0x21]`) — confirmado con gdb: `8 + 0 = 8`,
exactamente el slot que alcanza `0x030009b0`.

**Se siguió la cadena de saltos de OTRA voz (slot 0, `0x03000728`) para
comparar:** `0x03000728` → `0x03000252` → `0x030005f2` → `0x03000aae`
(`pop {...,pc}` real, retorno normal) — **ninguna instrucción `bl`
rara, ningún salto hacia código de IRQ.** Esto confirma que el patrón
extraño es específico del slot 8, no un mecanismo genérico de todas
las voces.

**Verificado contra BizHawk real con una herramienta nueva
(`tools/trace/exec_probe.lua`, instrumenta `event.onmemoryexecute` para
confirmar si una dirección es alcanzada de verdad durante el
arranque):** el juego real **NUNCA ejecuta `0x03001C1C`, `0x030004da`
NI `0x030009b0`** en los primeros 40 frames — ni siquiera llega al
punto del mixer donde se carga `r6` desde la tabla (`0x03000d08`).
**Confirmado con otra herramienta nueva (`tools/trace/mem_probe.lua`,
vuelca memoria real tras N frames):** la estructura del canal 0 está
completamente en CERO (silencio) tras 25 frames reales, y **recién
tras 300 frames reales el canal 0 se activa** (con datos reales de un
sonido) — pero **nunca el slot 8**, ni en 300 frames.

**Conclusión: esto es la misma limitación de timing ya documentada
(código lifteado ejecuta instantáneo, sin costo de ciclos) manifestada
de una forma nueva, no un bug de traducción.** La lógica de juego que
decide "reproducir el sonido/voz 8" corre sin relación al paso real
del tiempo en nuestro modelo — `test_boot` llega a esa decisión en su
primer VBlank real, mientras que el juego real tardaría muchísimos
frames reales (más de los que alcanzamos a probar) en llegar al mismo
punto, si es que ese slot específico se usa en algún momento normal del
juego. Se lifteó `FUN_03001c1c` igual (mismo mecanismo que el cluster
de descompresión: `entry_addr`/`--range-start` apuntando dentro del
rango ya conocido de `_user_irq_handler`, en `tools/lifter/
lift_all.py`) — es una traducción fiel y correcta de código real, no
descartable. **Seguirla hasta su conclusión natural confirma el límite
real:** el código, al ejecutarse con `r1` heredado del contexto de
audio (no el `IE&IF` real de una interrupción genuina), calcula un
índice inválido en la tabla real de sub-handlers (`0x03004290`) y
termina en `dispatch_call(0x0)` — un salto a NULL, un callejón sin
salida genuino, confirmado con gdb que ocurre exactamente en el punto
de lectura de esa tabla dentro de `FUN_03001c1c`.

**Esto es el límite práctico real de `test_boot` con la arquitectura
actual** (sin modelar ciclos de CPU, decisión ya tomada y documentada
en Fase 5): avanzar más allá requeriría la misma decisión de
arquitectura mayor ya identificada antes (agregar algún costo
aproximado de ciclos, o cambiar cómo avanza el tiempo entre llamadas),
no otro bug puntual para corregir. **134/134 tests, 0 regresiones.**
Herramientas nuevas reutilizables: `tools/trace/exec_probe.lua`
(confirma si una dirección se ejecuta de verdad durante N frames
reales) y `tools/trace/mem_probe.lua` (vuelca memoria real tras N
frames) — ambas usan la API correcta de esta versión de BizHawk
(`event.onmemoryexecute`, `emu.frameadvance`/`memory.readbyterange`).

## 2026-10-21 (continuación) — Se implementó el modelo de ciclos de CPU
## (contador global + costo por p-code + `scheduler_tick()`) — infraestructura
## completa y verificada, pero expone un límite PRÁCTICO nuevo y más profundo
## en `test_boot` (no resuelve el anterior, lo reemplaza por uno distinto)

Implementada la decisión de arquitectura identificada en la entrada
anterior: un costo aproximado de ciclos de CPU para que la lógica de
juego lifteada avance a un ritmo relacionado con el tiempo real de
hardware, en vez de ejecutar instantáneo. Diseño completo en el plan
aprobado (`tools/lifter/codegen.py`, `src/runtime/scheduler.c`) — resumen:

- **`g_cpu_cycles`** (uint64_t global, NO campo de `CpuState` — ver
  razón en el plan: dos lugares del código hacen `CpuState saved =
  *cpu; ...; *cpu = saved;` para simular banking de interrupción, y
  eso revertiría un contador que viviera ahí) vive en
  `src/runtime/cycle_hook.{h,c}` (nuevo módulo, mismo patrón que
  `dispatch_hook.c`), junto a un hook `g_cycle_tick_hook` (NULL por
  defecto — sin costo para los ~120 tests de función individual que no
  lo registran).
- **`estimate_cycles(insn)`** en `codegen.py`: deriva el costo del
  p-code de cada instrucción (conteo de `LOAD`/`STORE`/`INT_MULT` +
  varnodes `RAM` como lectura de literal pool), NO del mnemónico —
  mismo motivo que ya mordió a este proyecto con SWI (sufijos
  condicionales ARM/Thumb). Nunca lanza `UnsupportedOpcodeError`:
  adivinar el costo es el objetivo, no un traductor estricto.
- **`cycle_tick(cpu)`** se emite después de cada label de
  `branch_target` (ya cubre todo back-edge/loop real, ~3.5 labels por
  función medido en el corpus) — suficiente sin instrumentar cada
  instrucción.
- **`scheduler_tick(cpu)`** (nuevo, `src/runtime/scheduler.c`): tercer
  punto de sincronización (los otros dos: `scheduler_wait_vblank()`
  explícito vía swi 0x05, y `scheduler_presync_if_wait_primitive()`
  para las direcciones de polling ya conocidas) — este lo llama
  `cycle_hook.h` desde CUALQUIER label de CUALQUIER función cuando
  `g_cpu_cycles` se adelanta a `g_hw_cycles` (nuevo contador de
  hardware-ya-simulado). Snapshot del objetivo ANTES del loop (un
  handler de IRQ servido adentro también suma a `g_cpu_cycles`, sin el
  snapshot el loop perseguiría una cola infinita), guarda de reentrada
  compartida con `scheduler_wait_vblank()` (`g_advancing`), y
  save/restore completo de `CpuState` alrededor del avance (misma
  justificación que `scheduler_presync_if_wait_primitive`: simula el
  banking automático de una interrupción asíncrona real, que ahora
  puede "llegar" en cualquier label, no solo en 1 dirección conocida).
  `advance_one_line()` se extrajo como helper compartido entre ambos
  mecanismos.
- Se cobran también ciclos de **CpuSet/CpuFastSet** (`bios.c`,
  GBATEK: 2/3/4 ciclos por unidad según halfword/word/fast) y de
  **DMA** (`dma.c`: 2 + 2×count) — sin esto, una pantalla de carga
  típica (CpuFastSet/DMA sobre buffers grandes) seguiría siendo gratis
  en términos de ciclos, justo el caso que este modelo busca evitar.
- **`tests/runtime/test_scheduler.c`** (nuevo): 4 casos contra
  hardware real (bus/ppu/timer/irq) — camino rápido, avance básico,
  preservación de contexto durante un IRQ real servido DESDE ADENTRO
  del loop de `scheduler_tick()` (mismo patrón que `test_irq.c`), e
  invariante de sincronización post-`scheduler_wait_vblank()`. No
  incluye un test sintético de reentrada de `scheduler_tick()`: la
  única forma de producirla de verdad requiere que código lifteado
  llame `cycle_tick()` dentro de un handler de IRQ ya en curso —
  mecanismo real una vez el tick está conectado, no fabricable sin él.

**Verificación incremental con compuerta en cada paso** (los 10 pasos
del plan): cada uno dejó `ctest` con el mismo N (o N+1 en el paso que
agrega `test_scheduler`) tests pasando, y la salida de `test_boot`
byte-idéntica hasta registrar el hook — confirmando por separado "¿se
rompió la regeneración de 428 funciones?" de "¿el modelo de ciclos hace
lo que debería?". Las 428 funciones se re-lifteron dos veces (conteo
de ciclos sin tick, después con tick) — ambas veces 428/428 sin errores
de traducción. **135/136 tests pasando, 0 regresiones** (el único
"fallo" es `boot`, ver abajo).

**`test_boot` ahora llega a un punto NUEVO y MÁS PROFUNDO, no al mismo
límite que antes (`dispatch_call(0x0)` en `0x03001c1c`/"voz 8").** Con
el hook de ciclos registrado, el juego real NUNCA llega a ese salto a
NULL en 120s reales (el `TIMEOUT` de `ctest`, subido de 30 a 120 —
tampoco alcanza). Investigado con gdb (adjuntando a un `test_boot`
corriendo, tanto en build Debug como en un build Release aparte
`build_release/` armado solo para descartar que fuera lentitud de
Debug — **se descartó: el mismo comportamiento ocurre en Release**) y
con instrumentación temporal de timing (reseteada, no commiteada): el
proceso está haciendo progreso real (no es un loop sin avance de
hardware), pero `scheduler_wait_vblank()` se está invocando un número
MUY grande de veces seguidas (miles en segundos, sin llegar nunca al
primer `VBlankIntrWait` explícito del loop principal de `main()`) desde
la cadena real `func_08027e44` (logica de frame) → `func_08023f34` (el
"mixer" de audio ya identificado) → `func_080393fc` → `func_0804ccf4`
(trampolín de salto indirecto real) → `func_0803961c` (loop acotado de
~8 iteraciones real, 2 llamadas a `FUN_0801f970`/vuelta — bounded, no
es el problema en sí) → `FUN_0801f970` (primitiva de espera) →
presync → `scheduler_wait_vblank()`. `func_0803961c` en sí está
acotado; el nivel que lo llama repetidamente sin terminar (dentro de
`func_08023f34` o un nivel superior aún no identificado) no se
investigó más a fondo esta sesión — requiere su propia investigación
(trazar por qué esa llamada se repite tantas veces: ¿un loop real de
N voces con N grande, o un loop que debería terminar según algún
estado que nuestro modelo de ciclos todavía no hace avanzar
correctamente?).

**Conclusión:** el modelo de ciclos de CPU está implementado,
verificado y es correcto en sus propios términos (los 10 pasos del
plan, con tests dedicados) — cambió genuinamente el comportamiento de
`test_boot` (ya no llega al mismo `dispatch_call(0x0)` de antes), pero
no lo desbloqueó: movió la primera divergencia real a un punto distinto
y más profundo dentro del mismo subsistema de audio, que queda como
investigación separada y explícitamente pendiente (ver
`docs/PROGRESS.md`) en vez de forzarse en la misma sesión. **No se tocó
`tests/golden/` ni se relajó ningún test para que esto "pasara"** —
`boot` queda documentado como fallando por timeout, con la causa
entendida hasta donde se investigó.

## 2026-10-21 (continuación) — Investigación a fondo del bloqueo nuevo de
## `test_boot`: UN bug real encontrado y corregido (sobrecarga de ciclos en
## el refill de DMA Sound), y la causa raíz REAL identificada (no resuelta:
## `FUN_0801f970` espera una condición que esta sesión no satisface)

Continuación inmediata de la entrada anterior, a pedido explícito del
usuario ("investigar ahora"). Se descartaron sistemáticamente,
instrumentando con gdb en vivo (adjuntando a `test_boot` corriendo,
sin modificar su comportamiento), tres hipótesis antes de llegar a la
real:

1. **¿Es un loop sin cota en el mixer de audio (`func_08023f34`)?**
   Descartado leyendo el .c generado completo: su único loop interno
   es de 5 iteraciones fijas (`func_08024190`, sin esperas), y llama a
   `func_080393fc` (que termina en `func_0803961c`, la rutina ya
   conocida) **UNA SOLA VEZ** por invocación. `func_0803961c` en sí
   tiene un loop acotado real de ~8 iteraciones (confirmado: `r4` parte
   de `0x10`, decrementa de a 2). Ninguno de los dos es el origen de
   las "miles de llamadas".
2. **¿Hay un bug real en una tabla/loop de inicialización
   (`func_08049968`, ~1024 iteraciones) que haga explotar los ciclos?**
   Descartado: su cota (`0x3ff`=1023) es una constante real de ROM, un
   loop de llenado de tabla (seno/coseno) perfectamente normal y
   barato.
3. **¿Hay un bug REAL de sobrecarga de ciclos?** **SÍ — encontrado y
   corregido.** Instrumentando temporalmente (`fprintf` condicional,
   sacado después) los 3 lugares de `src/runtime/dma.c` que cobran
   ciclos, apareció un patrón: `DMA: count=16384` repitiéndose sin
   parar. Rastreado con gdb hasta `audio_on_timer_overflow()` (TM0,
   driver real de DMA Sound) → `dma_trigger_channel_if_matching(1, 3u)`
   (el camino de "FIFO medio vacío", disparado por HARDWARE — el propio
   desborde del timer — no por ninguna instrucción de CPU). GBATEK es
   explícito: ese camino **SIEMPRE** mueve exactamente 4 words, **el
   campo `count` de `CNT_L` es irrelevante ahí** (puede traer basura de
   un uso previo del canal) — y `run_transfer()` YA sabía esto para la
   lógica de transferencia real (rama `timing==3u` usa
   `AUDIO_FIFO_REFILL_WORDS`, no `count`), **pero el cobro de ciclos
   que se agregó esta sesión (ver entrada anterior) se calculaba ANTES
   de esa rama, usando siempre el `count` crudo.** Como esto se
   dispara hasta 1232 veces por línea de PPU (prescaler 0 de TM0), el
   error amplificaba el costo real (~10 ciclos) por ~3277x, en cada
   desborde — explicando una explosión de miles de millones de ciclos
   en segundos reales. **Corregido:** el costo ahora usa
   `AUDIO_FIFO_REFILL_WORDS` en esa rama especial, nunca el `count`
   crudo.

**Segundo bug real relacionado, encontrado al verificar la corrección
anterior con gdb (comparando `g_cpu_cycles` vs `g_hw_cycles` en vivo):
el modelo cobraba ciclos de CPU por transferencias de DMA disparadas
por HARDWARE (timer/VBlank/HBlank), no solo por CPU.** Esto crea una
retroalimentación real: avanzar hardware (`advance_one_line()`) puede
disparar un DMA (vía `dma_trigger_timing()`/
`dma_trigger_channel_if_matching()`, llamadas desde `ppu.c`/`audio.c`
DENTRO del propio avance), y si ESE disparo también cobra
`g_cpu_cycles`, el propio mecanismo que paga la deuda de ciclos genera
MÁS deuda de la que pagó. **Corregido:** `run_transfer()` ahora recibe
un parámetro `charge_cpu_cycles` — verdadero solo desde
`dma_notify_cnt_write()` (una escritura REAL de CPU a `DMAxCNT_H`,
timing inmediato), falso desde `dma_trigger_timing()` y
`dma_trigger_channel_if_matching()` (disparos de HARDWARE, ya
reflejados en el reloj fijo de `g_hw_cycles` vía
`PPU_CYCLES_PER_LINE`). Verificado con gdb tras el fix: `g_cpu_cycles`
y `g_hw_cycles` quedan prácticamente iguales entre sí en todo momento
(confirmado: 385.586.568 vs 385.652.960 en una muestra, 4.174.311.915
vs 4.174.455.824 en otra 60s después) — **el modelo converge
correctamente, no diverge.** **135/136 tests, 0 regresiones** (gate
re-verificado tras el fix).

**Con ambos bugs corregidos, `test_boot` TODAVÍA cuelga — pero ahora
se identificó la causa raíz REAL, y no es ninguna de las anteriores:**
`g_cpu_cycles` sigue creciendo de forma acotada y consistente (~60M
ciclos/seg de wall-clock real, sin acelerarse ni divergir), lo cual
por sí solo seria "simulación legítima pero lenta" — **pero contando
cuántas veces se repite el loop de polling interno de
`FUN_0801f970`** (breakpoint real en `func_0801f970.c:53`, contador en
vivo): más de 4000 repeticiones en 25 segundos reales, cada una
gastando EXACTAMENTE ~280896 ciclos (un VBlank completo) — es decir,
`FUN_0801f970` está esperando una condición que **nunca se cumple**,
no corriendo lento. Leyendo el .c generado completo:
`FUN_0801f970` lee un puntero fijo de literal pool (`0x801f990`) y una
máscara fija (`0x801f994`, valor real `0xFFFE`), limpia el flags-word
apuntado, y hace polling de `mask & flags != 0` en un loop que llama
al presync (y por lo tanto a un `scheduler_wait_vblank()` completo) en
CADA iteración. **Confirmado con gdb, en vivo, durante una de estas
esperas: `REG_IME=0x1` pero `REG_IE=0x14` (solo VCount + Timer0
habilitados — VBlank, bit0, NO está habilitado en este punto).**
Esto significa que durante estas esperas repetidas, aunque
`scheduler_wait_vblank()` cruza la línea de VBlank real en cada vuelta
(confirmado: `ppu_current_line()==160` en las muestras), **el handler
real de VBlank (`FUN_0801f680`, el único candidato conocido para
setear el bit que este polling espera) nunca se despacha**, porque
`irq_pending()` exige `IE & IF`, y IE no tiene el bit de VBlank
prendido en este contexto. El bit que `FUN_0801f970` espera debe
depender, en este punto del juego, de VCount o de Timer0 (los dos que
SÍ están habilitados) — y ninguno de los dos parece estar
disparándose con la condición correcta en nuestra simulación
(`DISPSTAT` VCount-match y/o `TMxCNT_H` IRQ-enable), o el handler real
que setea ese bit vive en un camino que no estamos ejecutando todavía.

**Esto NO es un bug del modelo de ciclos de CPU ni un problema de
rendimiento — es la MISMA clase de límite ya documentada antes (lógica
de juego real, `FUN_0801f680`/sub-handlers de VCount/Timer0, cuyo
contenido completo sigue explícitamente diferido desde la Fase 4/5 por
ser lógica de juego de cientos de bytes, no hardware simple) ahora
alcanzada por un camino nuevo.** Resolverlo requeriría decodificar a
fondo qué handler real (VCount o Timer0) está activo en este contexto y
qué bit exacto de qué dirección espera `FUN_0801f970` aquí —
investigación propia, del mismo calibre que decodificar
`FUN_0801f680` en sí, explícitamente fuera de alcance de esta sesión
(CLAUDE.md principio 3: tareas chicas). **135/136 tests, 0
regresiones; `test_boot` sigue documentado como fallando por timeout,
con la causa ahora entendida con precisión (no solo "lento" ni
"loop sin identificar") en vez de forzarse una resolución apurada.**

## 2026-10-21 (continuación) — Investigación llevada más a fondo todavía
## (a pedido explícito del usuario): se descarta la hipótesis de
## reentrada/deadlock circular y se corrige una lectura propia equivocada
## del p-code de `_user_irq_handler` — el hallazgo original de 2026-10-20
## (IE pierde bits permanentemente) queda CONFIRMADO con más evidencia,
## no refutado; el mecanismo real que lo repararía sigue sin descubrirse

Se verificó con gdb, con un backtrace completo hasta `main()`, que el
cuelgue en `FUN_0801f970` **no ocurre anidado dentro de
`_user_irq_handler`** (se descarta la hipótesis de un deadlock
circular: VBlank esperando VBlank desde dentro de sí mismo) — la
cadena real es la PRIMERA llamada, jamás anidada en ningún servicio de
IRQ, a `func_08027cac` (lógica de actualización por frame) desde
`func_08025c0c` (el loop principal de `main()`, línea 307), **antes**
de la primera llamada real a `func_0804c8ec`/VBlankIntrWait explícito
de ese mismo loop.

Se intentó, leyendo el p-code generado de `func_03001ba0.c`
(`_user_irq_handler`, 734 líneas) a mano, encontrar un mecanismo real
que restaura `IE` a su valor original (no restringido) al final de la
función, tras el `dispatch_call()` real al sub-handler (línea 636) —
una lectura minuciosa del guardado/restauración de pila (`r0`=`spsr`,
`r1`=IME, `r2`=IE|IF combinados, `r3`=base de IO, guardados al entrar
y restaurados al salir) sugería que sí existía ese mecanismo.
**Verificado con un breakpoint real de gdb exactamente en esa
escritura final (`func_03001ba0.c:717`): el valor que de verdad se
escribe a IE ahí es `0x14` (el ya restringido), no `0x15` (el
original) — la lectura manual del p-code estaba equivocada en algún
punto** (confundir qué valor viaja en qué registro a través de un
guardado de pila de este tamaño es fácil de hacer mal a mano, ya
demostrado una vez esta misma sesión con el mismo archivo). **No hay
ningún mecanismo de restauración real en `_user_irq_handler` — el
hallazgo original de 2026-10-20 (`IE` pierde permanentemente los bits
fuera de `0x20F4` tras CUALQUIER despacho) queda CONFIRMADO con
evidencia más fuerte, no refutado.**

**Conclusión y alcance real de lo que falta:** dado que
`_user_irq_handler` (ya completamente decodificado, confirmado dos
veces) NO restaura `IE`, y ninguna de las 428 funciones actualmente
lifteadas (verificado con `grep` exhaustivo de la base de IO
`0x4000000`/`0x04000200` en todo `generated/`) escribe a `IE` fuera de
esa función, el mecanismo real que le devuelve a `IE` el bit de
VBlank entre un frame y el siguiente **vive en código todavía sin
descubrir o sin decodificar** — el candidato más fuerte sigue siendo
`FUN_0801f680` (handler real de VBlank, 342 bytes + 8 dependencias,
deferido desde Fase 4) u otra función alcanzada desde ahí, que hoy no
está en el camino que `test_boot` ejecuta ANTES de llegar a este punto
(la primera llamada a `func_08027cac` ocurre antes de que el loop
principal haga su primer `VBlankIntrWait` explícito). **Esto ya no es
una pregunta de "¿por qué no converge el modelo de ciclos?" (ya
respondida: sí converge) sino una pregunta de reverse-engineering real
de lógica de juego todavía no abierta** — del mismo calibre y alcance
que decodificar `FUN_0801f680` desde cero, explícitamente fuera del
alcance responsable de seguir empujando en la misma sesión sin dividir
el trabajo (CLAUDE.md principio 3). **135/136 tests, 0 regresiones —
ningún cambio de código en esta entrada, solo investigación.**

## 2026-10-21 (continuación) — RESUELTO: el cuelgue de `test_boot` era un
## bug real de límite de función en `FUN_0801f680` (454 bytes, no 342),
## no lógica de juego sin decodificar — `test_boot` llega de nuevo al
## límite YA conocido y verificado contra BizHawk ("voz 8"), ahora por el
## camino real correcto

Continuación inmediata, a pedido explícito del usuario ("continua").
Siguiendo el hilo de la entrada anterior (el mecanismo real que
restaura el bit de VBlank en `IE` "vive en código todavía sin
descubrir"), se decodificó `FUN_0801f680` a fondo con
`ExportRawRange.java` (desensamblado real, sin depender de ningún
objeto `Function` de Ghidra) y se encontró la causa raíz real: **el
tamaño registrado de la función (342 bytes, ahí desde la Fase 1) está
MAL — la función real sigue 112 bytes más allá**, terminando en un
epílogo real (`pop {r4}; pop {r0}; bx r0`, dirección `0x0801f846`) que
incluye, entre otras cosas, una llamada real (`bl 0x0804c874`, el
thunk a `FUN_03001080`, el secuenciador condicional de audio ya
documentado) que nuestro C generado NUNCA llegaba a emitir. Los 112
bytes faltantes habían sido identificados por error como DOS funciones
espurias separadas (`FUN_0801f7d6`, `FUN_0801f828`) por el análisis
automático original — confirmado que ninguna de las dos tiene ningún
llamador real en todo el código (ni como `dispatch_call`, ni
referenciadas por ningún test) salvo la tabla de dispatch autogenerada
que las registra a ciegas.

**Mecanismo exacto del bug:** con el límite viejo (342 bytes), el C
generado para `FUN_0801f680` terminaba a mitad de camino, literalmente
sin epílogo (sin restaurar `sp`/`r4`, sin `return;`) — confirmado
instrumentando temporalmente (`fprintf` antes/después de cada llamada
directa dentro de la función, sacado después) que `cpu->sp` quedaba con
una deuda real de 8 bytes al volver a `_user_irq_handler`. Esos 8 bytes
son exactamente los que `_user_irq_handler` había guardado en pila para
`IE`/`IME` originales antes de despachar — al popearlos de vuelta al
final de su propio despacho (para restaurar `IE` como corresponde),
leía basura en vez del valor real, escribiendo un `IE` corrompido. Esto
es LITERALMENTE la causa del hallazgo de la entrada anterior ("`IE`
nunca se restaura") — no era lógica de juego sin descubrir, era este
límite de función mal puesto, nunca ejercitado por ningún test anterior
porque ninguno llegaba tan profundo en la cadena real
`_user_irq_handler` → `FUN_0801f680` antes de esta sesión.

**Diagnóstico, no solo intuición:** confirmado en 3 pasos independientes
con gdb (evitando las dos veces ya documentadas esta sesión en que una
lectura manual de p-code llevó a una conclusión equivocada):
1. Comparación limpia `IE` antes/`IE` después de una invocación completa
   de `_user_irq_handler` vía `break func_03001ba0; finish` — confirmó
   `IE_before=0x15` → `IE_after=0x14` para la primera invocación real
   (la que importa), no solo para invocaciones donde no había nada que
   restaurar.
2. Instrumentación real (no gdb) del propio `generated/func_03001ba0.c`:
   imprime el valor exacto de `r2`/`r3` justo antes de la escritura
   final a `IE` — confirmó `r2=0x0`, dirección calculada `0x1` (en vez
   de `0x4000200`) específicamente en la primera invocación.
3. Instrumentación real de CADA llamada directa dentro de
   `generated/func_0801f680.c`: confirmó que `cpu->sp` cambia en -8
   bytes DURANTE la función (su propio prólogo, normal) pero NUNCA se
   restaura antes de volver — el C generado simplemente se acaba
   (`}`) después de la penúltima instrucción real, sin ejecutar el
   epílogo real.

**Corregido:** `symbols/functions.csv` — tamaño de `FUN_0801f680`
342→454, eliminadas las 2 entradas espurias
(`FUN_0801f7d6`/`FUN_0801f828`). Nuevo script
`tools/analysis/ghidra_scripts/DeleteFunctionAt.java` (elimina un
objeto `Function` puntual sin tocar el listado subyacente — necesario
para poder re-sembrar `FUN_0801f680` con su rango completo sin chocar
con las 2 funciones espurias que ocupaban parte de ese rango).
Re-lifteado completo: **426/426 funciones** (428 anteriores menos las 2
espurias absorbidas), `generated/func_0801f680.c` ahora SÍ emite su
epílogo real y la llamada a `func_0804c874` (el thunk a
`FUN_03001080`, confirmando el pipeline de audio ya documentado:
VBlank → secuenciador condicional → mixer). **135/136 tests, 0
regresiones.**

**Con el bug corregido, `test_boot` YA NO CUELGA.** Falla rápido
(`dispatch_call: direccion no resuelta: 0x00000000`, abort limpio) con
un backtrace que confirma: la cadena real ahora pasa por el
`VBlankIntrWait` EXPLÍCITO de `main()` (`func_08025c0c` línea 314,
`func_0804c8ec`) → `bios_swi(5)` → `scheduler_wait_vblank()` real →
`irq_service()` → `_user_irq_handler` → `FUN_0801f680` (con su
epílogo real, funcionando) → `FUN_03001080` (vía el `bl` recién
arreglado) → `FUN_03000c48` (el mixer) → ... → `FUN_03001c1c` →
`dispatch_call(0x0)`. **Esto es EXACTAMENTE el mismo límite ya
identificado y verificado contra BizHawk real ANTES de que empezara el
trabajo de modelar ciclos de CPU** (ver entrada "mapea la tabla de
function-pointers del mixer", 2026-10-21 temprano: el juego real nunca
ejecuta `0x03001C1C` en 300 frames reales — la "voz 8" del mixer de
audio decidida sin relación al tiempo real) — alcanzado ahora por el
camino REAL correcto (vía el `VBlankIntrWait` explícito del loop
principal, no por una llamada prematura a `func_08027cac` antes de
cualquier frame real), confirmando que NO es un bug nuevo ni del
modelo de ciclos: es el límite de timing ya documentado, todavía sin
resolver, pendiente de la calibración contra BizHawk (paso 9 del plan
de ciclos) o de decodificar el mixer de audio (`FUN_03000c48`) a fondo.

**Resumen de la sesión completa de hoy (2026-10-21, ambas
continuaciones): modelo de ciclos de CPU implementado y verificado,
3 bugs reales encontrados y corregidos** (sobrecarga de ciclos en DMA
timer-triggered; doble conteo de DMA hardware-triggered; límite de
función mal puesto en `FUN_0801f680`) — **`test_boot` pasó de colgarse
sin explicación a fallar rápido en el mismo límite de timing ya
verificado contra BizHawk, con una causa entendida con precisión en
cada paso.** Próximo paso real: calibrar contra BizHawk (paso 9 del
plan) o decodificar `FUN_03000c48` (el mixer, lógica de juego real,
deferida) — ninguno de los dos es un bug de este runtime.

## 2026-10-21 (continuación) — Calibración contra BizHawk real (paso 9
## del plan de ciclos): DOS mejoras reales implementadas (wait-states de
## ROM en el fetch, costo real de `swi Div`), pero NO alcanzan para
## cerrar la brecha — conclusión: la brecha restante no es de calibración

A pedido explícito del usuario ("sigue con la calibración"). Medido con
gdb (`g_cpu_cycles` en el momento exacto del `dispatch_call(0x0)`, el
límite "voz 8" ya conocido): **`test_boot` llega a esa decisión en el
frame simulado ~27.8** (7.810.815 ciclos / 280.896 ciclos-por-frame),
mientras que BizHawk real (ver entrada "mapea la tabla de
function-pointers del mixer") confirma que el juego real **NUNCA
llega a esa decisión en 300 frames reales** — casi un orden de
magnitud de diferencia, incumpliendo el objetivo del plan ("mismo
orden de magnitud, no exactitud").

**Dos mejoras reales implementadas, ambas respaldadas por GBATEK, no
inventadas para forzar un número:**

1. **Sobrecargo de wait-states de ROM en el fetch de instrucción**
   (`CYCLE_ROM_FETCH_EXTRA = 1` en `tools/lifter/codegen.py`,
   `estimate_cycles()`): el modelo original cobraba `CYCLE_BASE = 1`
   para TODA instrucción por igual, sin distinguir de qué región de
   memoria se hace el fetch — una aproximación válida para código ya
   copiado a IWRAM (bus de 32 bits, sin wait-states, 1 ciclo real) pero
   NO para el código que vive en ROM (la inmensa mayoría de este
   juego), que según GBATEK tiene wait-states reales incluso con la
   configuración rápida que usa casi cualquier cart comercial
   (`WAITCNT=4317h`, ROM 3,1 con prefetch — confirmado con la
   reimplementación de código abierto de la BIOS real,
   Cult-of-GBA/BIOS). Esto era, de hecho, el ítem #7 ("diferido")
   del plan original: "multiplicador de costo por región de memoria —
   candidato principal si la calibración muestra que vamos demasiado
   rápido". Ahora confirmado que SÍ hacía falta.
2. **Costo real de `swi Div`** (0x06, `src/runtime/bios.c`): era
   gratis. GBATEK/la BIOS real implementan división larga binaria sin
   signo (hasta 32 vueltas) — confirmado leyendo el algoritmo real en
   `Cult-of-GBA/BIOS` (`bios_calls/math/division.s`). El mixer de
   audio real llama esta SWI una vez por canal activo (hasta 32 veces
   por frame, documentado en `docs/HARDWARE.md`) — cobrado ahora en
   ~150 ciclos por llamada.

**Resultado tras ambos fixes: 9.511.285 ciclos ≈ frame 33.9** (subió de
27.8 a 33.9, ~22% más lento) — **mejora real pero insuficiente por un
factor de ~9x todavía.** 135/136 tests, 0 regresiones.

**Conclusión, analizada antes de seguir ajustando constantes a mano
(CLAUDE.md principio 2: nunca inventar un número para que algo
calce):** cerrar una brecha de ~9x con más sobrecargos de timing de
memoria no es plausible sin inventar costos sin respaldo real — el
PEOR caso documentado de acceso a ROM (sin prefetch, no-secuencial) es
~5 ciclos, no alcanza ni de lejos para multiplicar por 10 el costo
promedio actual (~3-4 ciclos/instrucción). Revisando cuánto del total
viene de DMA/CpuSet (transferencias reales, ya cobradas correctamente
desde la sesión anterior) contra ejecución de instrucciones: la
inmensa mayoría del total son instrucciones normales, no transferencias
masivas — así que el problema NO es "nos falta cobrar una transferencia
grande en algún lado".

**Hipótesis más probable (no confirmada, candidato fuerte para la
próxima sesión):** la decisión de "reproducir la voz 8" no depende
solo de CUÁNTO TIEMPO pasó, depende de QUÉ BYTES tiene en ese momento
la estructura del canal 8 (`struct[0x20]+struct[0x21]`, ya mapeado en
una sesión anterior) — un problema de **estado/lógica**, no de
**ritmo**. Ninguna cantidad de recalibración de ciclos puede cambiar
CUÁL canal se selecciona si la lógica real que lo decide
(`FUN_03000c48`, el mixer, 1048 bytes, deferido) tiene algún estado
previo distinto en nuestra simulación del que tendría en hardware real
en el frame equivalente. **El próximo paso real para cerrar esta
brecha específica es decodificar `FUN_03000c48`, no seguir ajustando
`estimate_cycles()`** — las dos mejoras de esta entrada quedan
igualmente porque son correctas en sí mismas (GBATEK real), no porque
hayan resuelto el problema.

## 2026-10-21 (continuación) — Mecanismo EXACTO del dead-end "voz 8"
## decodificado por completo, registro por registro (a pedido explícito
## del usuario, "continua"): NO es un bug de traducción ni del modelo de
## ciclos — es un truco real de reuso de código del motor de audio, y el
## único misterio que queda es un valor de ESTADO de un canal, no de
## lógica de nuestro runtime

Continuación directa de la calibración. Se decodificó `FUN_03000c48`
(el mixer, 1048 bytes — confirmado que su límite SÍ está bien puesto
esta vez, termina exactamente donde empieza `FUN_03001080`, a
diferencia del caso de `FUN_0801f680`) leyendo su desensamblado real
completo (`ExportDisassembly.java`, 262 instrucciones ARM). Mecanismo
completo, verificado con gdb en cada paso:

1. **Por qué se elige "voz 8":** `FUN_03000094` (IWRAM, el alocador de
   canales real del motor Sappy/M4A, ya identificado y reparado esta
   sesión durante la recuperación de corrupción de Ghidra) tiene, en
   una de sus rutas de inicialización de canal, un **`mov r3,#0x8`
   literal, hardcodeado en el ROM real** (línea 563 del .c generado) —
   NO es un índice calculado ni un bug nuestro: cualquier canal
   inicializado por ESTA ruta específica SIEMPRE recibe voz=8 por
   diseño real del motor. Rastreado con un watchpoint real de gdb
   desde el arranque del proceso: el canal 0 (EWRAM `0x020008b4`) se
   activa así vía `func_0802401c` → `func_08040ffc` →
   `thunk_FUN_030002ec` → `FUN_030002ec` → `FUN_03000094` — TODO esto
   dentro de la PRIMERA llamada real a `func_08027cac` (antes del
   primer `VBlankIntrWait` explícito), confirmando otra vez que esa
   primera llamada hace trabajo real y pesado.
2. **Por qué salta a `0x03001c1c`, de forma 100% determinística:**
   `FUN_030009b0` (el handler real de voz 8 en la tabla de 16 voces
   del mixer) hace un `b 0x030004da` (NO `bl` — confirmado en una
   sesión anterior) hacia `FUN_030004da` (10 bytes), que calcula
   `dispatch_call(cpu->lr + 0xe3c)`. Como el salto es un `b`, `lr`
   **nunca se actualiza** — sigue siendo el que dejó el MISMO mixer al
   invocar la voz vía `mov lr,pc; bx r6` en su único sitio de llamada
   real para esta ruta (`0x03000dd8`/`0x03000ddc`, confirmado con gdb:
   `lr=0x03000de0` exacto). `0x03000de0 + 0xe3c = 0x03001c1c` —
   **ninguna parte de este cálculo depende de ningún dato de canal, es
   enteramente fijo por la posición del código en el ROM real.**
3. **Por qué el destino final es NULL:** `0x03001c1c` es la cola
   COMPARTIDA de `_user_irq_handler` (confirmado, ya decodificada por
   completo). Con `r1` heredado del mixer (no un IE/IF real), el chequeo
   de prioridad `r1 & 0x100` da verdadero inmediatamente (bit8 de
   `0x0300115c` está prendido) y salta directo a la cola común de
   despacho SIN pasar por la cadena de prioridad real. Ahí, `r12`
   (heredado — confirmado con gdb: `r12=0xc4`) se usa como el ÍNDICE
   de la tabla de 13 sub-handlers (`0x03004290 + r12`). **Pero `r12`
   nunca fue tocado por `FUN_030009b0`/`FUN_030004da` — es el valor que
   el MIXER tenía ahí desde antes, leído de `channel_struct[+0x14]`**
   (confirmado en el desensamblado real del mixer, `ldr r12,[r7,#0x14]`,
   un campo real de posición/loop de la reproducción de muestras PCM).
   Volcando la memoria real en vivo (`0x03004290+0xc4 = 0x03004354`):
   **vale `0` en este momento** — de ahí el `dispatch_call(0x0)`.

**Confirmado con un volcado completo de memoria real (`0x03004280`-
`0x030043dc`, 88 words) que la tabla de 13 sub-handlers real
(`0x03004290`-`0x030042c4`) está bien poblada** (coincide
exactamente con la tabla ya documentada) **y que `0x03004354` cae
claramente FUERA de esa tabla, en territorio de otra estructura de
estado del juego** (hay otros 2 punteros a función reales cerca,
`0x030042d0`/`0x030042d8`, y varios campos de estado pequeños
alrededor, consistente con un bloque de estado general, no una
segunda tabla de funciones).

**Conclusión: esto NO es un bug de traducción ni del modelo de ciclos
de CPU — es un truco real y deliberado del motor de audio original
(reusar la cola de `_user_irq_handler` para un cálculo de índice no
relacionado con IRQs), y el ÚNICO misterio que queda es si
`channel_struct[+0x14]` (un campo real de posición de reproducción,
`0xc4` en este momento) tendría un valor DISTINTO en el equivalente
punto de ejecución real** — lo cual, dado que BizHawk real confirma
que el juego ni siquiera llega a activar este canal en 300 frames,
no se puede verificar directamente sin: (a) avanzar BizHawk mucho más
allá de 300 frames hasta que ocurra, o (b) decompilar a fondo la
aritmética de posición/loop del mixer (motor Sappy/M4A, de dominio
público en descompilaciones como `pokeemerald`) para calcular a mano
qué valor DEBERÍA tener ese campo. **Ambos caminos son un proyecto de
investigación propio, de alcance mayor al de decodificar una función
puntual — se documenta aquí con precisión completa en vez de seguir
adivinando (CLAUDE.md principio 2).** 135/136 tests, 0 regresiones;
ningún cambio de código en esta entrada, solo investigación.

## 2026-10-21 (continuación) — Dato nuevo con BizHawk real, mejor de lo
## temido: la brecha de calibración para ESTE punto específico es ~30%,
## no ~9x — pero el problema de fondo (por qué diverge la selección de
## evento/cola) sigue sin resolver, y requiere su propia sesión

Continuación directa (a pedido del usuario, "dale"), siguiendo el hilo
de "¿es un problema de calibración o de estado/lógica?". Se escribió
una herramienta nueva, `tools/trace/gate_probe.lua` (reutilizable,
parametrizada por variables de entorno igual que `exec_probe.lua`),
que vigila con BizHawk real la condición exacta que decide si
`func_08027cac` dispara su bloque de actualización de "cola de
eventos" (la comparación `*0x03004350 != *0x03004390` encontrada en la
entrada anterior), además de registrar cada ejecución real de
`func_08027cac` y `func_0802401c`.

**Resultado con 600 frames reales (10 segundos):**
- `func_08027cac` se ejecuta por primera vez en hardware real en el
  **frame 20** (no antes) — en ese momento, `*0x4350=0`,
  `*0x4390=131` (DIFERENTES, la condición de "actualizar" se cumple,
  igual que en nuestra simulación).
- Nuestra simulación llega a su PRIMERA llamada de `func_08027cac` en
  el **frame simulado 14,2** (`g_cpu_cycles=3.982.013`, medido con
  gdb) — con `*0x4350=0`, `*0x4390=140`.
- **`func_0802401c` (el disparador real de sonido que termina en la
  "voz 8") tiene CERO hits reales en los 600 frames** — confirma otra
  vez, ahora con un probe mucho más dirigido, que el juego real nunca
  llega ahí en absoluto en esta ventana.
- En hardware real, TODAS las llamadas siguientes a la primera (frame
  40 en adelante) muestran `*0x4350 == *0x4390` (3 y luego 4) — la
  condición de "actualizar" deja de cumplirse después de la primera
  vez, consistente con un contador de "ticks acumulados desde el
  último chequeo" que se consume/resetea en cada actualización real.

**Esto cambia la conclusión de la entrada de calibración anterior: la
brecha de timing para ESTE punto específico es ~30% (frame 14,2 vs
20, o ~7% en términos del contador de ticks, 140 vs 131) — NO el ~9x
que se había medido para el dead-end final ("voz 8").** El modelo de
ciclos de CPU, con las dos mejoras de la entrada anterior, llega al
MISMO tipo de estado (gate cumplido, cantidad de ticks acumulados del
mismo orden de magnitud) que hardware real en su propio primer
chequeo equivalente — una señal razonablemente buena de que el
*pacing* general sigue siendo razonable.

**Lo que NO se resolvió:** por qué, con un contador de ticks del mismo
orden de magnitud (140 vs 131, ambos "grandes" la primera vez), el
procesamiento posterior de la cola de eventos en nuestra simulación
termina seleccionando/alcanzando el slot que dispara `func_0802401c`
("voz 8"), mientras que hardware real —con un contador apenas 7% más
chico— aparentemente NUNCA lo alcanza. Esto podría deberse a: (a) un
umbral/redondeo real en la lógica de la cola que la diferencia de ~7%
hace cruzar de un lado a otro (ej. "si ticks>135, procesar 2 entradas
en vez de 1"), o (b) que el campo real de posición PCM del canal
(`channel_struct[+0x14]`, ya identificado en la entrada anterior como
`0xc4` en nuestra simulación) sea la variable real que importa, no el
contador de ticks en sí. **Distinguir entre (a) y (b) requeriría
trazar con precisión la aritmética de la copia de 3 structs de 12
bytes que hace `func_08027cac` tras el gate (ya ubicada, parcialmente
leída, no trazada por completo) — un paso más de profundidad en la
misma cadena, todavía dentro de alcance razonable pero que no se
completó esta sesión.**

**Conclusión práctica:** el modelo de ciclos de CPU calibra
razonablemente bien para este punto de referencia concreto (brecha de
~30%, no ~9x) — la "brecha de 9x" medida en la entrada anterior era
para el dead-end FINAL ("voz 8" nunca alcanzado en 300 frames
reales), que ahora se entiende mejor: no es necesariamente una
cuestión de ritmo general, sino de una decisión puntual de selección
de cola/evento que todavía no se aisló con precisión. **135/136
tests, 0 regresiones. Nueva herramienta reutilizable:
`tools/trace/gate_probe.lua`.**

### 2026-10-21 (continuación 2) — "voz 8": causa raíz aislada a UN byte de IWRAM, no es decisión de juego arbitraria

Se retomó exactamente el hilo que quedó pendiente: trazar la
aritmética de la cola de eventos de `func_08027cac` para distinguir
entre la hipótesis (a) umbral/redondeo de ticks y (b) campo de
posición PCM del canal. **Ninguna de las dos era la respuesta real.**
Se bajó un nivel más de profundidad del que se había anticipado, y la
causa quedó acotada con precisión total.

**Direcciones reales resueltas** (leyendo los literales de `pc` byte a
byte directo del ROM, `rom/baserom.gba`, no asumidas — lección de
sesiones anteriores sobre no adivinar valores de literal pool):

| Variable | Dirección IWRAM | Rol real |
|---|---|---|
| `D` ("actual") | `0x03004350` | slot de evento activo; su primer word es el índice que usa `func_08027e7c` |
| `C` ("siguiente") | `0x03004390` | slot de evento recién encolado, esperando promoción |
| `E` ("respaldo") | `0x03004370` | copia del `D` anterior, antes de ser reemplazado |
| `B` | `0x03004310` | palabra de flags, no relacionada con el despacho (pista falsa descartada) |
| `A` | `0x03004344` | contador incremental de `func_08027cac`, **tampoco** relacionado con el despacho (otra pista falsa descartada — es el mismo contador que `gate_probe.lua` reportó como "131 vs 140", pero resultó irrelevante para qué slot se dispara) |

**Mecanismo de despacho real, completo:**
`func_08027dd0` encola un evento escribiendo `C.word0 = 0x80 | tipo`.
Pero **el propio `func_08027cac`, en la misma pasada en la que
promueve `C` a `D`, le hace `C.word0 &= ~0x81` ANTES de copiarlo** —
o sea que el bit de "válido" (`0x80`) y el bit0 se pierden en el
camino, y `D.word0` termina siendo el `tipo` crudo (0-127), sin el OR.
Confirmado leyendo la tabla ROM real en
`0x0805797c+4 + tipo*12` (sin aplicar ninguna máscara, son punteros a
función Thumb+1 reales en ROM):

- `tipo=0xc` (12) → `0x08058010`... **no**, correción: dirección
  `0x0805797c+4+12*12=0x08057a10` → valor `0x0802401d` =
  `func_0802401c` **exacto** (bit thumb puesto). Este es el tipo que
  dispara el camino "voz 8".
- `tipo=3` → `0x080579a4` → valor `0x08024cc1` = `func_08024cc0`,
  una función DISTINTA — el camino "seguro".
- (Para que quede registrado: `D.word0` con el bit `0x80` puesto sin
  enmascarar, como se creía en la entrada anterior, cae en
  `0x08057fa4`/`0x08058010` — basura fuera de la tabla real. La
  entrada anterior tenía la aritmética del índice equivocada; esto se
  corrige acá.)

**El verdadero "selector"** está en `FUN_08027d54` (la función
inmediatamente después de `func_08027cac` en ROM, ya vista antes pero
sin decodificar del todo): lee un solo byte,
`K = IWRAM[0x03005d90 + 0xb]` (dirección real `0x03005d9b`), y:
- si `K == 0` → encola tipo `0xc` (el camino "voz 8").
- si `K != 0` → encola tipo `3` (el camino seguro).

`0x03005d90` es, con alta confianza, el struct de estado del
driver Sappy/M4A: su campo `+0x8` es leído por `func_08040ffc` (la
función real de "reproducir sonido/secuencia") como gate de
"¿motor activo?" antes de indexar su propia tabla de function-pointers
— `+0xb` es un campo hermano de ese mismo struct, muy probablemente
otro flag de estado del motor de sonido (ninguna de las dos lecturas
alcanza a confirmar el NOMBRE exacto del campo sin una decompilación
completa de Sappy/M4A, que sigue fuera de alcance de esta sesión).

**Verificado con una herramienta nueva
(`tools/trace/k_byte_probe.lua`, BizHawk real, 900 frames):**
`FUN_08027d54` se ejecuta **exactamente UNA vez** en hardware real, en
el frame 17, con `K=1` — toma el camino seguro (tipo 3). **Cero
ejecuciones de `func_0802401c` en 900 frames** (coincide con los dos
hallazgos anteriores de esta sesión, `gate_probe.lua` y
`mode_byte_probe.lua`). **Cero escrituras detectadas a `0x03005d9b`**
en los 900 frames — fuertemente consistente con que el valor `1` ya
estaba puesto ANTES del frame 0 (dato inicial de IWRAM copiado desde
ROM al arrancar, o un init que corre antes de que el entorno Lua de
BizHawk pueda engancharse).

**En nuestra simulación** (instrumentación temporal con `fprintf`
directo en `generated/func_08027d54.c`/`func_0802401c.c` y en
`write_byte()` de `src/runtime/bus.c` — revertida después, no
commiteada, mismo criterio ya establecido de preferir esto sobre
breakpoints de gdb por línea): `FUN_08027d54` también se ejecuta una
sola vez, en el ciclo simulado `3278417` (~11,7 frames), pero con
**`K=0`** → toma el camino "voz 8". Confirmado que NINGÚN `CpuSet`/
`CpuFastSet` real copia sobre ese rango (instrumentado directo en
`swi_cpuset_common()`, cero hits) — descarta un bug de rango de copia.
El byte se escribe **0** tres veces muy temprano (ciclos 64823,
304100, 304952 — todas dentro del primer frame) y recién se escribe
**1** en el ciclo `9467265`, **182 ciclos DESPUÉS** de que
`func_0802401c` ya se ejecutó (ciclo `9467083`) — ese `1` tardío es
casi seguro un efecto colateral de que `FUN_08040ffc` arranca una
reproducción real como consecuencia del propio bug, no la causa.

**Conclusión — esto SÍ es un bug real de este runtime, no una
decisión de juego legítima dependiente del timing** (revierte la
conclusión de la entrada anterior, que lo daba por "probablemente
legítimo, dependiente de datos no de tiempo"): algo que en hardware
real dejó `0x03005d9b=1` **antes del primer frame observable** no está
pasando (o está pasando con el valor equivocado) en nuestra
simulación. Candidatos, de mayor a menor probabilidad, sin confirmar
todavía:
1. Una inicialización real de motor de sonido (el equivalente a
   `m4aSoundInit` de Sappy/M4A, documentado públicamente en
   descompilaciones como `pokeemerald`) que debería correr durante los
   ~29 pasos de inicialización de `main()` y que, o no se está
   llamando, o se llama pero no llega a escribir este campo en
   particular.
2. Un dato ROM→IWRAM inicial (sección `.data` con valor distinto de
   cero) que nuestra copia de arranque no reproduce fielmente para
   esta dirección puntual — a diferencia de BSS (que si es cero, cero
   está bien), una `.data` real con `1` ahí exige copiar el byte real
   del ROM, no asumir cero.

**No se investigó más esta sesión** — encontrar la función real de
init de Sappy/M4A (o confirmar que el valor viene de `.data` inicial)
es la siguiente tarea concreta, acotada, y bien definida. **135/136
tests, 0 regresiones** (toda la instrumentación de esta sesión fue
revertida; `generated/` se re-lifteó limpio con
`tools/lifter/lift_all.py` + `tools/lifter/gen_dispatch_table.py`
para confirmarlo). Nuevas herramientas reutilizables:
`tools/trace/mode_byte_probe.lua`, `tools/trace/k_byte_probe.lua`.

### 2026-10-22 — GIRO MAYOR: "voz 8" nunca fue un dead-end; la comparación contra BizHawk estaba contaminada por un `.SaveRAM` de sesiones anteriores propias

Siguiendo la pista de la entrada anterior (el byte `0x03005d9b` que decide
entre el camino "voz 8" y el seguro), se rastreó con un backtrace real de
`gdb` (ver [[feedback_ghidra_project_destructive_ops]] para la técnica:
`abort()` condicional en `write_byte()` + `bt`, más rápido y preciso que
cualquier breakpoint condicional de línea) hasta la función que ESCRIBE
ese byte: `func_08027ab4`, un **memcpy genérico real** `(dst=r0, src=r1,
count=r2)`, llamado desde `func_08037f54(cpu)` con `dst=0x03005d90`,
`src=0x0806a17c` (ROM), `count=16`.

**`0x03005d90` ya estaba documentado desde la Fase 3** (`docs/HARDWARE.md`,
sección "Chip de guardado") como el buffer real del sector de guardado en
IWRAM — NO es parte del motor de sonido Sappy/M4A como se especuló en la
entrada anterior (pista falsa, corregida acá). Los 16 bytes copiados desde
ROM son la plantilla real de formato: `"ASIE0000"` (el game code real de
este juego) + `0x80,0xFF,0,0,0,0` — el byte en offset `+0xB` (nuestro
`0x03005d9b`) es parte de esa plantilla fija, y vale **0** en el ROM mismo.
`func_08037f94`/`FUN_08037fec` (la validación/carga real desde el chip
EEPROM, documentadas en Fase 3 como "sin investigar a fondo") SÍ se
ejecutan después y SÍ leen el chip real.

**Primer hallazgo real, confirmado y mantenido:** nuestro `g_eeprom_data`
(`src/runtime/save.c`) es un array estático de C, inicializado implícitamente
a **0x00** por el estándar (BSS) — pero el estado físico real de un chip
EEPROM/Flash nunca escrito (o recién borrado) es **0xFF** (todos los bits en
1; estas memorias solo pueden llevar bits de 1 a 0 al escribir, GBATEK da
esto por sentado al documentar el protocolo). Se agregó `save_init()`
(`src/runtime/save.h`/`.c`), llamada desde `bus_init()`, que llena el
buffer con `0xFF`. Confirmado con instrumentación real que esto SÍ cambia
el comportamiento observable (el buffer de guardado pasa por un valor
intermedio `255` antes de resetearse a `0` — el juego, correctamente,
interpreta "chip vacío" como "sin guardado válido" y usa la plantilla por
defecto) — **pero el byte final sigue en 0 de todos modos**, así que esto
NO fue la causa del "voz 8". Se mantiene como mejora real de fidelidad de
hardware, respaldada por GBATEK, **135/136 tests, 0 regresiones**
(`test_save.c` no depende del valor inicial, siempre escribe antes de leer).

**El giro real:** con el byte seguir en 0 en nuestra simulación pese al fix,
se re-corrió `tools/trace/k_byte_probe.lua` contra BizHawk real para
confirmar si hardware real también da 0 ahora. Antes de correrlo, una
revisión de `C:/Users/.../BizHawk/GBA/SaveRAM/` encontró
**`Sims, The - Bustin' Out....SaveRAM`, un archivo de 128 KB con fecha del
mismo día — persistido automáticamente por BizHawk de nuestras PROPIAS
corridas anteriores de `gate_probe.lua`/`mode_byte_probe.lua`/
`k_byte_probe.lua` en esta misma sesión.** Es decir: **todas las
comparaciones "hardware real" de esta investigación (incluida la del
~30%/~9x de calibración y la del "0 hits en 600/900 frames") se hicieron
contra un cartucho con un guardado real acumulado, no contra un cartucho
nuevo** — exactamente el estado que nuestra simulación (sin ningún `.sav`)
sí representa.

Se movió ese `.SaveRAM`/`.SaveRAM.bak` a una carpeta de respaldo
(`GBA/SaveRAM/_backup_contaminated/`, no se borró) y se re-corrió
`k_byte_probe.lua` desde cero. **Resultado, con cartucho genuinamente
limpio:**
- `FUN_08027d54` corre una vez, frame 26, **`K=0`** — coincide EXACTAMENTE
  con nuestra simulación (antes decía `K=1`, el artefacto del guardado
  contaminado).
- `func_0802401c` ("voz 8") se ejecuta **427 veces en 900 frames reales**,
  cada ~2 frames desde el frame 49 — **NO es un dead-end, es código que el
  juego real ejecuta constantemente y sin crashear.**
- Cero escrituras a `0x03005d9b` en los 900 frames (coincide con que, sin
  guardado, el byte simplemente queda en 0 todo el tiempo real también).

**Conclusión — anula/corrige la interpretación de las 2 entradas
anteriores de esta sesión y de la pieza de calibración previa:** el
"camino" que toma nuestra simulación hacia `func_0802401c`/"voz 8" es el
camino CORRECTO y esperado para un arranque sin guardado — el juego real
lo toma igual. El bug real sigue siendo exactamente el que se documentó
ANTES de toda esta cadena de investigación (sesión "decodifica por
completo el mecanismo del dead-end 'voz 8'"): dentro del mixer
(`FUN_03000c48`), el campo real de posición de reproducción PCM del canal
(`channel_struct[+0x14]`) vale `0xc4` en el momento en que se dispara la
voz 8, y ese valor se usa como offset en la tabla de 13 sub-handlers de
IRQ (`0x03004290+0xc4=0x03004354`), cayendo fuera de ella. Como el juego
real SÍ reproduce esta voz 427 veces en 900 frames sin crashear, su
cálculo real de esa posición NO puede estar dando ese mismo valor fuera de
rango — **el bug real está en CÓMO nuestra simulación llega a `0xc4` en
ese campo, no en si debería llegar a esta ruta en absoluto.**

**Lección de metodología, aplicable a toda prueba futura con BizHawk:**
antes de cualquier comparación "arranque limpio" contra hardware real,
confirmar que `BizHawk/GBA/SaveRAM/` no tenga un `.SaveRAM` para esta ROM
(o borrarlo/moverlo primero) — el emulador lo persiste automáticamente
entre ejecuciones igual que una EEPROM real, así que una sesión de
pruebas contamina a la siguiente silenciosamente, sin ningún mensaje de
aviso.

**Próximo paso real:** retomar el rastreo de `channel_struct[+0x14]`
dentro de `FUN_03000c48` (el mixer) con la hipótesis correcta ahora
confirmada — comparar, con un probe de BizHawk sobre un cartucho limpio,
el valor REAL de ese campo en el momento exacto en que se dispara la voz
8 en hardware real, contra el `0xc4` que calcula nuestra simulación en el
mismo punto.

**135/136 tests, 0 regresiones.** Cambios de código reales mantenidos:
`src/runtime/save.c`/`save.h` (`save_init()`, EEPROM a `0xFF`),
`src/runtime/bus.c` (llamada desde `bus_init()`). Toda la instrumentación
de diagnóstico de esta sesión (fprintf en `generated/*.c` y en
`write_byte()`) fue revertida; `generated/` re-lifteado limpio.

### 2026-10-22 (continuación) — CERRADO: causa raíz real de "voz 8" encontrada y corregida — `test_boot` ya NO crashea, llega a 150 frames reales

A pedido explícito del usuario ("sigue con el campo de posición
PCM del canal"), se retomó el rastreo de `channel_struct[+0x14]`
(EWRAM `0x020008b4+0x14`) dentro de `FUN_03000c48`. **La causa real
resultó estar en un lugar completamente distinto — no en el mixer, ni
en ningún campo de canal — y queda totalmente cerrada.**

**Primer paso, corrigiendo un error propio de esta misma sesión:** el
intento anterior de leer `0x03004250` ("`table[M]`", usado por
`func_0802401c` para decidir su rama) directamente del archivo ROM con
un script Python había leído un offset de ARCHIVO que por COINCIDENCIA
numérica caía dentro del rango de `rom/baserom.gba`, pero
**`0x03004250` es una dirección IWRAM, nunca mapeada a ROM** — ese
"hallazgo" (`table[0]=0x3ff` leído "del ROM") era basura, no un dato
real. Se descartó y se re-verificó todo con lecturas reales en runtime
(nuestra simulación vía `fprintf`, hardware real vía BizHawk en vivo)
— ambas coinciden en que `0x03004250` es efectivamente una tabla en
RAM, poblada por código real en tiempo de ejecución, no una constante
de ROM.

**Hallazgo real, confirmado con backtrace de `gdb`:** `FUN_0801f168`
(llamada directamente desde `func_08027cac`, en su primera invocación
real, antes de cualquier `VBlankIntrWait`) escribe `0x3004250` con un
valor derivado de **`KEYINPUT` real (`0x04000130`, GBATEK "Keypad
Input")**: lee el registro, lo combina con la constante literal `0x3ff`
(confirmado leyendo el literal pool real del ROM: `0x801f24c→
0x04000130`, `0x801f250→0x3ff`) para convertir la convención
activa-en-bajo de GBA a una máscara de "teclas presionadas". Con
BizHawk real (cartucho limpio, sin contaminación de `.SaveRAM`) se
confirmó: `FUN_0801f168` escribe **0** en `0x03004250` en cada llamada
real (cero teclas presionadas, consistente con una corrida automatizada
sin input). **Nuestra simulación escribía 1023 (`0x3ff`) en el mismo
punto.**

**Causa raíz real:** `src/runtime/input.h` ya documentaba correctamente
que `KEYINPUT` es activo-en-bajo y que sus bits 10-15 **siempre valen 1
en hardware real** — pero `bus_init()` nunca inicializaba ese registro:
el `memset(g_io, 0, ...)` genérico lo dejaba en `0x0000`, afirmando
"las 10 teclas están presionadas a la vez simultáneamente", un estado
que el hardware real JAMÁS tiene (ni con el cartucho recién puesto, sin
ningún botón tocado). El valor de reposo real es `0xFFFF`. Con las 10
teclas "presionadas" por error, todo el código del juego que consulta
input durante el arranque (la cadena completa que terminaba en "voz
8": `func_08027cac`→`FUN_0801f168`→...→`func_0802401c`→
`func_08040ffc`→`FUN_030002ec`→`FUN_03000094` con su rama hardcodeada
de voz=8) tomaba una rama que el juego real, sin ningún input real
jamás presionado, no toma — **"voz 8" nunca fue un problema de audio en
absoluto, fue un efecto colateral varios niveles río abajo de leer mal
el estado del teclado.**

**Corregido** (`src/runtime/bus.c`, `bus_init()`): `mem_write16(0x04000130,
0xFFFF)` justo después de los `memset()`, con el comentario explicando
el porqué (GBATEK + la documentación ya existente de `input.h`). Se
evitó depender de `input.c`/`input_set_keys()` para no tener que agregar
esa fuente a los ~20 targets de CMake que linkean `bus.c` sin
`input.c` — el fix queda autocontenido en `bus.c`, mismo criterio ya
usado con `save_init()`.

**Resultado: `test_boot` llega a 150 frames reales (`VBlankIntrWait`
repetido 150 veces) sin abortar — probado explícitamente más allá del
punto de la traza golden de Fase 2 (`tests/golden/boot_120.csv`, 120
frames) antes de revertir el límite de vuelta a 5 para el commit
definitivo (extender el límite permanentemente y correr la comparación
real contra la traza golden es su propia tarea, no se hizo en esta
entrada). `channel_struct[+0x14]` nunca se investigó más — no hizo
falta, el bug estaba un nivel completo antes de llegar siquiera a esa
pregunta.**

**136/136 tests — por primera vez en todo Fase 5, `boot` pasa.**
Herramientas nuevas (reutilizables, mismo patrón de las anteriores):
`tools/trace/sfx_chain_probe.lua`, `tools/trace/table0_write_probe.lua`,
`tools/trace/voice8_r12_probe.lua` (esta última no llegó a usarse para
nada conclusivo una vez encontrada la causa real, pero queda
documentada y reutilizable si hiciera falta inspeccionar registros de
CPU reales con BizHawk de nuevo). **Lección reafirmada:** limpiar
`BizHawk/GBA/SaveRAM/` antes de cada comparación de esta sesión —
se hizo en cada paso.

### 2026-10-22 (continuación) — Primera comparación real contra la traza golden: diverge en el frame 0, EWRAM

A pedido explícito del usuario, se extendió `FRAME_LIMIT` de
`tests/runtime/test_boot.c` de 5 a 120 (coincide con
`tests/golden/boot_120.csv`) y se implementó la capacidad de volcar,
frame por frame, los mismos datos crudos que
`tools/trace/record_trace.lua` vuelca desde BizHawk: EWRAM/IWRAM/VRAM/
PALRAM/OAM crudos (vía `mem_read8` en loop) + el framebuffer real
(`compositor_render_frame()`, agregado como dependencia nueva de
`test_boot` en `CMakeLists.txt` junto con `bg_render.c`/`obj_render.c`
— no estaban linkeados antes porque nadie llamaba a nada de
renderizado en este test) convertido de BGR555 nativo de GBA a RGB8
con la expansión estándar de 5 a 8 bits (`(v<<3)|(v>>2)`, misma
fórmula que usan la mayoría de emuladores) para que el hash sea
comparable directo contra `decode_png_rgb8()` de
`tools/trace/png_decode.py`. Activado solo si la variable de entorno
`BOOT_TRACE_OUT_DIR` está seteada — sin ella, `ctest -R boot` corre
exactamente igual que antes (mismo comportamiento, ahora con 120
frames en vez de 5).

Nuevo `tests/compare_boot_trace.py` (hermano de `tests/compare_trace.py`,
que compara BizHawk contra sí mismo — este compara NUESTRO binario):
corre `test_boot.exe` con esa variable seteada a un directorio de
scratch temporal, hashea los `.bin` volcados con el mismo
`CSV_HEADER` que usa `tools/trace/run_trace.py`, y diffea fila por
fila contra la traza golden, igual criterio de "primera divergencia"
de la Fase 2.

**Resultado de la primera corrida real:** `test_boot` llega limpio a
120 frames (igual que antes), pero el contenido de memoria SÍ diverge
—ya en el **frame 0, región EWRAM**— contra la traza golden. Es la
primera vez que se hace esta comparación, así que una divergencia
temprana es el resultado esperable (ningún subsistema se verificó
nunca a este nivel de detalle de contenido de memoria completo, solo
mecanismos puntuales). **No se investigó la causa todavía** — es una
tarea nueva y no pedida explícitamente en esta entrada; queda
anotada como el próximo paso real de Fase 5.

135/136 +1 (`test_boot` sigue pasando, ahora con 120 frames) — la
comparación en sí (`compare_boot_trace.py`) no es parte de `ctest`
(requiere la ROM local y compara contra un `.meta.json` sin secuencia
de input, no es un test unitario de regresión rápida).

### 2026-10-22 (continuación) — Bug real de definición de "frame" encontrado y corregido; segunda divergencia real identificada (consistente con la brecha de calibración de ciclos YA documentada, no un bug nuevo)

Investigando la divergencia de EWRAM del frame 0 de la entrada
anterior, se grabó una traza fresca con BizHawk (`tools/trace/
run_trace.py --frames 3 --keep-scratch`, con el `.SaveRAM` movido a
backup primero — ver la lección de la entrada "GIRO MAYOR" más
arriba) para tener los dumps crudos (no solo el hash) y poder diffear
byte a byte. Los frames 0 y 1 coincidieron EXACTO con
`tests/golden/boot_120.csv` (confirma que BizHawk sigue siendo
reproducible), y se comparó el `frame0_ewram.bin` crudo contra el
volcado de `test_boot`: **12205 bytes distintos**, empezando en EWRAM
`0x020008a0` (muy cerca del struct de canal 0 del mixer de audio,
`0x020008b4`, ya documentado).

**Causa real, no un bug de contenido — un bug de DEFINICIÓN de
"frame":** la traza de BizHawk define "frame N" como el N-ésimo
VBlank NATURAL de hardware desde el reset (1/60s de tiempo real,
`emu.frameadvance()`, sin importar qué hace el código del juego en el
medio). `test_boot.c` volcaba en cambio en cada llamada real del
JUEGO a `VBlankIntrWait` — y la secuencia de inicialización de
`main()` sola tarda **~35 frames naturales de hardware** (confirmado:
el primer `VBlankIntrWait` real ocurre a los `9747584` ciclos de CPU
acumulados, `9747584/280896≈34.7`) antes de llamarlo por primera vez.
"Nuestro frame 0" (primera llamada a `VBlankIntrWait`) correspondía
en realidad al frame ~35 de una traza de BizHawk — una comparación
sin sentido tal como estaba planteada.

**Corregido con un nuevo hook real en el scheduler** (no un parche
puntual): `scheduler_set_frame_hook()` (`src/runtime/scheduler.h`/
`.c`) se llama una vez por cada cruce real a la línea 160 dentro de
`advance_one_line()` — el ÚNICO lugar por el que pasa TODO avance de
hardware, lo dispare `scheduler_wait_vblank()` (el juego esperando
explícito) o `scheduler_tick()` (hardware avanzando "de fondo"
mientras el CPU todavía no cede el control, el caso real durante la
inicialización pesada). `test_boot.c` ahora cuenta y vuelca por este
hook (`g_hw_frames_done`), separado del conteo real de
`VBlankIntrWait` (`g_frames_done`, que se mantiene solo para el log
de diagnóstico de pacing). **Con el fix: EWRAM del frame 0 coincide
EXACTO con el golden (mismo SHA1).**

**Segunda divergencia real, encontrada al re-correr la comparación
completa:** `iwram_sha1` del frame 0 diverge — 475 bytes de 32768,
desde `0x03001ba0` (el handler real de IRQ, `_user_irq_handler`, ya
copiado a IWRAM en nuestra simulación para este punto, pero TODAVÍA
en `0x00` en hardware real) hasta el tope de IWRAM (zona de stack,
afectada como consecuencia del mismo desfasaje). **Esto es
exactamente la manifestación concreta de la brecha de calibración de
ciclos de CPU ya documentada y aceptada** (`docs/DECISIONS.md`
2026-10-21, "~30% de brecha... el modelo de ciclos NO es
cycle-exact a propósito, CLAUDE.md"): nuestro modelo de costos por
instrucción subestima levemente el costo real de la secuencia previa
a la copia del handler, así que para cuando el HARDWARE simulado
alcanza su primer VBlank natural (280896 ciclos), ya ejecutamos
ligeramente MÁS código real del que correspondería a ese mismo punto
en hardware real. **No se investigó más a fondo en esta entrada** —
cerrar esta brecha específica de timing es trabajo de calibración de
`estimate_cycles()` (`tools/lifter/codegen.py`), ya identificado como
su propia tarea en sesiones anteriores, no un bug puntual nuevo.

**136/136 tests, 0 regresiones.** Cambio de código real mantenido:
`scheduler_set_frame_hook()` (nuevo, costo cero si no se registra —
mismo patrón que los demás hooks de `scheduler.c`).

### 2026-10-22 (continuación) — Calibración real: dos mejoras genuinas aplicadas (wait-states de ROM dinámicos, dependientes de WAITCNT real), pero insuficientes — y un hallazgo más profundo sobre el mecanismo de sincronización

A pedido explícito del usuario ("segui con la calibración"), se midió
con precisión el punto exacto (BizHawk real, `tools/trace/
irq_handler_copy_probe.lua`, nuevo — usa `emu.totalexecutedcycles()`)
en que se copia `_user_irq_handler` a `0x03001ba0`: **ciclo real
`686071`** (vía escritura real, confirmado por backtrace de `gdb` que
pasa por `run_transfer()` en `dma.c`, disparada desde `func_0801f854`,
llamada desde `func_08025c0c` = `main` real). Nuestra simulación
llegaba al mismo punto en el ciclo `291137` — brecha real de **~2.36x**.

**Causa real identificada, respaldada por GBATEK:** `main()` configura
`WAITCNT` (`0x04000204`) como su PRIMER acto real (ya documentado en
`docs/HARDWARE.md`, "`main` real"), pero el modelo de ciclos existente
(`CYCLE_ROM_FETCH_EXTRA=1`, un literal FIJO, agregado en una
calibración anterior) estaba calibrado para el valor YA
reconfigurado (3,1 con prefetch) — GBATEK ("Gamepak Memory Wait
Control") dice que el default de reset es MÁS LENTO (4,2), y *todo*
el crt0 + el inicio de `main()` corren bajo ese default antes de la
reconfiguración. Un costo fijo para el valor rápido subestimaba
sistemáticamente el costo real de ESE tramo.

**Corregido con dos cambios reales, reemplazando el literal fijo por
una lectura DINÁMICA del `WAITCNT` actual:**
1. `cycle_rom_wait_extra()` (nueva, `src/runtime/cycle_hook.h`, inline):
   lee `WAITCNT` real, devuelve `N_CYCLE_TABLE[ws0_first] - 1`
   (tabla real GBATEK: `0..3 -> 4,3,2,8` ciclos) — asume siempre
   N-cycle (el caso más lento; distinguir N/S real requeriría trackear
   si el acceso anterior fue contiguo, fuera del alcance de esta
   aproximación deliberada). `tools/lifter/codegen.py` ahora emite una
   llamada a esto (en vez de un literal) en el FETCH de cada
   instrucción que vive en ROM — se re-lifteó todo (426/426).
2. El mismo cálculo se aplicó a las transferencias que LEEN de ROM:
   `run_transfer()` (`dma.c`) y `swi_cpuset_common()` (`bios.c`) ahora
   cobran `rom_extra_per_unit` adicional por cada unidad transferida
   cuando `src` cae en `0x08000000-0x09FFFFFF` — GBATEK no distingue
   el origen del acceso para efectos de wait-states, así que una
   transferencia de DMA/CpuSet que lee ROM paga lo mismo que pagaría
   la CPU leyendo esos bytes con LDR.

**Resultado medido:** el punto de la copia del handler ahora ocurre en
el ciclo `323295` (antes `291137`) — una mejora real del **~11%**,
bastante menor de lo esperado dado que la brecha total es ~2.36x.
Investigando por qué la mejora fue tan modesta (con `fprintf` temporal
en varios puntos de la cadena de llamadas, revertido después): **el
99% de ambos valores (291137 y 323295) corresponde a UN SOLO DMA real
grande** (un fill/clear de un buffer — probablemente VRAM o similar,
disparado por `func_080350b4`/`func_08035128`, parte de la
inicialización gráfica de `main()`), cuyo origen NO es ROM (es un
"fill" con valor constante, no una copia) — por eso mi fix de
wait-state de ROM no lo afecta, y ese DMA específico YA estaba
calibrado correctamente antes de esta sesión (GBATEK: 2 ciclos por
unidad, sin wait-state de ROM si el origen no es ROM). El resto del
código (fetches de instrucción normales) SÍ mejoró con mi fix, pero es
una fracción pequeña del tiempo total en este tramo específico.

**Hallazgo más profundo, no resuelto en esta sesión — una limitación
arquitectónica del mecanismo de sincronización, no un simple error de
calibración de costos:** `cycle_tick()` (y por lo tanto
`scheduler_tick()`, que pone al día el hardware simulado) solo se
invoca en labels (`branch_targets` — ver `tools/lifter/codegen.py`),
y las funciones involucradas en este tramo
(`func_08025c0c`/`func_080350a4`/`func_080350b4`/`func_08035128`) son
**estrictamente lineales, sin un solo loop ni label** (confirmado:
`func_080350b4`, 96 bytes/48 instrucciones THUMB, cero
`goto`/`while`/llamadas). Esto significa que el CPU ejecuta TODO este
tramo (incluido el DMA grande) de forma instantánea en términos de
"ciclos de hardware ya simulado" — el hardware solo se pone al día de
golpe en el PRÓXIMO label que aparezca más adelante en la cadena de
llamadas, cruzando potencialmente VARIOS límites de frame de una sola
vez. **Esto implica que el volcado de "frame N" (`scheduler_set_frame_hook`,
entrada anterior) puede capturar un estado de memoria que en
realidad corresponde a trabajo de CPU que, en ciclos reales, ya
avanzó bastante más allá de ese frame** — una comparación "snapshot
por frame" no es completamente fiel en tramos largos sin loops. Cerrar
esto de raíz requeriría más puntos de sincronización (ej. en cada
`return` de función, o cada N instrucciones) — un cambio de diseño
mayor, no una calibración puntual, y no se implementó en esta sesión.

**Conclusión práctica:** las dos mejoras de esta entrada son reales y
correctas (GBATEK), se mantienen, pero NO cierran la divergencia de
`iwram_sha1` del frame 0 contra la traza golden (confirmado
re-corriendo `tests/compare_boot_trace.py`: mismo hash exacto que
antes de estos cambios) — la causa de fondo es más profunda que un
costo mal calibrado. **136/136 tests, 0 regresiones.** Nueva
herramienta reutilizable: `tools/trace/irq_handler_copy_probe.lua`.

### 2026-10-22 (continuación) — Puntos de sincronización periódicos agregados (mejora real, parcial) — y el límite TEÓRICO de este enfoque quedó claro: es una tensión con la decisión deliberada de "pacing aproximado, no cycle-exact"

A pedido explícito del usuario ("agrega mas puntos de sincronización"),
se implementó `PERIODIC_SYNC_INTERVAL = 16` (`tools/lifter/codegen.py`):
`cycle_tick(cpu)` ahora se emite cada 16 instrucciones, SIN importar
si hay un label/loop ahí — antes solo se emitía en `branch_targets`
reales. Esto ataca directamente el "hallazgo más profundo" de la
entrada anterior (funciones largas y estrictamente lineales, sin un
solo loop, dejaban correr el CPU sin ningún chequeo intermedio). Costo
cero adicional en el camino común (mismo chequeo rápido de 2
comparaciones que ya tenía `cycle_tick`, ahora disparado con más
frecuencia). Re-lifteado 426/426, **136/136 tests, 0 regresiones**.

**Resultado medido, real pero parcial:** el hash de `iwram_sha1` del
frame 0 SÍ cambió (confirma que el cambio tiene un efecto real y
observable en el contenido de memoria capturado por frame), y la
comparación byte a byte contra una traza fresca de BizHawk mejoró de
**475 a 424 bytes** distintos en IWRAM — pero sigue divergiendo desde
el mismo offset (`0x03001ba0`, `_user_irq_handler`), y el ciclo
ABSOLUTO en que `main()` llega a su primer `VBlankIntrWait` real no
cambió en absoluto (`11152064`, idéntico a la entrada anterior) — como
se esperaba: los puntos de sincronización periódicos NO cambian
CUÁNTO cuesta nada, solo CADA CUÁNTO se chequea.

**Por qué no alcanza, con la causa raíz entendida con precisión esta
vez:** un chequeo cada 16 instrucciones sigue dejando que el CPU
ejecute HASTA 15 instrucciones *después* del último chequeo de forma
completamente irreversible (su efecto en memoria ya ocurrió) antes de
que el hardware tenga la oportunidad de "alcanzarlo". Si la escritura
que nos interesa (la copia del handler) cae en esa ventana de hasta 15
instrucciones sin chequear, el snapshot de "frame N" la ve
igual que antes. **La única forma de garantizar un snapshot 100% fiel
por frame es chequear ANTES de CADA instrucción (intervalo=1), lo cual
es, en la práctica, interpretar instrucción por instrucción con
sincronización de hardware real en cada paso — exactamente el modelo
"cycle-exact" que este proyecto decidió DELIBERADAMENTE no perseguir**
(documentado repetidamente: "esto NO modela ciclos exactos... es una
aproximación para que el *pacing* relativo sea razonable"). Esto no es
un límite de implementación que se pueda ajustar con más esfuerzo —
es una tensión real entre dos objetivos: fidelidad exacta de snapshot
vs. simplicidad/rendimiento del modelo de ciclos. `PERIODIC_SYNC_INTERVAL`
queda como una perilla real y documentada (bajarlo mejora la fidelidad
de forma medible, a costa de más llamadas a `cycle_tick`) — 16 es un
punto intermedio razonable, no un valor final cerrado.

**No se bajó el intervalo más allá de 16 en esta sesión** — hacerlo
(especialmente a 1) es un cambio de filosofía del proyecto, no una
mejora incremental, y debe decidirse explícitamente con el usuario
antes de implementarse. **136/136 tests, 0 regresiones.**

### 2026-10-22 (continuación) — HITO: el frame 0 coincide EXACTO con la traza golden real — `PERIODIC_SYNC_INTERVAL=1` + Forced Blank + `DISPCNT` inicial

El usuario, sin tener el conocimiento técnico para evaluar el
trade-off de la entrada anterior, delegó la decisión explícitamente
("tu toma las decisiones"). Se decidió bajar
`PERIODIC_SYNC_INTERVAL` de 16 a **1** (`tools/lifter/codegen.py`):
`cycle_tick(cpu)` ahora corre después de CADA instrucción, sin
excepción. Razonamiento: (a) es la única forma de garantizar
fidelidad 100% del snapshot por frame (ya probado matemáticamente en
la entrada anterior), (b) el overhead medido es insignificante en la
práctica — re-lifteado 426/426 (~70s), `ctest` completo sigue
corriendo en ~7s (136/136), y `test_boot` (120 frames reales) corre
en 0.6s — nada de esto es un juego interactivo en tiempo real todavía
(no existe la capa de plataforma SDL de la Fase 6), así que no hay
ningún requisito de 60 FPS real que este cambio pudiera poner en
riesgo. El modelo de COSTOS sigue siendo aproximado (no cambia
`estimate_cycles()`), solo cambió la GRANULARIDAD de cuándo se
chequea.

**Resultado inmediato: `iwram_sha1`/`ewram_sha1`/`vram_sha1`/
`palram_sha1`/`oam_sha1` del frame 0 pasaron a coincidir EXACTO con
la traza golden** (confirmado con `tests/compare_boot_trace.py`) — la
única divergencia restante era `screen_sha1`.

**Investigada y corregida la divergencia de pantalla, un bug real
nuevo (NO relacionado con ciclos):** comparando los píxeles crudos
(`frame0_screen.bin` nuestro vs el PNG real decodificado de BizHawk),
hardware real muestra la pantalla **completamente BLANCA** en el
frame 0; nuestra simulación mostraba **completamente NEGRA**. Causa:
`DISPCNT` (`0x04000000`, GBATEK "LCD I/O Registers") tiene el bit 7
("Forced Blank" — fuerza la pantalla a blanco puro, sin dibujar nada
de VRAM/paleta/OAM, hasta que el juego lo desactiva una vez que
termina de configurar los gráficos) **activado por el BIOS real antes
de que el juego tome control** — exactamente el mismo patrón de bug
ya encontrado con `KEYINPUT` (ver la entrada "GIRO MAYOR" de esta
sesión): el `memset` genérico de `bus_init()` deja `DISPCNT` en
`0x0000` (Forced Blank desactivado, mostrando el backdrop de la
paleta — también en `0x0000` = negro), en vez del valor real de
reposo. **Corregido con dos cambios:**
1. `src/runtime/compositor.c`: implementado el bit de Forced Blank —
   si está activo, el framebuffer se llena de blanco puro (`0x7FFF`
   BGR555) y se retorna sin dibujar nada más (GBATEK: Forced Blank
   ignora TODAS las capas).
2. `src/runtime/bus.c`, `bus_init()`: `mem_write16(0x04000000, 0x0080)`
   junto al fix de `KEYINPUT` ya existente — mismo criterio, mismo
   patrón.

**Resultado final: el frame 0 completo (las 6 regiones del
`CSV_HEADER`) coincide EXACTO con `tests/golden/boot_120.csv` —
primera vez que esto pasa en toda la Fase 5.** La comparación ahora
reporta su primera divergencia real en el **frame 1** (`ewram_sha1`),
consistente con el criterio de Fase 2 ("corrigiendo la primera
divergencia cada vez") — queda como el próximo paso real, no
investigado en esta entrada.

**136/136 tests, 0 regresiones.**

### 2026-10-22 (continuación) — Divergencia del frame 1: misma brecha de timing, pista real identificada (wait-states de EWRAM), implementación revertida por un defecto de diseño real encontrado a tiempo

**Diagnóstico:** solo 30 bytes distintos en `ewram` del frame 1 (contra
cientos/miles de divergencias anteriores) — un progreso real. Con
backtrace de `gdb` (misma técnica ya establecida): `func_08027b88`
(llamada desde la cadena de inicialización de `main()`, probablemente
construyendo la free-list de un allocator de memoria) escribe un
puntero real (`0x02003020`) a `0x02002810`. **Medido con un nuevo
probe de BizHawk** (`tools/trace/ewram_f1_probe.lua`,
`event.onmemorywrite` + `emu.totalexecutedcycles()`): esta escritura
ocurre en el ciclo real `688412` (frame 3); nuestra simulación la
hacía en el ciclo `324874` (frame 1) — **brecha de ~2.12x, la MISMA
magnitud ya medida para la copia de `_user_irq_handler`** (pista de
que es sistémico, no aislado).

**Pista real identificada, respaldada por GBATEK:** "CPU Memory Access
Cycles" documenta que EWRAM (Work RAM de 256K) tiene un bus de 16
bits con **3 ciclos para accesos de 8/16 bits y 6 para 32 bits** por
defecto — mucho más lento que el 1 ciclo "gratis" que
`CYCLE_BASE`/`CYCLE_LOAD_FIRST`/`CYCLE_STORE_EACH` asumen (el caso
IWRAM). Como gran parte de las estructuras de datos del juego viven
en EWRAM, subestimar sistemáticamente este costo explicaría
perfectamente una brecha repetida de la misma magnitud en puntos
completamente distintos de la ejecución.

**Implementación intentada, y un defecto de diseño real encontrado
ANTES de confirmarla — revertida por completo:** se agregó
`cycle_ewram_access_extra()` (`cycle_hook.h`) y se aplicó directamente
dentro de `mem_read8/16/32`/`mem_write8/16/32` (`bus.c`) — el único
lugar que conoce la dirección real en tiempo de ejecución, cubriendo
automáticamente DMA/CpuSet/código normal sin tener que parchar cada
uno. **136/136 tests pasaron tras arreglar una regresión esperada en
`test_scheduler`** (su setup escribía a EWRAM y ya no era "gratis" —
se corrigió fijando el punto base explícito, un fix de robustez
correcto en sí mismo). Pero al correr la comparación completa, el
comportamiento cambió DRÁSTICAMENTE y de forma inconsistente entre
corridas del MISMO binario (120 frames naturales con 0
`VBlankIntrWait` reales vía `compare_boot_trace.py`, pero 78 corriendo
`test_boot.exe` directo) — **la causa: `mem_read8/16/32` son funciones
GENÉRICAS del bus, usadas por MÁS que solo "código de CPU lifteado"**:
1. `compositor_render_frame()` (el PPU, que en hardware real es una
   **unidad de hardware PARALELA e INDEPENDIENTE de la CPU** — su
   trabajo NUNCA consume ciclos de CPU reales) ahora cobraba ciclos de
   CPU por leer VRAM/paleta/datos vía `mem_read*`.
2. **El propio mecanismo de diagnóstico** (`dump_region()` en
   `test_boot.c`, que vuelca 262144+ bytes de EWRAM por frame para
   comparar contra la traza golden) usaba `mem_read8()` para "mirar"
   la memoria — con el costo agregado, el ACTO DE OBSERVAR/VOLCAR el
   estado para comparación **alteraba el propio estado que se
   pretendía comparar** (cientos de miles de ciclos fantasma solo por
   tener `BOOT_TRACE_OUT_DIR` seteada).

**Esto NO es un bug puntual que se arregle con un ajuste — es un
defecto de diseño real: el bus no distingue "acceso que representa
trabajo de CPU" de "acceso de un observador externo o de otro
hardware simulado en paralelo".** Corregirlo de raíz requeriría una
API separada en el bus (ej. `bus_peek*()` sin costo, para PPU/
diagnóstico/herramientas, vs `mem_*()` con costo, para código
lifteado real) — un cambio de arquitectura, no una calibración
puntual. **Se revirtió el cambio por completo** (confirmado con
`git diff` vacío en los 3 archivos tocados) en vez de intentar un
parche rápido sobre un diseño que ya demostró tener este problema —
consistente con CLAUDE.md ("nunca hacer trampa... investigar la causa
raíz"): preferible documentar el hallazgo con precisión y dejar la
implementación correcta para cuando se diseñe la separación de APIs,
que parchear alrededor del síntoma.

**Estado final: igual que antes de esta entrada — frame 0 exacto,
primera divergencia real en frame 1 (`ewram_sha1`). 136/136 tests, 0
regresiones** (confirmado re-corriendo todo tras el revert completo).
Nueva herramienta reutilizable: `tools/trace/ewram_f1_probe.lua`.

## 2026-10-22 — Wait-states de EWRAM, segundo intento: costo atribuido por quien llama, no por el bus (arregla el defecto de diseño, no cierra la brecha)

Continuación directa de la entrada anterior. La lección de ese intento
fallido fue clara: `mem_read*/mem_write*` (`bus.c`) son compartidas por
tres consumidores con necesidades DISTINTAS — código de CPU lifteado
(debe costar ciclos), el controlador de DMA (`dma.c`, YA tiene su
propio modelo de costo calibrado por transferencia completa,
`generic_cost`) y observadores no-CPU (PPU/diagnóstico, nunca deben
costar nada). Cobrar dentro del bus genérico rompe a los otros dos.

**La solución real no es separar la API del bus — es aplicar al DATO
accedido el mismo patrón que ya funciona para el FETCH de instrucción
(`cycle_rom_wait_extra()`): que el costo lo emita quien genera el
acceso, no la función de bus que lo ejecuta.** `cycle_rom_wait_extra()`
ya probó este patrón para el costo de traer la instrucción misma desde
ROM — `tools/lifter/codegen.py` lo emite condicionalmente SOLO cuando
`insn.address` cae en ROM, nunca desde `dma.c` ni desde el compositor.
Se repite el mismo patrón para el costo del DATO:

- **`cycle_mem_access_extra(addr, size_bytes)`** (nueva, `cycle_hook.h`,
  inline): dado un `addr` RUNTIME (a diferencia de `cycle_rom_wait_extra()`,
  que no necesita ninguno porque el wait-state de ROM depende de
  WAITCNT, no de la dirección), devuelve el sobrecargo real si `addr`
  cae en EWRAM (`0x02000000`-`0x02FFFFFF`): GBATEK "CPU Memory Access
  Cycles" — EWRAM tiene bus externo de 16 bits con 2 wait-states FIJOS
  de fábrica (NO configurables vía WAITCNT, a diferencia de ROM) → 3
  ciclos reales para 8/16 bits, 6 para 32 bits. El modelo ya cuenta 1
  ciclo "gratis" por acceso (calibrado para el caso IWRAM), así que el
  extra es 3-1=2 (8/16 bit) o 6-1=5 (32 bit). Otras regiones (VRAM,
  paleta, OAM, I/O) también tienen wait-states reales por GBATEK, pero
  NINGUNA se midió todavía como causa de una divergencia real — se
  dejan en 0, deferidas, para no adivinar números sin verificar
  (CLAUDE.md).
- **`tools/lifter/codegen.py`**: en la traducción de los ops `LOAD` y
  `STORE` (`_translate_op`), se emite `g_cpu_cycles +=
  cycle_mem_access_extra(addr_expr, size);` justo antes del
  `mem_read*`/`mem_write*` real. `addr_expr` se evalúa dos veces (acá y
  en el acceso real) a propósito: para un `LOAD`/`STORE` de p-code,
  siempre es una expresión pura (registro/constante/suma), nunca tiene
  efectos de lado (ver `_expr()`) — evaluarla dos veces es seguro y más
  simple que capturarla en una variable temporal.
- **`dma.c`, `compositor.c`, `test_boot.c` (diagnóstico): SIN CAMBIOS.**
  Nunca pasan por el código generado por `codegen.py`, así que nunca
  emiten esta llamada — cero riesgo de repetir la contaminación del
  intento anterior.

**Verificación incremental:** `lift_all.py` + `gen_dispatch_table.py`
(426/426 funciones, sin errores de traducción) → rebuild completo →
`ctest`: **136/136 (sin regresiones)** → `compare_boot_trace.py`:
**frame 0 sigue exacto** (las 6 regiones, sin cambios) — confirma que
el costo nuevo no afecta nada antes de que exista una escritura real a
EWRAM en el camino de arranque.

**Resultado en frame 1: el hash de EWRAM NO CAMBIÓ**
(`009c6e9aaa30d76e22b66514fcb97f3df0f70eb2`, idéntico al de antes de
este cambio). Es decir: el modelo es ahora arquitectónicamente correcto
(costo atribuido por quien llama, sin contaminar DMA/PPU/diagnóstico),
pero **el wait-state de EWRAM por sí solo no alcanza para cerrar la
brecha de ~2.12x medida contra BizHawk** (la pista de la entrada
anterior era real, pero no es la causa dominante, o la causa dominante
está concentrada en accesos que NO son data-LOAD/STORE a EWRAM — ej.
costo de instrucciones puramente aritméticas en loops, que
`estimate_cycles()` nunca midió contra hardware real más allá de la
tabla de 15 patrones a mano). **No se intentó "ajustar" el número para
que el hash calzara — eso sería exactamente el "hacer trampa" que
CLAUDE.md prohíbe; se deja documentado como una corrección real,
confirmada insuficiente por sí sola, con la causa dominante del ~2.12x
todavía sin identificar.**

**Decisión: se mantiene el cambio** (es una corrección real y
verificada de GBATEK, no regresiona nada, y deja el bus más fiel sin
el defecto de diseño del intento anterior) — a diferencia de la entrada
previa, esta vez no hay nada que revertir: el cambio es arquitectónicamente
sano, solo insuficiente en magnitud. **Próximo paso real para cerrar
frame 1:** medir con un probe de BizHawk (mismo patrón que
`ewram_f1_probe.lua`/`exec_probe.lua`) CUÁNTAS instrucciones reales
ejecuta el hardware real entre el boot y el punto de la escritura
divergente, comparado con cuántas ejecuta nuestro modelo — eso
localizaría si la brecha restante es "nuestras instrucciones cuestan
muy poco en promedio" (ALU) o "estamos saltándonos/ejecutando de más
alguna rutina" (lógica), en vez de seguir adivinando qué región de
memoria falta calibrar.

## 2026-10-22 (continuación) — La causa dominante del ~2.12x era el DMA, no la CPU: wait-states de EWRAM/región aplicados a `dma.c` cierran casi toda la brecha

Siguiendo el paso sugerido en la entrada anterior, en vez de un probe de
BizHawk se usó un `fprintf` temporal en `run_transfer()` (`dma.c`,
revertido después de medir) que imprime `src`/`dst`/`count`/
`g_cpu_cycles` para toda transferencia inmediata con `count > 500` —
mucho más rápido que instrumentar BizHawk para esta pregunta puntual
("¿qué DMA concentra el costo?").

**Resultado: el arranque hace 4 transferencias de DMA grandes para
limpiar memoria (patrón estándar de crt0, origen fijo = un word en la
pila, destino incremental):**

| destino | unidades | tamaño | `g_cpu_cycles` antes (previo a este fix) |
|---|---|---|---|
| IWRAM `0x030015b0` | 6612 | 32 bit | 96101 |
| **EWRAM `0x020027f8`** | **62978** | **32 bit** | **109375** |
| VRAM `0x06000000` | 49152 | 16 bit | 235415 |
| Paleta `0x05000000` | 512 | 16 bit | 334356 |

El fill hacia EWRAM (limpia ~246 KB, casi toda la región) por sí solo
agrega `2 + 62978*2 = 125958` ciclos con el modelo viejo ("2 ciclos por
unidad" genérico, sin wait-state de destino) — **el 99% del total
acumulado hasta ahí, igual que ya se había notado para la copia de
`_user_irq_handler`** (entrada del 2026-10-22, calibración de ROM: "el
99% de ambos valores corresponde a UN SOLO DMA real grande"). Este es
el MISMO DMA, visto desde el otro extremo: aquella vez no se identificó
cuál era ni por qué costaba tan poco realmente.

**La causa real: `dma.c` solo cobraba wait-state extra cuando el
ORIGEN era ROM (`rom_extra_per_unit`) — nunca cuando el DESTINO (o un
origen no-ROM) era una región con wait-state real, como EWRAM.**
GBATEK "DMA Transfers" no exceptúa al controlador de DMA de los
wait-states de memoria — un DMA que escribe a EWRAM paga el mismo
sobrecargo que pagaría la CPU escribiendo esos mismos bytes con STR.
Esto es exactamente el mismo mecanismo ya usado para
`cycle_mem_access_extra()` (LOAD/STORE lifteados, entrada anterior de
hoy) aplicado ahora al costo de DMA: `dst_extra_per_unit =
cycle_mem_access_extra(dst, unit_size)`, `src_extra_per_unit =
rom_extra_per_unit + cycle_mem_access_extra(src, unit_size)`, sumados
al "2 ciclos por unidad" base en `generic_cost`/`fifo_special_cost`.
Para el fill de EWRAM: extra real = 5 ciclos/unidad (32-bit) → costo
correcto = `2 + 62978*(2+5) = 440848` ciclos, **3.5x más que el valor
viejo**.

**Verificación:** `ctest` → **136/136, 0 regresiones**. Frame 0 sigue
exacto. Se repitió la medición directa del punto ya conocido
(`0x02002810`, la escritura del free-list de `func_08027b88`) con un
`fprintf` temporal en `mem_write32` (revertido después): **ahora ocurre
en el ciclo `652599`** (antes `324874`), contra el real `688412`
(BizHawk, medido en la entrada anterior) — **brecha reducida de ~2.12x
a ~1.055x (~5.5%)**. Mejora enorme y real, sin ajustar ningún número a
mano para que calzara — el valor `5` (y el `2`/`cycle_rom_wait_extra()`)
viene directo de GBATEK, no de probar hasta que el hash coincidiera.

**Efecto colateral esperado y aceptado: la comparación de frame 1 ahora
diverge en `iwram_sha1` en vez de `ewram_sha1`.** Investigado con
`tools/trace/record_trace.lua` (3 frames reales, diff en Python byte a
byte): el real cambia EXACTAMENTE 1 byte entre frame 0 y frame 1 de
IWRAM (`0x03007dec`: `0xab`→`0xaf`), un valor que vive justo al lado
de los dos words de la pila que `main()` usa como "valor de fill" de
los DMA de arriba (`0x03007de0`/`0x03007de8`) — muy probablemente
contenido TRANSITORIO de la pila (una variable local de vida corta en
el mismo stack frame), no un contador persistente real. **Confirmado:**
el mismo byte, en el MISMO hardware real, cae a `0x00` ya en el frame 2
(diff frame1→frame2 contra el mismo probe) — un contador real
persistente no haría eso. Nuestra simulación llega a `0x00` en ese
mismo byte por un camino distinto (frame 2 también, vía la ruta
normal), así que ambos "convergen a basura distinta" — exactamente el
comportamiento esperable de memoria de pila sin inicializar, no un bug
de lógica real. **No se investigó más a fondo ni se tocó la
comparación/golden para ocultarlo** (CLAUDE.md prohíbe modificar
`tests/golden/` sin pedido explícito, y enmascarar bytes "molestos"
sería la misma trampa prohibida) — se documenta como una limitación
conocida de comparar memoria de pila sin inicializar byte a byte.

**La divergencia real siguiente, mucho más interesante:** el mismo
diff (frame 1→2 real) muestra una ráfaga de **680 bytes** que cambian
en IWRAM a partir de `0x03001980` — casi seguro la inicialización de
alguna tabla del motor de sonido (Sappy/M4A, ver `docs/HARDWARE.md`),
dado el rango de direcciones y que ocurre poco después del arranque.
**No investigado todavía** — queda como el próximo paso real (reemplaza
"decidir sobre bus_peek*()", que ya no aplica, y reemplaza también
"localizar la causa dominante del ~2.12x", ya localizada y corregida
en esta entrada). **136/136 tests, 0 regresiones.**

## 2026-10-22 (continuación) — Investigada la ráfaga de IWRAM del frame 2: resulta ser DOS cosas distintas — ruido de pila real (no-bug, confirmado) + un contador de slots de guardado que avanza ~3x más rápido que el real (bug real, localizado, no corregido todavía)

A pedido del usuario ("sigue nomas, aun me queda sesion"), se investigó
la ráfaga de ~680 bytes en IWRAM (`0x03001980`+) identificada en la
entrada anterior como la siguiente divergencia real. Herramienta:
`tools/trace/record_trace.lua` corrido dos veces por separado (3 y 15
frames, scratch temporal, nunca commiteado — CLAUDE.md principio 5) +
diff byte a byte en Python contra los dumps de `test_boot.c`
(`BOOT_TRACE_OUT_DIR`).

**Primer resultado, el más importante: la tabla de 680 bytes en
`0x03001980` YA COINCIDE EXACTO con hardware real en el frame 2** —
el fix de wait-states de DMA de la entrada anterior la corrigió de
paso (no se tocó nada nuevo para esto). Lo que queda son dos grupos de
divergencia mucho más chicos, investigados por separado:

**Grupo 1 — `0x03007ce7`-`0x03007de0` (hasta ~250 bytes): CONFIRMADO
ruido real de pila sin inicializar, NO es un bug.** Se corrieron DOS
capturas reales SEPARADAS de BizHawk (mismo ROM, mismo "sin input") y
se compararon frame a frame: **frame 0 y frame 1 coinciden
perfectamente byte a byte entre las dos corridas reales** (0 diffs),
pero **a partir del frame 2 las dos corridas REALES discrepan entre
SÍ** (136 bytes de diferencia, exactamente en este mismo rango de
direcciones) — **el propio hardware de referencia no es reproducible
en esta zona de memoria.** Esto demuestra, sin ambigüedad, que
comparar hashes byte-exactos contra una traza golden fija en esta
región nunca puede "pasar" de forma significativa: la traza golden
capturó UNA realización arbitraria de contenido de pila no
inicializado, y ni siquiera el emulador de referencia la reproduce dos
veces. **No se investigó la causa exacta de la no-determinismo de
BizHawk** (fuera del alcance de este proyecto — es un comportamiento
del emulador de referencia, no de nuestro recomp) **ni se modificó
`tests/golden/` ni se intentó enmascarar esta región** (CLAUDE.md
prohíbe tocar `tests/golden/` sin pedido explícito, y "ignorar bytes
molestos" sería la misma trampa que prohíbe el principio 2) — queda
documentado como una limitación conocida y aceptada de la metodología
de comparación byte-exacta para memoria de pila genuinamente sin
inicializar.

**Grupo 2 — `0x03005d80` (4 bytes, justo antes del buffer de guardado
EEPROM en `0x03005d90`): divergencia REAL, localizada con precisión,
NO corregida todavía.** Con `gdb` (mismo patrón ya usado varias veces
esta sesión: `abort()` condicional en `write_byte()`, revertido
después) se encontró la cadena completa: `main` (`func_08025c0c`) →
`func_08037c0c` → **`func_08037b90`** (el loop real de 4 slots de
guardado, ya documentado en `docs/HARDWARE.md` línea 72) →
`func_08037e9c` → `func_08037fec` ("probable carga desde el chip
EEPROM", `docs/HARDWARE.md` línea 67) → `func_0803804c` (una utilidad
genérica: copia un word de `[r2]` a `[r1]` y llama a
`func_0804c8f4` vía un dispatch indirecto). **Ninguna función de esta
cadena dispara una transferencia de DMA ni llama a `VBlankIntrWait`**
(se revisó el C generado de las 4 funciones buscando `bios_swi`/
escrituras a los registros de DMA3 — ninguna) — descarta la hipótesis
inicial de que fuera latencia real del protocolo de EEPROM.

**Medido con un `fprintf` temporal (revertido) en `write_byte()`:**
esta dirección recibe una secuencia de escrituras con un intervalo
MUY regular de **981456 ciclos** entre cada una (valores observados:
`4`, `0`, `1`, `0`, ...). **Comparado con la trayectoria REAL**
(`record_trace.lua`, 15 frames): el valor real en `0x03005d80` se
queda en `0` hasta el frame 8, pasa a `1` en el frame 9, a `2` en el
frame 12 — **sube de a 1 cada ~3 frames reales (~842688 ciclos),
nunca llega a mostrar `4` en ningún frame observado**. Nuestro modelo,
en cambio, **ya muestra `4` en el frame 3** — mucho antes de lo que
tardaría el hardware real en llegar siquiera a `1`. **No es que
nuestro modelo tarde más en LIMPIAR la bandera (conclusión preliminar
de hoy más temprano, descartada) — es que entra a este loop/avanza su
contador MUCHO ANTES que el hardware real**, con un período
POR-INCREMENTO parecido en magnitud (981456 vs ~842688 ciclos) pero un
punto de ARRANQUE completamente distinto. Esto apunta a que la causa
real está en algo ANTERIOR a esta función en la cadena de arranque —
probablemente relacionado con el mismo tipo de brecha de timing ya
corregido hoy (DMA), pero en otro punto todavía no identificado, no en
este loop puntual.

**No corregido — queda como el próximo paso real, con una pista
precisa:** medir con un probe de BizHawk cuántas instrucciones/ciclos
reales transcurren entre el arranque y la PRIMERA entrada a
`func_08037b90` (o a `func_0803804c`), comparado con nuestro modelo,
para encontrar qué parte del camino de arranque anterior a este loop
todavía corre demasiado rápido. **136/136 tests, 0 regresiones**
(ningún cambio de código quedó de esta investigación — fue pura
instrumentación temporal, revertida).

## 2026-10-22 (continuación) — Corregido el malentendido de la entrada anterior (NO entramos antes al loop, es AL REVÉS) y localizada la cadena de llamadas exacta donde se concentra la sobrecarga de ~188000 ciclos

A pedido del usuario ("continua nomas"), se siguió la pista dejada en
la entrada anterior con el nuevo `tools/trace/exec_cycles_probe.lua`
(variante de `exec_probe.lua` que además reporta
`emu.totalexecutedcycles()` en cada ejecución real de una dirección —
herramienta nueva, commiteada).

**Primer hallazgo: la conclusión de la entrada anterior estaba
invertida.** Midiendo el ciclo real de la PRIMERA ejecución de
`func_08037c0c` (entrada a la cadena del loop de guardado): real =
`689174`, nuestro = `653514` — **vamos ADELANTE, no atrás, en este
punto** (consistente con el ~5.5% ya medido en el checkpoint de
`0x02002810`). El salto grande pasa DESPUÉS: la entrada a
`func_08037b90` (el siguiente paso real de la cadena) es real=`705155`,
nuestro=`841417`. Es decir: **entre `func_08037c0c` y `func_08037b90`,
el hardware real solo gasta `705155-689174=15981` ciclos, pero nuestro
modelo gasta `841417-653514=187903` — casi 12x más**, concentrados
en lo que hay EN MEDIO (no en cuándo arrancamos).

**Cadena de llamadas exacta (con `gdb`, breakpoints + conteo de hits,
sin modificar ningún archivo fuente — solo scripts `.gdb` en
scratchpad):**
```
func_08037c0c
  loop real de 4 iteraciones (r5: 0->3, confirmado por el patron CMP+BLE del p-code)
  -> func_0803801c (r1=5, CONSTANTE, no depende de datos de ningun slot)
       loop interno de 5 iteraciones (r4: 5->0)
       -> func_0804ccb0  (22 llamadas totales medidas)
            -> func_0804cbe0
                 loop interno
                 -> func_0804c9bc  (24 llamadas totales, funcion de ~85 instrucciones,
                                     hace una comparacion/lookup contra una tabla de ROM,
                                     RAPIDA en la mayoria de los casos)
                      -> func_0804c93c (llamada 2 veces desde aca, RAPIDA)
                 -> func_0804cc78
                      -> func_0804ca80  (**func_0804ca80(cpu) -- 1485 LINEAS generadas,
                                          la funcion mas grande de toda esta cadena**,
                                          multiples loops anidados leyendo mem_read8 de un
                                          puntero con el tag "_0x4b400" y escribiendo
                                          mem_write16 a otro -- patron clasico de
                                          RENDERIZADO DE TEXTO caracter-por-caracter a un
                                          tilemap (probablemente el resumen de cada slot de
                                          guardado: nombre de familia, dinero, etc.))
                           -> func_0804c93c (la llamada "lenta" que se media como el
                                              "tercer llamado" -- en realidad pertenece a
                                              ESTE camino, no al de func_0804c9bc. Se
                                              descartó con un breakpoint directo que la
                                              hipotesis inicial -- un busy-wait sobre
                                              DMA3CNT_H, 0x040000DE bit 15 -- fuera la causa:
                                              el breakpoint puesto DENTRO de ese loop de
                                              polling (func_0804c93c.c:348) NUNCA se disparo
                                              en toda la corrida -- esa rama condicional
                                              jamas se toma, asi que el busy-wait de DMA3 NO
                                              es el camino caliente real.)
```

**Conclusión de esta pasada: la sobrecarga de ~188000 ciclos se concentra
en `func_0804ca80` — una función de renderizado de texto/tiles grande,
con bucles cuyo límite depende de datos (longitud de texto o tamaño de
tabla), no de constantes fijas como los loops ya medidos arriba.**
No se llegó a medir el límite exacto de sus loops ni a confirmar si el
sobrecosto real está en:
  (a) que el límite de sus loops sea más grande en nuestro modelo que
      en el real (ej. una longitud de string mal calculada), o
  (b) que el costo POR INSTRUCCIÓN de este tipo de código (loops
      ALU-densos con muchos `mem_read8`/`mem_write16` de 1-2 bytes,
      pocos accesos de 32 bits) esté sobreestimado por
      `estimate_cycles()`/estructura de costos de `codegen.py`
      (candidato ya sospechado desde la entrada del 2026-10-22
      original de "causa dominante").

**No se corrigió nada en esta pasada — es investigación pura.** Se
descartó explícitamente una hipótesis (el busy-wait de DMA3) con
evidencia directa (breakpoint nunca disparado), lo cual en sí mismo es
valioso: evita que una futura sesión pierda tiempo por ese camino.
**Próximo paso real:** medir el tamaño real del string/tabla que
`func_0804ca80` procesa en cada llamada (via `gdb`, inspeccionando el
puntero `_0x4b400` al entrar a la función) y comparar cuántas veces
itera cada uno de sus loops anidados en nuestro modelo — si el conteo
de iteraciones coincide con lo esperado (ej. longitud real de un
nombre de familia/Sim, probablemente corto), la causa es (b) — costo
por instrucción mal calibrado para este patrón de código — y ahí sí
se podría considerar ajustar `CYCLE_BASE`/`CYCLE_LOAD_FIRST`/etc. en
`codegen.py` con una justificación GBATEK real, no un ajuste a ciegas.
**136/136 tests, 0 regresiones** (pura instrumentación con `gdb`,
ningún archivo fuente tocado esta vez — solo scripts `.gdb` de un solo
uso en el directorio de scratch, nunca commiteados). Nueva herramienta
reutilizable commiteada: `tools/trace/exec_cycles_probe.lua`.

## 2026-10-22 (continuación) — HITO: primer build jugable real (`sims_play`), SDL2 integrado, se ve y se juega (adelanta parte de la Fase 6)

El usuario pidió explícitamente jugar ("vo dale noma, que quiero puro
jugar") — en ese momento no existía NINGÚN loop en tiempo real: solo
`test_boot.c` (un arnés de test que corre el runtime tan rápido como
puede y vuelca bytes a disco, sin ventana ni entrada de teclado real).
Jugar requiere la capa de plataforma completa, que es trabajo de Fase
6 (todavía no arrancada formalmente) — se decidió adelantar la pieza
mínima necesaria (ventana + input + ritmo real) ahora mismo, en vez de
seguir cazando el costo-por-instrucción de `func_0804ca80` (que de
todos modos no bloquea ver el juego corriendo — ver la entrada
anterior).

**SDL2 integrado vía CMake `FetchContent`** (release 2.30.9, tarball
oficial de GitHub) — este entorno no tenía SDL2 disponible por ningún
gestor de paquetes (MSYS2/vcpkg) al momento de integrarlo, así que se
compila desde la fuente como parte del build (`SDL_SHARED=OFF`,
`SDL_STATIC=ON`, linkeado estático vía el target `SDL2::SDL2-static`
— **no** `SDL2::SDL2`/`SDL2::SDL2main`: esa combinación hacía fallar
el link sin ningún mensaje de error útil del linker de MinGW en este
entorno, `SDL2::SDL2-static` directo funcionó al primer intento). Sigue
siendo la única dependencia externa real del proyecto (CLAUDE.md
principio 4).

**Arquitectura nueva, mínima, reusando infraestructura YA existente de
Fase 4/5 sin cambiar nada del runtime:**
- `src/platform/sdl_platform.{h,c}` (nuevo): ventana+renderer+textura
  SDL2 (240x160 real, escala x3 en pantalla), conversión BGR555→RGB888
  (misma replicación de bits 5→8 que ya usa `dump_screen()` de
  `test_boot.c`, así que lo que se ve en pantalla es el mismo color ya
  verificado contra la traza golden), mapa de teclado real→botones
  reales (flechas=d-pad, Z/X=A/B, Enter=Start, Backspace=Select, A/S=L/R
  — convención de plataforma, no de hardware, documentada en el propio
  archivo), y el freno de reloj de pared a 59.7275 Hz real (GBATEK:
  16.78 MHz / 280896 ciclos por frame) — sin este freno el juego
  correría tan rápido como el host pudiera, imposible de jugar.
- **El punto de enganche real es `scheduler_set_frame_hook()`**
  (ya existía desde la Fase 5, pensado originalmente para los volcados
  de traza de `test_boot.c`) — se registra `platform_present_and_poll`
  ahí directo, sin tocar `scheduler.c` para nada: se llama una vez por
  cada VBlank NATURAL real, exactamente el punto correcto para
  presentar un frame, leer teclado, y pausar hasta el próximo tick real.
- `src/main_play.c` (nuevo): mismo patrón de inicialización que
  `test_boot.c` (`bus_init`, `cycle_set_tick_hook(scheduler_tick)`,
  `dispatch_set_presync_hook`, `bios_set_vblank_wait_hook`), sin
  `setjmp`/`longjmp` (no hace falta: la salida real es
  `platform_present_and_poll()` llamando `exit()` ante un `SDL_QUIT`).
  Acepta la ruta de la ROM como argumento opcional (`argv[1]`).
- `CMakeLists.txt`: nuevo target `sims_play`, dentro del mismo bloque
  `if(EXISTS DISPATCH_TABLE_FILE)` que ya protege `test_boot` (necesita
  `generated/*.c`, que no se commitea).

**Verificado visualmente (no solo "compila"): corre, muestra la
pantalla real de selección de idioma (English/Nederlands/Français/
Deutsch/Italiano/Español con las banderas), y ANIMA en tiempo real**
(dos capturas de pantalla con 5 segundos de diferencia muestran las
banderas en posiciones distintas — confirma que el loop de verdad
avanza frame a frame, no es una imagen estática). Proceso estable
(~49 MB, sin crashear) corriendo varios segundos seguidos sin errores
en stderr. **136/136 tests siguen pasando — 0 regresiones, `sims_play`
es un target nuevo que no toca ningún archivo del runtime ya
verificado.**

**Lo que NO tiene todavía (deferido, documentado para no prometer de
más):** audio (silencio — `audio.c` ya está implementado desde Fase 4
pero no hay salida real de sonido via `SDL_AudioDeviceID` todavía),
persistencia de guardado a disco (el buffer EEPROM vive solo en RAM,
`save.c`, ver Fase 0/Decisión 2026-10-19), y la brecha de timing
residual ya documentada (~5.5% general, con el caso puntual de
`func_0804ca80` todavía sin resolver) — jugable no significa
cycle-exact, y puede haber glitches sutiles de timing en el camino.

## 2026-10-22 (continuación) — Primer input real del usuario encuentra 4 funciones nuevas nunca alcanzadas por el análisis estático; resueltas con el flujo ya existente (`discover_and_lift.py`), cero sorpresas de metodología

El usuario probó `sims_play` y reportó que la ventana se cerraba sola
al apretar las flechas. **No era un crash nativo real** — era
exactamente el comportamiento ya documentado de `dispatch_call()`
cuando encuentra una dirección de salto/llamada indirecta que el
análisis estático de Fase 1 nunca catalogó (`"direccion no resuelta...
el interprete de respaldo todavia no existe"`, `abort()` intencional):
hasta ahora **nadie había presionado nunca una tecla de verdad** en
toda la Fase 5 (`test_boot.c` corre sin input real) — el código de
navegación de menú simplemente nunca se había ejecutado.

**Diagnóstico:** `gdb -batch -ex run -ex "bt"` sobre `sims_play.exe`
corriendo de verdad (con `SendKeys` de PowerShell para simular la
tecla real sobre la ventana) da la dirección exacta y la cadena de
llamadas completa al instante — mismo patrón ya usado toda la sesión
para otras investigaciones, aplicado por primera vez a un build
interactivo real en vez de un test.

**Resolución — el flujo ya existía, `tools/lifter/discover_and_lift.py`
(escrito en una sesión anterior, nunca usado en producción hasta
ahora): dado un address reportado por `dispatch_call()`, siembra la
función en el proyecto de Ghidra existente (nunca `--overwrite`),
la agrega a `symbols/functions.csv`, y la liftea — una invocación por
dirección.** Se resolvieron 4 en cadena, cada una revelada por la
anterior:

1. `0x08024138` (THUMB, 76 bytes) — dispatcher real del movimiento de
   cursor del menú: llama a `0x0801f5c8` (con `r1=0,r2=5,r3=1`, firma
   clásica de "reproducir efecto de sonido") y después a `0x080241ec`
   (mueve el cursor real) — exactamente la lógica esperable de "tecla
   de dirección en un menú: sonido + mover selección".
2. `0x0801f5c8` (THUMB, 84 bytes) — el efecto de sonido en sí.
3. `0x080241ec` (THUMB, 96 bytes) — el movimiento real del cursor.
4. `0x03000024` (THUMB, 44 bytes, **en IWRAM, no ROM**) — alcanzada
   recién al apretar una tecla de acción (A) por primera vez, dentro
   de la cadena del motor de sonido (`func_03001080`→`func_03000c48`→
   `func_030004da`, el mezclador Sappy/M4A ya conocido desde Fase 1) —
   confirma que el proyecto de Ghidra ya tiene la captura real de
   IWRAM importada (`ImportIwramSnapshot.java`, Fase 1) con bytes reales
   en esa dirección, listos para sembrar función sin pasos extra.

**Verificado: `symbols/functions.csv` 427→431, `136/136 tests, 0
regresiones` (las funciones nuevas solo se alcanzan por input real,
cero impacto en el camino de arranque sin input — confirmado
re-corriendo `compare_boot_trace.py`: mismo hash exacto que antes en
el mismo punto de divergencia conocido). Verificado VISUALMENTE de
nuevo: el cursor del menú de idioma ahora se mueve de verdad con las
flechas (captura de pantalla con "Nederlands" resaltado tras bajar el
cursor), sin cerrarse.**

**Patrón esperable hacia adelante, documentado para no sorprenderse:**
cada vez que el input real alcance una rama de código nunca antes
ejecutada (un botón distinto, un menú más profundo, un minijuego),
es MUY probable que aparezca una nueva dirección no resuelta —
**esto no es un bug del recomp, es el análisis estático de Fase 1
siendo necesariamente incompleto para código solo alcanzable por
saltos indirectos data-dependientes** (exactamente el caso ya
documentado para `0x080000ec`/`0x03001BA0` en Fase 1/3). El flujo de
una sola invocación (`discover_and_lift.py <dirección>` +
reconfigurar CMake + reconstruir) ya es mecánico y rápido — jugar y
resolver sobre la marcha es ahora el método de descubrimiento más
eficiente para lo que queda de Fase 5, más directo que seguir
prediciendo divergencias de timing a ciegas.

**Quinta dirección resuelta con el mismo flujo, mismo día:** confirmar
un idioma (botón A) llevaba al mismo `abort()`, esta vez en
`0x08024114` (THUMB, 26 bytes) — dentro de `func_0802401c` (el mismo
dispatcher de botones del menú ya tocado por las flechas), la rama que
corresponde a "confirmar selección si el índice es válido (`< 6`
idiomas), llamando a `func_08027dd0`". `symbols/functions.csv` 431→432.
Reproducido esta vez sin la ROM corriendo bajo `gdb` manualmente línea
por línea: alcanza con `gdb -batch -ex run -ex "bt 20" sims_play.exe`
en background + simular la tecla real con `SendKeys` de PowerShell
sobre la ventana — el mismo patrón ya establecido, ahora aplicado por
segunda vez de punta a punta en menos de un minuto. **136/136 tests, 0
regresiones.**

**Sexta y séptima direcciones, mismo día — no reproducibles con input
simulado, resueltas directo del reporte real del usuario.** El usuario
reportó que confirmar el idioma (tecla Z) seguía cerrando la ventana,
pero **no se pudo reproducir con `SendKeys`/`keybd_event` simulado**
(probado con cada idioma del menú, tap corto y mantenida 1.2s real) —
indica que el camino real depende de temporización fina (cuántos
frames reales pasan antes de soltar la tecla, o un contador de
animación que no se sincroniza igual con input simulado vs. humano).
**Se le pidió correr `sims_play.exe` desde una terminal real** (en vez
de doble clic, que no deja ver stderr) — el mensaje de
`dispatch_call()` ya alcanza por sí solo, sin backtrace de `gdb`, para
localizar y resolver la dirección. Dio `0x08024074` (THUMB, 46 bytes):
una función de transición que llama a `func_08039434` (fade de
pantalla, patrón `SetFade` ya documentado en `docs/HARDWARE.md`),
`func_08001188`, y **otra dirección estática sin resolver en la MISMA
función, `0x080453f0`** (THUMB, 28 bytes) — se resolvió de una, sin
esperar un segundo reporte, porque al ser una llamada incondicional
(no detrás de un `if`) se iba a disparar sí o sí en la próxima corrida.
`symbols/functions.csv` 432→434. **136/136 tests, 0 regresiones.**
**Lección de metodología:** cuando el input simulado no reproduce un
`abort()` real, pedirle al usuario que corra el binario desde una
terminal es más rápido que seguir intentando afinar la simulación —
el mensaje de `dispatch_call()` ya trae la dirección exacta, no hace
falta el backtrace completo para resolverla.

**Octavo reporte del usuario, mismo día: primera vez que el `abort()`
real NO es una dirección sin liftear — es una SWI sin HLE,
`swi_rluncomp_vram()` (0x15, `RLUnCompVram`).** Ya estaba identificada
como deferida en la cabecera de `src/runtime/bios.c` desde Fase 4
("sin ningún llamador confirmado todavía más allá del wrapper
trivial") — la cadena de direcciones resueltas en los reportes
anteriores de hoy (la transición tras confirmar el idioma) llegó
hasta el wrapper real que la dispara. **Implementada por primera vez**
siguiendo GBATEK "RLUnCompVram" al pie de la letra: header de 32 bits
(tamaño real en bits8-31) + bloques de flag-byte (bit7=0 sin comprimir,
longitud+1 bytes literales; bit7=1 comprimido, longitud+3 repeticiones
de 1 byte) — la única decisión de diseño real fue la escritura por
halfword (VRAM no es confiable para escritura de 1 byte, GBATEK): se
acumulan 2 bytes de salida y recién ahí se hace un `mem_write16()`
real, igual que la propia BIOS. El caso de tamaño impar (byte final
sin pareja) se resuelve escribiendo la mitad alta en 0 en vez de
inventar un byte leyendo más allá del stream — no hay evidencia de
cuál es el comportamiento real de hardware para ese borde, y GBATEK no
lo documenta con precisión. **Verificado: 136/136 tests, 0
regresiones, `sims_play` ya no aborta en SWI 0x15 — corre varios
segundos sin crashear tras confirmar el idioma** (no se verificó
todavía que los gráficos descomprimidos sean visualmente correctos,
ver próximo paso).

## 2026-10-22 (continuación) — Sprites afines (rotación/escala) implementados por una sesión paralela; bloqueador real nuevo encontrado y investigado a fondo (sin resolver): `0x0300097e` no decodifica como código válido en NINGÚN modo

**Contexto:** esta sesión se cortó por límite de tokens; el usuario le
pidió a otra herramienta ("antigravity") que continuara mientras tanto.
Al retomar, el repo tenía cambios reales sin commitear:
`src/runtime/obj_render.c`/`.h` (sprites afines, antes deferidos — ver
Fase 4) y dos entradas nuevas en `symbols/functions.csv`
(`0x03000578`, `0x0300097e`) de las cuales la segunda estaba a medio
resolver (en el CSV pero sin `.c` generado, y re-lifteaba con un bug
real: `goto L_0300097e` a una etiqueta nunca definida).

**Sprites afines (`obj_render.c`):** implementación nueva, con
comentarios citando GBATEK, que separa el camino no-afín (ya existente)
del afín (rotación/escala real vía los 4 parámetros PA/PB/PC/PD de OAM,
transformación inversa pantalla→sprite, soporte de "double-size").
Compila limpio, `test_obj_render` (el test ya existente, que NO cubre
el camino afín) sigue pasando — **no se agregó un test nuevo para el
camino afín**, así que esta pieza queda commiteada pero **sin
verificación propia todavía** (CLAUDE.md principio 1) — la verificación
pendiente es visual, contra la captura de referencia del logo de EA que
el usuario ya compartió (ver entrada anterior de "errores gráficos"),
una vez que se resuelva el bloqueador de abajo.

**`0x0300097e`: investigado a fondo, NO resuelto — primer caso de la
sesión donde el flujo mecánico de `discover_and_lift.py` no alcanza.**
Confirmado con evidencia cruzada real:
- `func_03000578` (THUMB, 4 bytes) es una función real y correcta
  (`stmia r0!,{r0-r7}` + `b 0x0300097e`) — Ghidra mismo confirma
  (`DisasmOne.java`, script nuevo, de uso puntual) que el branch target
  real es `0x0300097e`, sin ambigüedad.
- `0x0300097e` **no decodifica como Thumb válido** (bits15-11 del
  primer halfword = `0b11101`, codificación reservada/indefinida en
  ARMv4T) — confirmado con Ghidra mismo (`disassemble()` falla).
- **No es un problema de alineación a ARM tampoco**: `0x0300097e` no es
  múltiplo de 4, así que ni siquiera puede ser el inicio de una
  instrucción ARM real — cae a mitad de la instrucción ARM anterior
  (`0x0300097c: ldmia r1,{r8,r9,r10,r11}`, que sí decodifica bien).
- **Se descartó la hipótesis de snapshot de IWRAM desactualizado**
  (que este tramo de IWRAM tuviera código distinto al momento real en
  que el juego llega ahí, vs. lo que capturó el snapshot original de
  Fase 1): se grabó una captura real nueva con BizHawk
  (`tools/trace/iwram_range_watch.lua`, nuevo — vuelca un rango chico
  de IWRAM cada 10 frames y solo loguea cuando cambia) corriendo la
  secuencia real de input (confirmar inglés) durante 900 frames reales
  — **los bytes en `0x0300097e-0x030009b0` son IDÉNTICOS a los del
  proyecto de Ghidra desde el frame 0, y NUNCA cambian** en los 900
  frames. El snapshot es fiel al hardware real; el misterio no es de
  datos desactualizados.
- Los bytes en sí, leídos como si fueran ARM de 4 en 4 a partir de
  `0x0300097e` (ignorando la alineación), casualmente arman algo que
  termina en `E12FFF1E` (`bx lr`, el epílogo ARM canónico) — un
  espejismo: no es una lectura válida porque la dirección de partida
  no es múltiplo de 4.

**Decisión: no se adivinó nada para destrabarlo** (CLAUDE.md principio
2) — se revirtió por completo el intento de liftear `0x0300097e`
(sacado de `symbols/functions.csv`, `generated/func_0300097e.c`
borrado) y se re-lifteó `func_03000578` SIN esa dirección conocida, así
que vuelve a emitir `dispatch_call(cpu, UINT32_C(0x0300097e))` — el
mismo `abort()` limpio y esperado de siempre, en vez de código
fabricado. **Confirmado con `sims_play.exe` real: esta dirección SÍ es
un bloqueador real, alcanzado con una secuencia de input mínima**
(pantalla de idioma, un solo toque de A) — no es un caso remoto. **136/136
tests, 0 regresiones.** Queda como el bloqueador más urgente — a
diferencia de cada dirección anterior de hoy, esta vez el flujo
mecánico de resolución no alcanza; hace falta una hipótesis nueva
(¿tabla de datos interpretada por error como destino de salto en algún
lugar que todavía no identificamos? ¿un caso real de interworking
ARM/Thumb que el lifter de `0x03000578`, o algún llamador indirecto
real de esa dirección, no está modelando bien?) antes de seguir.

## 2026-10-22 (continuación) — `0x0300097e` RECONECTADO con el dead-end "voz 8" original (ya cerrado antes de esta sesión por el bug de `KEYINPUT`) — causa raíz real localizada hasta el byte exacto, pero sin resolver todavía: nuestro asignador de canales de audio escribe en un slot que el hardware real deja intacto

A pedido explícito del usuario ("sí, seguir con la calibración de
audio"), se continuó mirando QUÉ ejecuta de verdad el hardware real
(en vez de seguir leyendo desensamblado estático) con un probe nuevo,
`tools/trace/exec_trajectory_probe.lua` (registra
`event.onmemoryexecute` sobre una LISTA de direcciones candidatas a la
vez, para ver cuáles dispara el CPU real y en qué orden — bypassa
Ghidra por completo).

**Resultado clave: el hardware real, con la MISMA secuencia mínima de
input (confirmar inglés), jamás ejecuta `0x030004b4` (ni nada río
abajo: `0x030004c0`, `0x030004da`, `0x03000578`, `0x0300097e`) en 900
frames reales.** Solo alterna entre `0x03000004`/`0x03000024` (el
refresco DMA Sound de siempre) — real hardware NUNCA entra a esta
cadena. **Esto reclasifica el problema por completo: `0x0300097e` no es
una ROM-mystery (bytes raros sin explicación) — es un síntoma río abajo
de un bug real en NUESTRO código, igual que el dead-end original de
"voz 8"** (ver la entrada `CERRADO` más arriba en este mismo archivo,
2026-10-22 anterior — cerrada por el bug de `KEYINPUT` sin inicializar,
ya corregido) — **la misma firma reaparece, por una causa DISTINTA
esta vez** (confirmado: `KEYINPUT` ya está bien inicializado desde esa
entrada anterior, no es el mismo bug reabierto).

**Rastreo real, con `gdb` sobre nuestro propio binario:**
`func_03000c48` (el mixer) lee el struct de un canal de audio en EWRAM
(`cpu->r7 = 0x020008b4` en la corrida real) en los offsets `+0x1e`,
`+0x1f`, `+0x20`, `+0x21`, y usa la suma de los bytes en `+0x20` y
`+0x21` como índice (`<<2`) en una tabla de punteros a función
ubicada en ROM (`mem_read32(0x03001078) = 0x08d6f4a4`, dirección real
dentro de los 16 MB del archivo — **no es basura, es una tabla
legítima**, confirmado). **En nuestra corrida, el byte en `+0x20` vale
`8`** → el índice calculado cae exactamente en la entrada de la tabla
que vale `0x030009b0` (el primer eslabón real de la cadena que termina
en `0x0300097e`).

**Comparación directa contra hardware real (`tools/trace/
channel_state_probe.lua`, nuevo — lee esos mismos 4 bytes de EWRAM
cada vez que `func_0802401c` ejecuta): en los 427 frames reales donde
`func_0802401c` corre de verdad, los 4 bytes en `0x020008b4+0x1e..0x21`
quedan en `0x00000000` TODO el tiempo — nunca se tocan.** Confirmado
también con `tools/trace/k_byte_probe.lua` (extendido con soporte de
input real, mismo patrón que los demás probes de hoy) que el byte `K`
real (`0x03005d9b`) vale `0`, **igual que en la rama que ya se sabía
que dispara el camino "voz 8"** (ver la entrada original de esta
sección, 2026-10-21/22) — es decir, **el hardware real SÍ toma la
misma decisión de alto nivel ("K==0 → voz 8") que nuestro modelo**,
pero el CANAL DE EWRAM que efectivamente usa para eso queda sin tocar
en `0x020008b4` — el hardware real aloca/escribe en otro lado (o no
escribe nada observable ahí), mientras nuestro asignador de canales
(probablemente `FUN_03000094`, ya documentado como el que "hardcodea
voz=8" en el cierre original) sí escribe un `8` real en ese slot
concreto.

**Conclusión de esta pasada: la causa raíz real está en el ASIGNADOR
de canales/slots de audio (probablemente conectado con el mismo
alocador de free-list investigado mucho antes en esta sesión,
`func_08027b88`/`func_08027830`, el que armó la pista original de
wait-states de EWRAM) — nuestro modelo elige un slot EWRAM distinto al
que elige el hardware real para esta asignación, lo cual sugiere que
el ESTADO PREVIO del pool de canales (cuántos slots ya estaban
ocupados/liberados antes de este punto) ya divergió un paso antes.**
No se llegó a encontrar la línea exacta donde ese estado previo se
desvía — queda como el próximo paso real, concreto: rastrear hacia
atrás desde `FUN_03000094` (el asignador) qué decide CUÁL slot de
`EWRAM` usar, y comparar ese cálculo (probablemente un contador/índice
de "próximo slot libre") contra el mismo valor en hardware real.

**No se adivinó ni se corrigió nada todavía** (CLAUDE.md principio 2) —
esta entrada es investigación pura, con evidencia real en cada paso
(nunca una suposición sin verificar). **136/136 tests, 0 regresiones.**
Herramientas nuevas, reutilizables: `tools/trace/exec_trajectory_probe.lua`,
`tools/trace/channel_state_probe.lua`; `tools/trace/k_byte_probe.lua`
extendido con soporte de secuencias de input reales (antes solo corría
sin input).

## 2026-10-22 (continuación) — Mecanismo exacto localizado hasta la línea de código: `generated/func_03000094.c:643` hardcodea voz=8 — la causa real sigue siendo DÓNDE escribe (el buscador de slot libre), no SI escribe

Último paso de esta investigación antes de pausarla (a pedido del
usuario). Con un **watchpoint de hardware de `gdb`** sobre la dirección
de memoria HOST real del array `g_ewram` (`watch g_ewram[0x8d4]` — mucho
más rápido que un breakpoint condicional evaluado en cada
`write_byte()`, que había resultado impracticablemente lento) se
encontró la escritura real, sin ambigüedad:

```
func_03000094 (generated/func_03000094.c:655): mem_write8(lr+0x20, r3)
```

con `r3` hardcodeado a `8` en la línea `643` (`cpu->r3 =
UINT32_C(0x8)`), **condicionado a un flag `ZR`** que viene arrastrado
de una comparación varias instrucciones antes (`r2 = r0 & r1`, un test
de bit clásico de un bitmask de "slots libres" contra un bit
específico) — confirma al 100%, a nivel de línea real de código, el
mecanismo que la entrada original de "voz 8" (mucho antes de esta
sesión) ya había documentado de forma más general ("`FUN_03000094` con
su rama hardcodeada de voz=8").

**La pregunta real ya NO es "¿se escribe un 8 hardcodeado?" (sí, en
ambos lados, confirmado) — es "¿A QUÉ DIRECCIÓN de canal (`lr+0x20`)
se escribe?".** `lr` (el puntero base del canal elegido) sale de un
loop de búsqueda de slot libre (visto más arriba en el mismo archivo,
`L_03000100`, recorre hasta 32 entradas). La hipótesis mejor
respaldada: **el estado del "pool" de canales (qué slots ya están
marcados ocupados) ya divergió de hardware real ANTES de esta
asignación puntual** — candidato más fuerte: el mismo asignador de
memoria/free-list investigado mucho antes en esta sesión
(`func_08027b88`/`func_08027830`), que originó la pista de
wait-states de EWRAM.

**No resuelto — pausado a pedido explícito del usuario, en un punto
sólido para retomar.** Próximo paso real, concreto: comparar el
ESTADO COMPLETO del pool de canales (qué entradas de la tabla de
hasta 32 "slots" aparecen ocupadas) entre nuestro modelo y hardware
real, en el momento exacto ANTES de que `func_03000094` busque un
slot libre — un watchpoint de hardware de `gdb` sobre la tabla
completa (en vez de una sola dirección) más un probe de BizHawk
equivalente es el camino más directo, siguiendo el mismo patrón ya
usado hoy. **136/136 tests, 0 regresiones** — ningún archivo fuente
quedó modificado por esta investigación (pura instrumentación de
`gdb`, nunca commiteada).

## 2026-10-22 (continuación) — GIRO IMPORTANTE: la hipótesis del "pool de canales divergido" queda DESCARTADA con evidencia real — "voz 8" NO depende del input del usuario, y las corridas de `sims_play` bajo `gdb` no son deterministas

Siguiendo el próximo paso ya documentado, se extendió
`tools/trace/channel_state_probe.lua` para vigilar TODO el struct del
slot 0 (44 bytes, el stride real confirmado en
`generated/func_03000094.c`: el loop de búsqueda avanza `lr += 0x2c`)
con `event.onmemorywrite`, no solo una lectura puntual.

**Resultado real: el hardware real escribe el slot 0 completo (los 44
bytes) exactamente UNA VEZ, en el frame 1, y SIEMPRE con `0x00`** — la
inicialización/memset de arranque del pool, nada más. **Nunca más se
toca en los 900 frames siguientes.** Esto **descarta directamente** la
hipótesis de la entrada anterior ("el slot 0 ya está ocupado en
hardware real por una asignación previa") — el slot 0 real queda
completamente libre (occupancy byte en `+0x2` = `0`) durante toda la
ventana observada, igual que en nuestro modelo.

**Segundo hallazgo, más importante: la rama que hardcodea voz=8
(`func_03000094`, línea `643`-`655`) se dispara en nuestro modelo
INCLUSO SIN NINGÚN INPUT DEL USUARIO** — confirmado corriendo
`sims_play.exe` bajo `gdb` sin tocar ninguna tecla. Esto **invalida la
premisa central de las dos entradas anteriores** (que esta rama
estuviera conectada a la secuencia "confirmar idioma"): el disparo real
es **autónomo** (muy probablemente un jingle/sonido de arranque del
menú, independiente del botón A) — la correlación con `K==0` y el
input de confirmar que parecía encajar antes era casualidad de
*timing*, no una relación causal real.

**Tercer hallazgo, metodológico, importante para cualquier
investigación futura con `sims_play`:** el mismo breakpoint
(`func_03000094.c:655`), corrido varias veces bajo `gdb` sin ningún
cambio de código ni de input, disparó en **ciclos de CPU distintos
cada vez** (`42814027`, `267530827`, `151801675`) — una variación de
hasta ~6x entre corridas. **Causa real: `sims_play` (a diferencia de
`test_boot`/BizHawk, ambos deterministas) ritma los frames con
`SDL_GetPerformanceCounter`/`SDL_Delay` (reloj de PARED real, ver
`src/platform/sdl_platform.c`) — el momento exacto en que `gdb` logra
adjuntarse y arrancar el proceso varía un poco cada vez (overhead de
disco/SO), así que la cantidad de frames "reales" ya transcurridos en
el momento en que se dispara cualquier breakpoint también varía.**
Esto significa: **comparar conteos de ciclos absolutos entre corridas
de `sims_play` bajo `gdb` no es fiable** — cualquier comparación
cuantitativa rigurosa (como las de hoy) necesita un arnés determinista
(estilo `test_boot.c`, sin capa de plataforma real-time) con soporte de
input agregado, no `sims_play.exe` directo.

**Estado: la investigación de "voz 8" queda abierta de nuevo, con una
hipótesis más simple y más prometedora que la del pool divergido —
algún evento de audio AUTÓNOMO (no disparado por el usuario) se
dispara en un momento donde nuestro modelo no encuentra voces libres
reales (forzando el fallback hardcodeado de voz 8), mientras que
hardware real, en el punto equivalente, sí encuentra una voz real
disponible y nunca cae en ese fallback.** Próximo paso real: construir
un arnés determinista (no `sims_play`) que reproduzca la secuencia de
arranque + intro sin reloj de pared, para poder comparar ciclo a ciclo
de verdad contra BizHawk, igual que ya se hace con `test_boot.c` para
el arranque puro. **136/136 tests, 0 regresiones** — nuevamente, pura
investigación, ningún archivo fuente modificado (solo
`tools/trace/channel_state_probe.lua`, extendido).

## 2026-10-22 (continuación) — Bug real de UX corregido: la ventana de `sims_play` a veces se abría sin foco real de teclado del SO

El usuario reportó que, en varias corridas reales, la ventana se abría
y el input no hacía nada — no era percepción: la misma automatización
de pruebas de esta sesión (`SendKeys` de PowerShell) necesitaba forzar
el foco de la ventana explícitamente (`AppActivate`/`SetForegroundWindow`)
para que cualquier tecla simulada llegara a tener efecto, a veces
fallando incluso con eso. **Causa real**: `SDL_GetKeyboardState()`
(usada por `read_keys_from_keyboard()`, `src/platform/sdl_platform.c`)
refleja el estado interno de SDL, que solo se actualiza con eventos de
teclado REALES del sistema operativo — sin foco de ventana, el SO
nunca entrega esos eventos, así que ninguna tecla real llega aunque el
usuario la esté apretando de verdad. Lanzar un proceso GUI desde una
terminal en Windows es un caso clásico donde la ventana nueva no roba
el foco automáticamente (la terminal se lo queda).

**Corregido**: `SDL_RaiseWindow(g_window)` justo después de crear la
ventana en `platform_init()` — pide el foco explícitamente (en
Windows, internamente vía `SetForegroundWindow`). **Verificado real:
antes del fix, `GetForegroundWindow()` (API de Windows) no apuntaba
siempre al proceso de `sims_play`; después del fix, apunta a
`sims_play` de inmediato al arrancar, sin ninguna acción manual** —
confirmado además con una tecla real simulada SIN forzar el foco a
mano (algo que antes de este fix jamás funcionaba en las pruebas de
esta sesión): el cursor del menú se movió al toque. **136/136 tests, 0
regresiones** (código de plataforma, no cubierto por ningún test
automatizado — verificación real, visual, como corresponde a una capa
que no tiene arnés de test propio todavía).

## 2026-10-22 — Falso positivo: "banderas rosadas" en selección de idioma NO es un bug

**Reporte del usuario:** en la pantalla de selección de idioma, las
banderas que deberían ser blancas se ven rosadas con bordes blancos.

**Investigación:** se descartó la primera hipótesis obvia (desincronización
de `swi_rluncomp_vram()`, implementada esta sesión para el logo de EA) con
un breakpoint real de `gdb` sobre la función — nunca se dispara durante
todo el arranque hasta esta pantalla, así que las banderas no pasan por
esa SWI en absoluto. Se volcaron los 128 OAM reales (`gdb`,
`mem_read16(0x07000000 + i*8)` en bucle) y se identificaron los sprites de
banderas: 5 pares de OBJ no-afines 4bpp (32x16 cada mitad), todos con
`pal_bank=0`. Se volcó el contenido crudo de VRAM de sus tiles — el
patrón de nibbles (solo índices 0/1/3, textura "ocupada" en vez de
bloques sólidos) parecía sospechoso a simple vista.

**Verificación contra hardware real (BizHawk, núcleo mGBA, SaveRAM limpio
— `tools/trace/lang_select_screenshot.lua`, nuevo):** se bootea la ROM
real hasta el frame 400 y 900 (idénticos entre sí → no es una animación
en curso, es un estado estable) y se captura pantalla. **El hardware
real muestra exactamente el mismo fenómeno**: la bandera central es un
carrusel/animación de banderas superpuestas (bandera del Reino Unido
rotada/comprimida sobre la bandera de EE.UU., con el cantón azul
asomando en las esquinas) — visualmente "ocupado" y con tonos
rosa/blanco por la compresión de las franjas rojas y blancas de la
Union Jack al rotar. La composición general (caja redondeada, "English"
en amarillo arriba, bandera de Reino Unido limpia en las esquinas fuera
de la caja) calza con lo que ya se veía en `sims_play`.

**Conclusión:** NO es una divergencia del recomp. Es el comportamiento
real de un widget de selector de idioma con animación de banderas
superpuestas/rotando, capturado en un punto intermedio de su ciclo — el
mismo tipo de "ruido visual" que ya se ve en el hardware de referencia.
Ninguna línea de código se tocó. Herramienta nueva conservada en
`tools/trace/lang_select_screenshot.lua` por si hace falta reusarla
para comparar otros frames de esta pantalla a futuro.

**Nota metodológica:** antes de asumir "esto se ve raro" == bug, el
camino correcto (CLAUDE.md principio 1) es comparar contra BizHawk
primero — este caso es exactamente el motivo por el que esa regla
existe: una captura aislada de `sims_play` sin referencia habría llevado
a cazar un bug inexistente.

## 2026-10-22 (continuación) — Arnés determinista con input (`test_boot` extendido) construido y verificado; reproduce "voz 8" de forma 100% determinista; de paso, un crash real de `ld.exe` (no antivirus) diagnosticado y evitado

Siguiente paso ya documentado (entrada "GIRO IMPORTANTE" más arriba):
`sims_play` bajo `gdb` no sirve para comparar ciclos con rigor porque
ritma frames con reloj de pared real. Se extendió `tests/runtime/
test_boot.c` (mismo mecanismo `setjmp`/`longjmp` + `scheduler_wait_vblank`
ya usado, 100% determinista) con dos variables de entorno opcionales,
sin cambiar el comportamiento por defecto de `ctest -R boot`:
- `BOOT_FRAME_LIMIT`: overridea `FRAME_LIMIT` (120) en tiempo de
  ejecución.
- `BOOT_INPUT_CSV`: ruta a un CSV con el mismo formato que ya usan los
  probes de BizHawk (`tools/trace/inputs/*.csv`, "frame,Up,Down,Left,
  Right,A,B,L,R,Select,Start") — semántica de PULSO por fila (un frame
  sin fila = sin ningún botón ese frame), igual que `joypad.set()` en
  los probes Lua existentes. Aplicado en `on_natural_frame()` (mismo
  punto donde `sims_play` llama a `platform_present_and_poll()`), así
  que el timing relativo input↔hardware es el mismo mecanismo en ambos.

**Verificado determinista de verdad:** corrida dos veces con
`BOOT_FRAME_LIMIT=60 BOOT_INPUT_CSV=tools/trace/inputs/to_main_menu.csv`,
salida **byte-idéntica** entre corridas (a diferencia de `sims_play`
bajo `gdb`, que variaba hasta 6x en ciclos absolutos). **Reproduce el
bug de "voz 8" de punta a punta, determinista**: con esa combinación,
`dispatch_call()` llega a `direccion no resuelta: 0x00000000` — un
salto a NULL, consistente con la causa raíz ya documentada (el mixer
indexa la tabla de 13 sub-handlers con un offset fuera de rango,
`0x03004290+0xc4=0x03004354`, cayendo en memoria de IWRAM que nunca se
escribió y por lo tanto vale `0`). Antes había que cazar esto con `gdb`
sobre `sims_play` esperando que el reloj de pared alineara justo en el
momento correcto — ahora se reproduce con un solo comando, siempre
igual. Esto habilita por fin comparar ciclo a ciclo contra BizHawk con
rigor (el paso que se había dejado pendiente), aunque esa comparación
en sí todavía no se hizo esta entrada — queda para la próxima.

**Efecto secundario importante, no relacionado con el objetivo
original:** mientras se armaba esto, `test_boot.exe` dejó de poder
*linkear* (`ld.exe` crasheaba de verdad — confirmado con el Visor de
sucesos de Windows: `Código de excepción: 0xc0000005` (access
violation) dentro de `msvcrt.dll`, invocado desde `ld.exe` — NO era
antivirus, aunque al principio parecía por el patrón intermitente;
confirmado porque **el crash persistió incluso después de que el
usuario agregó una exclusión de Defender para `build/`**, y persistía
igual con `-O3 -DNDEBUG` sin `-g`). Causa real, mucho más simple de lo
que sugería el síntoma: el nuevo código de `test_boot.c` llama a
`input_set_keys()`/`input_check_irq()`, pero `src/runtime/input.c`
**nunca se agregó a las fuentes del target `test_boot` en
`CMakeLists.txt`** — un `undefined reference` normal en cualquier otro
linker, pero esta build particular de `ld.exe` (binutils
`2.47.20260726`, una build muy nueva) **crashea en vez de reportar el
símbolo faltante con un error limpio**. Agregado `src/runtime/input.c`
a las fuentes de `test_boot` → linkea al primer intento, siempre.

**Se mantiene, como mejora real y no como parche del síntoma anterior**:
de paso se refactorizaron `test_dispatch_table`/`test_boot`/`sims_play`
para compartir una sola biblioteca estática nueva, `generated_funcs`
(`add_library(generated_funcs STATIC ...)` con los 450 `generated/
func_*.c` + `dispatch_table.c`), en vez de que cada uno de los tres
targets repita la lista plana de 450 archivos en su propio
`add_executable()`. No fue lo que arregló el crash (se probó y seguía
crasheando con la biblioteca estática, antes de encontrar la causa
real de `input.c` faltante) pero es una limpieza real y válida por su
cuenta: `ar` solo reempaqueta los `.o` que cambiaron, así que
recompilar/relinkear tras tocar 1-2 funciones generadas es más rápido
para los tres targets. **136/136 tests, 0 regresiones** — `ctest -R
"^boot$" -V` con las variables de entorno SIN setear confirma el mismo
comportamiento de siempre (120 frames, 78 `VBlankIntrWait` reales).

**Próximo paso real:** usar este arnés para comparar, ciclo a ciclo,
el estado del pool de canales de audio contra BizHawk real en el
momento exacto antes de que `func_03000094` busque un slot libre —
el paso que ya estaba documentado como pendiente, ahora por fin
posible con rigor.

## 2026-10-22 (continuación) — Causa raíz de "voz 8" empujada un nivel más abajo de nuevo: NO es `func_03000094` (el "asignador") — es que `func_0802401c` ni siquiera debería llamar a la cadena que termina ahí; localizado hasta el `mem_write16` exacto que pone el bit equivocado

Con el arnés determinista nuevo (entrada anterior), se retomó el
"próximo paso" documentado y se encontró que la pregunta estaba mal
planteada: no hacía falta comparar el pool de 32 slots (todos daban
libres en ambos lados, ver abajo) — la pregunta real era **si hardware
real llega siquiera a intentar asignar un canal en este punto.**

**Paso 1 — dump del pool completo (gdb, `BOOT_INPUT_CSV=tools/trace/
inputs/to_main_menu.csv`, único breakpoint real porque `func_03000094`
corre UNA sola vez antes del crash en nuestro modelo):** los 32 slots
del pool (`TABLE_BASE=0x020008b4`, stride `0x2c`) dan **todos
"ocupación=0" (libres)** en nuestro modelo en el momento de la
llamada — contradice la hipótesis de que el asignador "no encuentra
nada libre": si hay 32 slots libres, cualquier búsqueda normal
encontraría el primero. Esto ya indicaba que `func_03000094` no hace
una búsqueda simple de los 32 slots en este caso — tiene un camino
rápido basado en un parámetro (`r2`) que indexa un slot específico
directo (`lr = TABLE_BASE + (r2&0xff)*0x2c`), y el hardcodeo de voz=8
depende de un test de bits (`r2 = r0 & r1`, ya documentado antes) que
en esta llamada da `r0=1, r1=2` → AND=0 → toma el camino de fallo.

**Paso 2 — ¿de dónde salen `r0=1` y `r1=2`?** `r1=2` resultó ser un
byte constante de una tabla embebida en ROM/IWRAM copiado tal cual
(mismo para ambos lados, no es sospechoso). `r0=1` sale de un contador
de secuencia real en IWRAM `0x03000600` (apuntado por
`0x30002dc`), que vale `0` antes de esta llamada y se incrementa a `1`
— es decir, **esta es la PRIMERA vez que se ejecuta esta ruta desde el
arranque.** Con esto no alcanzaba para saber si el contador "debería"
empezar distinto en hardware real.

**Paso 3 — el giro real: `func_03000094` NUNCA se ejecuta en hardware
real.** Nuevo probe de BizHawk (`tools/trace/voice_alloc_probe.lua`,
SaveRAM limpio confirmado antes de correr): watch simultáneo sobre
`0x03000094` (el asignador) y, de control, `0x0802401c` (ya confirmado
que SÍ corre 427-431 veces). Resultado en 900 frames reales: **`
0x0802401c` = 431 llamadas (control correcto), `0x03000094` = 0
llamadas.** Osea, el problema NUNCA estuvo dentro del asignador — está
en si se llega a invocarlo siquiera.

**Paso 4 — ¿en qué eslabón de la cadena diverge?** Backtrace real de
`gdb` en nuestro modelo: `func_0802401c` → `func_08040ffc` →
`func_0804c878` (dispatch indirecto) → `func_030002ec` (dispatch
indirecto) → `func_03000094`. Se extendió el probe para vigilar los 3
eslabones intermedios: **los 4 (`0x03000094`, `0x08040ffc`,
`0x0804c878`, `0x030002ec`) dan 0 llamadas en hardware real, mientras
`0x0802401c` (control) da 81 en 200 frames.** La divergencia está
DENTRO de `func_0802401c` mismo: decide si llamar a `func_08040ffc` o
no, según un bitmask de 16 bits leído de una tabla de despacho de
eventos en IWRAM (`generated/func_0802401c.c` líneas 26-119): lee
`TABLE_A=mem_read32(0x8024040)` (ROM, apunta a IWRAM `0x03004250`),
`ptr=mem_read32(0x8024044)` (ROM, apunta a IWRAM `0x030040e0`),
`selector_byte=mem_read8(ptr+49)`, y usa
`bitmask=mem_read16(TABLE_A+selector_byte*2)`. Si `bitmask&0x1` →
llama a `func_08040ffc` (la cadena completa hasta el crash). Si
`bitmask&(0x2|0x4)` → llama a `func_08024114` (camino seguro, sin
`func_08040ffc`). Si `bitmask&0xc0` → otra rama con `func_08040ffc`
también. Si ningún bit → no-op.

**Paso 5 — localizado el valor exacto que diverge:** nuevo probe
(`tools/trace/event_selector_probe.lua`, mismo patrón, SaveRAM
limpio): en hardware real, en las primeras 20 llamadas reales
(frames 40 a 77), **`selector_byte` es `0x00` — IDÉNTICO a nuestro
modelo** — pero **`bitmask` da `0x0000` en TODAS, mientras en nuestro
modelo da `0xfc01`** (bit0 SET → dispara el camino del crash). Mismas
direcciones (`TABLE_A=0x03004250`, `ptr=0x030040e0`,
`sel_addr=0x03004111`), mismo índice, **valor distinto en la tabla**.

**Paso 6 — ¿de dónde sale ese `0xfc01`?** No es basura sin inicializar
(IWRAM se memsetea a 0 en `bus_init()`, confirmado). Watchpoint de
hardware de `gdb` sobre `g_iwram[0x4250]` (seteado DESPUÉS de
`bus_init()` corre — seteado antes del `run` no engancha, lección
nueva) encontró la única escritura real antes del crash:
`mem_write16(0x03004250, 0xfc01)` en `generated/func_0801f168.c:978`,
llamada desde `func_08027cac` (el loop principal del juego, línea 447)
→ `func_0801f168(r0=0x1, r1=0x030042d0, r2=0x03001da0, r3=0x1)`. Dentro
de esa función, el patrón en la línea de escritura es un clásico
read-modify-write "limpiar bits reconocidos" (`r2 = r2 & ~r3`, mismo
truco XOR+AND ya visto en otras funciones de este motor) — pero en
esta llamada puntual `r3` (máscara a limpiar) termina en `0`, así que
no limpia nada: el valor `0xfc01` sale de ANTES de esa línea, de la
lógica interna de `func_0801f168` que convierte el `event_id=1`
(parámetro `r0` de entrada) en un bitmask — todavía sin rastrear hasta
el bit exacto que produce el `0xFC` del byte alto (la parte
sospechosa: bit0=1 es consistente con "event_id=1", pero el byte alto
`0xFC` no tiene explicación encontrada todavía).

**Estado: NO resuelto, pausado en un punto sólido.** La pregunta ya no
es "por qué el asignador falla" (eso fue un callejón sin salida
parcial, aunque todo lo documentado ahí sigue siendo cierto como
mecanismo) sino: **¿por qué `func_08027cac` (el loop principal) llama
a `func_0801f168(event_id=1, ...)` en este punto del arranque, cuando
hardware real aparentemente no lo hace (o lo hace con argumentos que
no ponen el bit0)?** Candidato más fuerte, sin confirmar: alguna
condición previa en `func_08027cac` (quizás ligada al mismo campo de
estado de Sappy/M4A en `0x03005d90` ya investigado antes, o a un
contador/temporizador que en nuestro modelo ya cumplió su condición de
disparo y en hardware real todavía no, por la brecha de calibración de
ciclos de ~5.5% ya conocida) decide si hacer esta llamada. Próximo
paso concreto: inspeccionar con `gdb` el call site real en
`func_08027cac` (alrededor de la línea 447 de
`generated/func_08027cac.c`) para ver qué condición puntual decide
llamar a `func_0801f168` con estos argumentos, y comparar esa condición
(probablemente un contador o un flag leído de memoria) contra
hardware real.

Herramientas nuevas, reutilizables: `tools/trace/voice_alloc_probe.lua`,
`tools/trace/event_selector_probe.lua`. **136/136 tests, 0
regresiones** — investigación pura, sin tocar `generated/` ni
`src/runtime/`.

## 2026-10-23 — Corrección: "voz 8" NO es autónomo, depende del input (`BOOT_INPUT_CSV` lo prueba limpio) — la conclusión anterior se basó en una corrida no determinista

Mientras se armaba automatización de descubrimiento (ver entrada
siguiente), se corrió `test_boot` con el arnés determinista nuevo en
dos condiciones controladas: `BOOT_FRAME_LIMIT=900` **sin**
`BOOT_INPUT_CSV` (cero input) → **llega a los 900 frames sin
abortar**. La misma corrida **con** `BOOT_INPUT_CSV=tools/trace/
inputs/to_main_menu.csv` (que aprieta A en los frames 40-42, "confirmar
inglés") → aborta antes del frame 60, la misma cadena de "voz 8" ya
documentada.

Esto **contradice directamente** la entrada "GIRO IMPORTANTE"
(2026-10-22) que concluía "voz 8 NO depende del input del usuario,
confirmado corriendo sims_play sin tocar ninguna tecla". Esa conclusión
se basó en una corrida de `sims_play` bajo `gdb` sin arnés determinista
— la misma entrada ya documentaba que esas corridas no son
deterministas en ciclos absolutos, así que "no toqué ninguna tecla" no
garantizaba que el estado de input fuera realmente equivalente a cero
input en el punto exacto donde importa. Con el arnés determinista
nuevo, la comparación es limpia y repetible: **apretar A en el frame
40-42 SÍ es lo que dispara la cadena.**

No cambia el mecanismo ya localizado (el bitmask de eventos en IWRAM
`0x03004250`, escrito por `func_0801f168` vía `func_08027cac`) — lo
que cambia es que ahora hay una pista real y concreta de POR QUÉ se
dispara: la propia respuesta del juego a "A presionada" probablemente
encola un evento de sonido (la confirmación de idioma), y es ESE
encolado el que termina escribiendo el bitmask equivocado. Candidato
mucho más acotado para la próxima sesión que investigue esto a fondo:
rastrear la cadena real desde el handler de input (ya conocido de la
Fase 5, `func_08024138`/`func_0801f5c8`) hasta `func_08027cac` línea
~410-447, en vez de buscar a ciegas una condición de timing cíclica.

**136/136 tests, 0 regresiones** — solo se corrió el binario existente
con distintas variables de entorno, ningún archivo fuente tocado por
este hallazgo puntual.

## 2026-10-23 (continuación) — "Voz 8" localizada hasta DENTRO de `func_0801f168`: con argumentos IDÉNTICOS a hardware real, el bug está en un loop de swap/reordenamiento, no en el call-site

Siguiendo la pista de la entrada anterior, se extendió
`tools/trace/event_selector_probe.lua` para loguear los argumentos
reales de entrada a `func_0801f168` (vía `emu.getregister`, con
`ESP_INPUTS` para aplicar `to_main_menu.csv` en BizHawk real — SaveRAM
limpio confirmado y re-limpiado después de un descuido que lo
contaminó entre dos corridas consecutivas, ver
[[feedback_bizhawk_saveram_contamination]]).

**Resultado clave: hardware real llama a `func_0801f168` con
EXACTAMENTE los mismos argumentos que nuestro modelo**
(`r0=0x1, r1=0x030042d0, r2=0x03001da0, r3=0x1`, frame 49 en ambos
lados) **y el mismo "gate" de entrada** (`mem_read16(0x3004258)=0`,
también descartado como causa). Pese a input idéntico, **hardware real
deja la tabla en `0x0000` (sin cambios) y nuestro modelo escribe
`0xfc01`.** Esto descarta por completo la hipótesis de la entrada
anterior (una condición previa en `func_08027cac` decidiendo mal si
llamar) — el bug está DENTRO de `func_0801f168` mismo: misma entrada,
salida distinta = error real de lifting/traducción en esta función
puntual, no una decisión de alto nivel divergente.

**Rastreo con breakpoints en cada label de `func_0801f168.c`
(`L_0801f184` → `L_0801f1a8` → `L_0801f25c` → ...):** `r2` entra como
`0x03001da0` (el puntero original) y para cuando se llega a
`L_0801f25c` ya vale `0xfc01` — el cambio ocurre dentro del bloque
`L_0801f1a8` (líneas 205-774), que es un **loop con patrón de
swap/intercambio** entre dos arreglos en IWRAM apuntados por `r4`/`r5`
(lectura de `mem_read16`, escritura cruzada, XOR de valores — patrón
clásico de intercambio de dos elementos, probablemente reordenando una
cola de eventos pendientes por prioridad cada vez que se encola uno
nuevo). Es una función larga (1210 líneas generadas) con aritmética de
índices real (`r6` como contador, `r6<<1` como offset de 16 bits) —
no se terminó de auditar instrucción por instrucción esta sesión.

**Estado: la causa raíz está ahora acotada a una sola función y un
solo bloque de ~570 líneas generadas (líneas 205-774 de
`generated/func_0801f168.c`), con un caso de prueba 100% reproducible
y determinista para verificar cualquier fix** (`BOOT_FRAME_LIMIT=60
BOOT_INPUT_CSV=tools/trace/inputs/to_main_menu.csv`, comparar contra
`r2` en `L_0801f25c` que en hardware real estaria dando otra cosa que
no sea `0xfc01` — todavía no se confirmó el valor "correcto" real
porque el loop nunca llega a tocar la tabla en hardware real, así que
el equivalente observable es simplemente "sale del loop sin haber
escrito nada en 0x03004250"). Próximo paso real: auditar a mano, o con
`gdb` paso a paso, el loop de intercambio completo (líneas 205-774)
contra la semántica ARM/Thumb real documentada, buscando un error
clásico de signo/orden en una comparación (candidato más probable para
este tipo de bug de lifting).

**136/136 tests, 0 regresiones.** Herramienta extendida:
`tools/trace/event_selector_probe.lua` (ahora soporta input real vía
`ESP_INPUTS` y loguea argumentos de `func_0801f168` + el gate de
entrada).

## 2026-10-23 (continuación) — Detector estático de tablas de salto (`find_jump_tables.py`): primera función nueva descubierta sin esperar a que el juego la pise en vivo

A pedido explícito del usuario ("revisa otros repos de recomp de GBA...
algo que ayude a que sea más rápido"), se investigaron los proyectos
hermanos ya citados en este `CLAUDE.md` (`gbarecomp`, `MinishCapRecomp`).
Su lección central, documentada en el `ISSUES.md` de Minish Cap: *"Every
per-game manual entry we accumulate is evidence of a finder gap that,
once closed, would have caught it for free"* — implementaron
reconocimiento automático del idioma canónico de tabla de salto del
compilador y pasaron de descubrir tablas a mano a encontrar 162 tablas
y +1385 funciones nuevas en una sola pasada.

**Implementado: `tools/lifter/find_jump_tables.py`** — escaneo estático
de texto sobre `generated/*.c` (NO toca Ghidra, NO modifica nada):
detecta el patrón exacto que nuestro lifter emite para "leer tabla +
indexar + despachar":
```
rBASE = mem_read32(CONST)
idx   = rINDEX << N
addr  = rBASE + idx
rTGT  = mem_read32(addr)
cpu->pc = rTGT [& 0xfffffffe]
dispatch_call(cpu, cpu->pc)
```
Un pequeño seguimiento de definiciones por variable (registro o
temporal) dentro de cada función, sin necesidad de volver a invocar
Ghidra/p-code. Probado contra el caso ya conocido (`func_03000c48`,
tabla en IWRAM `0x03001078`→ROM `0x08d6f4a4`) — encuentra los 3 de los
6 `dispatch_call` de esa función que SÍ son este idioma (los otros 3
son saltos directos vía registro, no tabla indexada — correctamente
descartados). Corrido sobre los 453 archivos de `generated/`: solo esa
tabla matchea el patrón de 32 bits hoy (el otro patrón grande ya
conocido, el bitmask de 16 bits de `func_0802401c`, es intencionalmente
distinto — no es un despacho de código, es una lectura de flags).

**Primer resultado real:** la tabla de `0x08d6f4a4` se puede leer
DIRECTO del archivo ROM (es ROM estática, sin necesidad de correr el
emulador) — 13 entradas reales (confirma la tabla de 13 slots ya
documentada desde Fase 1), con dos entradas (`0x08049bf0`, compartida
en los índices 7 y 15, probablemente el handler "nulo"/no usado) que
**todavía no estaban en `symbols/functions.csv`**. Resuelta con el
flujo ya existente: `discover_and_lift.py 0x08049bf0 --arm` — limpio,
436 bytes, sin dependencias nuevas. **symbols/functions.csv: 453→454.**
Las otras 6 entradas de la tabla apuntan a direcciones de IWRAM (código
copiado en runtime) — quedan pendientes, necesitan que el proyecto de
Ghidra tenga el snapshot de IWRAM importado para esa dirección
puntual, no se intentó esta sesión.

**Bug real encontrado de paso, con impacto más allá de esta tabla:**
después de agregar `func_08049bf0.c`, el build empezó a fallar con
`ld returned 1/5 exit status` sin ningún detalle — se investigó
extensamente (memoria del sistema, Visor de sucesos de Windows, hasta
pedirle al usuario que liberara RAM) antes de encontrar la causa real:
`ar`/`nm` mostraban `func_08049bf0` como **`U` (referencia sin
resolver)**, nunca como símbolo definido — el `.c` nuevo JAMÁS se había
agregado al target `generated_funcs`, porque su lista de fuentes usa
`file(GLOB ...)` en `CMakeLists.txt`, que CMake solo re-evalúa al
**reconfigurar** (`cmake -S . -B build`), no en cada `cmake --build`.
**Corregido en `discover_and_lift.py`**: ahora reconfigura CMake
automáticamente después de agregar cada función nueva, así que este
problema no puede volver a pasar silenciosamente (ni a mano ni en
`auto_discover_loop.py`). Lección de proceso: ante un `ld` que falla
sin ningún mensaje, verificar PRIMERO con `ar t`/`nm` si el símbolo
nuevo realmente está en la librería antes de sospechar de memoria o
del linker.

**136/136 tests, 0 regresiones.**

## 2026-10-23 (continuación) — GIRO MAYOR: `func_0801f168` NO tiene ningún bug — es el detector real de flancos del teclado (KEYINPUT), y "voz 8" en realidad es síntoma de la brecha de calibración de ciclos ya conocida, no un bug de lifting nuevo

Siguiendo el plan ("terminar voz 8 primero"), se auditó el bloque de
205-774 líneas con `gdb` paso a paso — y se encontró un error propio
en el trace de la entrada anterior: los breakpoints por label se
atribuyeron mal (asumí que el segundo breakpoint en dispararse era
`L_0801f1a8`, cuando en realidad `L_0801f1a8` **nunca se ejecuta** en
nuestra corrida — el camino real toma `L_0801f25c` directo). Se
corrigió re-rastreando con cada breakpoint imprimiendo explícitamente
su propia etiqueta: confirma que el "camino simple" (count<2, NO el
loop de sort) es el que se ejecuta, consistente con `count=0` (primera
vez que esta ruta corre).

**Usando el decompilador de Ghidra por primera vez para esto** (nuevo
`tools/analysis/ghidra_scripts/DecompileOne.java`, versión de un solo
archivo de `ExportDecompiledCode.java` — mucho más rápido que leer C
lifteado línea por línea) se obtuvo una versión legible del "camino
simple", y **leyendo los 10 punteros de la literal pool directo del
archivo ROM** (sin correr el emulador — son constantes ROM) se
identificó cada uno sin ambigüedad:

- `PTR_C = 0x04000130` → **es `REG_KEYINPUT`, el registro real de
  hardware del teclado del GBA.**
- `LIT_D = 0x000003ff` → la máscara de 10 bits de todos los botones
  (igual a nuestro propio `KEY_ALL_MASK`).
- La función calcula `pressed = KEYINPUT ^ 0x3FF` (invierte el
  activo-en-bajo real de GBATEK — exactamente la misma fórmula que
  usa `src/runtime/input.c`), lo compara contra un valor cacheado del
  frame anterior, y escribe el **flanco de subida** (bits que
  acaban de pasar de 0 a 1) en `0x03004250` — **la misma dirección que
  toda esta investigación viene llamando "TABLE_A"/"la tabla de
  eventos"**. No es una tabla de eventos de sonido: es el resultado de
  "¿qué botón se apretó recién este frame?". Bit0 = `KEY_A` (confirmado
  contra `src/runtime/input.h`).

**Conclusión: `func_0801f168` es 100% correcto.** Cuando nuestro
modelo escribe `0xfc01` (bit0 set) es porque genuinamente detectó que
A se acaba de apretar — que es exactamente lo que el CSV de input le
pide (`to_main_menu.csv`, A en frames 40-42). El valor `0xfc01` en vez
de `0x0001` limpio viene de que `old_H` (el valor cacheado del frame
anterior en `0x03004238`) tenía basura en los bits altos — detalle sin
investigar más, no cambia la conclusión (el bit0, el único que importa
para esta cadena, es correcto).

**Esto reencuadra TODA la cadena de "voz 8" de esta sesión:** el
problema nunca fue que `func_0801f168`/`func_0802401c` decidan mal
llamar a la cadena de asignación de voz — **SÍ es correcto que
apretar A dispare "reproducir sonido de confirmación"**, en nuestro
modelo y en hardware real. La única pregunta real que queda es por qué
el ASIGNADOR DE VOCES (`func_03000094`, el hallazgo original de hace
varias sesiones, antes de toda esta cadena de investigación) no
encuentra un canal libre en el momento exacto en que nuestro modelo
procesa este evento, mientras hardware real sí — lo cual, dado que
confirmamos independientemente que input idéntico llega a este punto
en el MISMO frame natural en ambos lados (frame 49/40 según el probe),
apunta de nuevo a la hipótesis que este proyecto ya tenía documentada
desde antes de esta sesión completa: la **brecha de calibración de
ciclos de ~5.5%** (ver `docs/DECISIONS.md` 2026-10-21/22, "modelar
ciclos de CPU" y el misterio de `func_0804ca80`) — suficiente para que
el estado del pool de canales de audio (cuántas voces llevan tocando
cuánto tiempo) esté un paso adelantado o atrasado respecto a hardware
real en el momento exacto de este evento puntual, sin que haya ningún
bug de lifting nuevo que corregir en esta cadena.

**No se encontró ni se corrigió ningún bug de código esta entrada** —
es, en sí misma, el resultado real de la auditoría ("no hay bug acá,
andá a buscarlo un nivel más arriba/atrás, en el mismo lugar que ya
estaba señalado antes de esta sesión"). Próximo paso real, si se
retoma: cerrar la brecha de calibración de ciclos (trabajo grande, ya
planificado, ver `docs/DECISIONS.md` 2026-10-21) es lo único que
puede de verdad resolver esto de raíz — parchear el asignador de
voces para "no hardcodear 8" sería tapar el síntoma, no la causa
(CLAUDE.md principio 2).

**136/136 tests, 0 regresiones.** Herramienta nueva, reutilizable:
`tools/analysis/ghidra_scripts/DecompileOne.java`.

## 2026-10-23 (continuación) — Siguiendo la pista de calibración hacia `func_0804ca80`: la pista está MUERTA — ya no cuesta ~188000 ciclos, el loop sospechoso nunca se ejecuta

A pedido del usuario ("dale", continuar cerrando la brecha de
calibración), se retomó el último paso pendiente documentado para esto
desde hace varias sesiones: `func_0804ca80`, identificado como "la
función más grande de la cadena" donde se concentraba la sobrecarga de
~188000 ciclos (ver entrada 2026-10-22 "Corregido el malentendido...").

**Decodificado por completo con `DecompileOne.java` + lectura directa
de su literal pool desde el archivo ROM (mismo método que la entrada
anterior):** la vieja suposición ("probablemente renderiza texto
carácter por carácter a un tilemap") era incorrecta. La función real:
1. Arma un patrón de bits (16 valores de 1 bit) a partir de dos
   parámetros numéricos, en un buffer local de pila.
2. Llama a `func_0804c93c`, que decodificado por separado resulta ser
   un **disparo de DMA3 real, síncrono, con espera activa** —
   registros reales confirmados vía literal pool:
   `DMA3SAD=0x040000D4`, `DMA3DAD=0x040000D8`,
   `DMA3CNT=0x040000DC/DE` (bit15 = enable/busy, el `while` espera a
   que se limpie). Copia el patrón de bits armado a algún destino
   (`VRAM`, casi seguro — un efecto de revelado tipo "barra de
   progreso" o animación de puntos, probablemente del logo de EA o un
   loading screen).
3. Un loop que espera hasta 136 scanlines (vía `VCOUNT=0x04000006`,
   confirmado) ANTES de volver — una pausa de ritmo deliberada, no
   relacionada con el DMA (ese ya terminó de forma síncrona en el paso
   2).

**Medido con instrumentación temporal (`fprintf`, revertida —
re-lifteada después con `tools/lifter/lift.py --function 0804ca80`,
`generated/` nunca se commitea igual):** en las 22 llamadas reales que
ocurren en 900 frames sin input, **el loop de espera de 136 scanlines
NUNCA se ejecuta ni una sola vez** (`loop_iters=0` las 22 veces) — la
función toma el camino de salida temprana siempre, y cuesta solo
**~2978 ciclos por llamada** (~65.500 ciclos totales en las 22
llamadas). **Esto está muy lejos de los ~188000 ciclos que motivaron
identificar esta función como sospechosa hace varias sesiones.**

**Conclusión: la pista está muerta — ya no reproduce el síntoma
original.** Lo más probable es que alguna de las correcciones de
calibración de sesiones posteriores (wait-states de DMA/EWRAM del
2026-10-22, que bajaron la brecha general de ~2.12x a ~1.055x) haya
resuelto esto de rebote, sin que nadie volviera a medir este punto
específico para confirmarlo hasta ahora. **No tiene sentido seguir
"auditando" una función que ya no muestra el problema** — el próximo
paso real, si se quiere seguir cerrando la brecha general, es
RE-MEDIR desde cero contra BizHawk en vez de seguir el rastro viejo
(que puede estar completamente obsoleto en más de un lugar, dado que
varias correcciones de calibración se hicieron después de que se
documentara esta pista).

**136/136 tests, 0 regresiones** — instrumentación temporal, revertida,
ningún cambio de código quedó de esta entrada.

## 2026-10-23 (continuación) — Resueltas las 6 direcciones de IWRAM que quedaban pendientes de la tabla de salto (`find_jump_tables.py`): las 13 entradas de la tabla ya están 100% catalogadas

A pedido explícito del usuario ("y no vas a hacer lo que descubriste
con el repo de legend of zelda?"), se retomaron las 6 direcciones de
IWRAM de la tabla en `0x08d6f4a4` que habían quedado sin resolver
(`0x03000604`, `0x03000684`, `0x030006a4`, `0x030007c0`, `0x030008a4`,
`0x030008c8`) — se habían dejado pendientes asumiendo que hacía falta
reimportar un snapshot de IWRAM (operación marcada como
potencialmente destructiva, ver
[[feedback_ghidra_project_destructive_ops]]).

**Antes de arriesgar esa operación, se probó directo con
`discover_and_lift.py` sobre la primera dirección** — funcionó
limpio, y el código resultante es real y coherente (`ASR r0,r6,#31` +
`PUSH {r3,r12,lr}` + llamada directa a otra dirección de IWRAM
conocida), confirmando que el proyecto de Ghidra YA tiene contenido
real de IWRAM importado de la Fase 1 — no hizo falta reimportar nada.
Las otras 5 se resolvieron igual, todas limpias, sin dependencias
nuevas sin resolver. `symbols/functions.csv`: 454→460.

**Todas las 13 entradas de la tabla del mixer (`0x08d6f4a4`, IWRAM
`0x030002d8`) catalogadas por primera vez.** 136/136 tests, 0
regresiones, build limpio al primer intento.

## 2026-10-23 (continuación) — Re-medida la brecha de calibración de ciclos desde cero: sigue en ~5.5%, estable, pero el checkpoint viejo (dirección fija de memoria) quedó obsoleto — hace falta uno nuevo basado en ejecución, no en escritura

A pedido explícito del usuario ("re-medir la brecha de ciclos contra
BizHawk"), se intentó reusar el checkpoint ya establecido
(`0x02002810`, la escritura del free-list real de `func_08027b88`,
~5.5% medido 2026-10-22). **Resultado: el checkpoint por dirección fija
ya no sirve.** Con `gdb` se confirmó que `func_08027b88` sigue
corriendo (36 veces en 900 frames) pero **ya no escribe a
`0x02002810`** — ese valor ahora se escribe a `0x02003024`, y
`0x02002810` mismo aparece como VALOR (no dirección) en otra escritura.
La estructura del free-list se corrió de lugar en memoria — esperable
dado todo el código nuevo descubierto/lifteado en las sesiones
intermedias (más asignaciones/escrituras tempranas que antes). Compara
direcciones hardcodeadas de estructuras dinámicas es frágil ante
cualquier cambio en el código que corre antes.

**Fix de metodología: usar la EJECUCIÓN de una dirección fija (código,
no datos dinámicos) como checkpoint, no una ESCRITURA a una dirección
de datos.** Las direcciones de código (ROM/IWRAM) no se mueven nunca,
a diferencia de estructuras asignadas dinámicamente en EWRAM. Nuevo
`tools/trace/cycle_checkpoint_probe.lua` (por si hace falta volver a
comparar por escritura a futuro) + reuso de `exec_cycles_probe.lua`
(ya existía, probe por ejecución) apuntado a la entrada de
`func_08027b88` misma.

**Medido limpio (SaveRAM confirmado y re-limpiado después de un
descuido que lo contaminó entre dos corridas, mismo patrón de
siempre):**
- Hardware real: primera ejecución de `func_08027b88` en el ciclo
  **688402** (frame 3) — idéntico con o sin SaveRAM contaminado,
  confirma que este checkpoint temprano no depende de datos de
  guardado.
- Nuestro modelo: primera ejecución en el ciclo **652558**.
- **Brecha: 35844 ciclos, ~5.5% — prácticamente IDÉNTICA a la última
  medición conocida (688412 vs 652599, 2026-10-22), pese a todos los
  cambios de código de las sesiones intermedias.**

**Conclusión: la brecha es real, estable y no se movió** — ninguna de
las correcciones/descubrimientos de las últimas sesiones la empeoró ni
la mejoró de rebote (confirma, de paso, que el fix de wait-states de
DMA/EWRAM del 2026-10-22 sigue vigente y no se rompió). **No se
identificó todavía DÓNDE se acumulan los ~35844 ciclos** — misma
situación que antes de esta re-medición, solo que ahora confirmada con
metodología robusta en vez de un checkpoint potencialmente obsoleto.
Próximo paso real, si se retoma: bisección entre el arranque (ciclo 0)
y este checkpoint (652558 simulado / 688402 real) — medir un punto
intermedio real con `exec_cycles_probe.lua` sobre alguna función
conocida a mitad de camino de la cadena de inicialización, para
acotar en qué mitad del camino se concentra la diferencia, y repetir.

**136/136 tests, 0 regresiones** — pura medición, ningún archivo de
`src/`/`generated/` tocado.

## 2026-10-23 (continuación) — Causa real encontrada y corregida: `cycle_mem_access_extra()` nunca cobraba wait-states de ROM como ORIGEN de datos (solo como fetch de instrucción) — brecha baja de ~5.5% a ~1.08%

Bisección continuada en el tramo pre-`main()` ya localizado. El
desvío inicial llevó a una pista falsa (DMA del crt0, descartada: los
4 DMA reales de limpieza de memoria ocurren DESPUÉS de que la brecha
ya existe por completo, cronometrados vía `run_transfer()`/`gdb` —
cumulative `g_cpu_cycles` en el primer DMA real es `96101`, DESPUÉS de
la entrada a `main()` en `95847`). El verdadero origen: `main()` llama
dos veces a `func_08000288` ANTES de su propio trabajo — no es DMA,
**es un loop de software puro** (`LDR` de 4 bytes desde ROM + `STR` al
destino, decremento, rama — sin SWI, sin `dispatch_call`, sin tocar
ningún registro de DMA). Son las copias reales `.data` de ROM→IWRAM
(5552 bytes) y ROM→EWRAM (10232 bytes) del arranque real (crt0),
confirmado con `gdb` leyendo `r1`(src)/`r2`(dst)/`r4` en cada llamada.

**La causa real:** `cycle_mem_access_extra()` (`cycle_hook.h`) solo
conocía EWRAM como región con wait-state real para un LOAD/STORE de
una instrucción lifteada — **nunca cobraba nada cuando el DATO leído
o escrito vivía en ROM.** GBATEK no distingue "acceso a instrucción"
de "acceso a dato" para wait-states: paga la misma tabla de `WAITCNT`
en ambos casos. El modelo ya cobraba esto correctamente para el
FETCH de una instrucción que vive en ROM (`cycle_rom_wait_extra()`,
ya usado en todo el código generado) — pero un `LDR`/`STR` cuyo
DESTINO/ORIGEN de datos cae en ROM (como este loop de copia, que lee
1388+2558 words directo de ROM) nunca pagaba nada extra por ese lado.
Con miles de accesos reales en este loop puntual, el déficit se
acumula rápido.

**Fix (`cycle_mem_access_extra()`, `src/runtime/cycle_hook.h`):**
agregado el rango ROM (`0x08000000`-`0x0A000000`), reusando
`cycle_rom_wait_extra()` (ya lee `WAITCNT`) para el costo de 8/16 bits,
y `2*N+1` para 32 bits (GBATEK: ROM tiene bus real de 16 bits, un
acceso de 32 bits son dos accesos secuenciales de 16 — mismo criterio
de aproximación ya usado para el caso EWRAM existente, sin distinguir
N real de S real por separado). Cambio de una sola función inline en
un header — no hace falta re-lifteat nada, solo recompilar.

**Resultado, mismo checkpoint ya validado (`func_08027b88`, ejecución
real):** nuestro modelo pasa de **652558** a **681048** ciclos;
hardware real sigue en **688402**. **Brecha: de ~5.5% a ~1.08%**
(35844 → 7354 ciclos). **136/136 tests, 0 regresiones**, `test_boot`
sigue llegando limpio a 900 frames naturales (857 `VBlankIntrWait`,
antes 858 — shift mínimo esperable).

**"Voz 8" sigue sin resolverse con este fix solo** — se probó de
nuevo con `BOOT_INPUT_CSV=to_main_menu.csv`: sigue abortando en
`dispatch_call: 0x00000000`. El ~1% de brecha residual, aunque mucho
más chico, aparentemente todavía alcanza para desalinear el momento
exacto en que el asignador de voces busca un canal libre. No se
investigó más a fondo esta sesión si queda algo más por cerrar en esa
brecha residual, o si "voz 8" necesita algo adicional más allá de
calibración pura.

## 2026-10-23 (continuación) — "Voz 8" rastreado hasta el mecanismo final: el registro `r12` NO es un estado de canal persistente, es un acumulador LOCAL de pila (`r11-0x2c`) de un loop interno de UNA sola llamada al mixer — confirma al 100% la conclusión original de hace varias sesiones (truco real del motor, no bug nuestro)

A pedido explícito del usuario ("aun no avanza más... invertir en
timing fino de audio"), se continuó el rastreo de `r12=0xc4` (el
índice que cae fuera de la tabla de 13 sub-handlers) un nivel más
profundo, con `gdb` sobre el arnés determinista.

**Primer hallazgo: `r12=0xc4` NO viene de `channel_struct[+0x14]`
directo, como sugería la nota de la investigación original — viene de
`r12 = r2 & ~3` (alineado a 4 bytes), donde `r2` se lee de una
variable LOCAL de pila (`mem_read32(r11-0x2c)`), confirmado leyendo
`generated/func_03000c48.c` línea 854.** Esa variable local se llena
unas líneas antes con un loop que la incrementa de a 1
(`lr=r1+1`, condicional, escrito de vuelta a la misma dirección de
pila) — es decir, es un ACUMULADOR INTERNO de la llamada actual al
mixer, reseteado en cada invocación, NO un campo persistente del
struct de canal entre frames.

**Segundo hallazgo, con `gdb` trazando 22 llamadas reales al mixer
hasta la que crashea:** en las 19 llamadas anteriores a la que
crashea, el registro que sirve de "límite" de este acumulador (`r8`)
vale `0` consistentemente (loop no hace nada). **Solo en la llamada
que termina crasheando, `r8=0x114` (276)** — un valor genuino de
longitud/límite de buffer para el canal recién asignado a voz 8,
leído (en algún punto anterior no rastreado hasta el final esta
sesión) de datos reales del canal. El acumulador local llega a
`0xc6`→`0xc4` (bien DENTRO del límite real `0x114=276` — la
comparación `r8<=r2` en la línea 808 da `falso`, el loop está
funcionando exactamente como debería para SU propio propósito).

**Confirmación completa de la conclusión original (2026-10-21, antes
de esta sesión): el valor `0xc4` es perfectamente VÁLIDO para lo que
realmente representa (una posición de reproducción PCM, bien dentro
de su buffer real de 276 unidades) — el "bug" es exclusivamente que
el motor de audio real REUSA ese mismo registro, sin limpiarlo, para
un cálculo de índice de la cola de `_user_irq_handler` completamente
no relacionado — un truco deliberado del ROM original, no un error de
lifting ni de nuestro modelo de ciclos.** La única pregunta real que
queda (ya identificada hace varias sesiones, nunca resuelta): si el
mixer real, en el momento equivalente en hardware real, tiene este
MISMO acumulador en un valor ≤0x30 (dentro de la tabla de 13 entradas)
en vez de ~0xc4 — lo cual depende de CUÁNTOS "pasos" de este loop
interno ya corrieron para este canal específico en el momento exacto
en que se dispara el truco de reuso de cola, that a su vez depende de
cuántos ciclos de CPU/audio pasaron desde que el canal se asignó.

**Estado: entendido con precisión completa el mecanismo técnico, pero
NO resuelto.** Cerrar esto de raíz requiere, como mínimo, una de estas
dos cosas (ninguna trivial, ambas quedan fuera del alcance razonable
de esta sesión ya muy larga):
1. Decodificar por completo el loop interno del mixer (qué determina
   cuántas "iteraciones" hace por canal en una sola llamada — muy
   probablemente ligado a cuántos ciclos de CPU pasaron desde el
   último tick de audio, lo cual reconecta con calibración de ciclos,
   pero esta vez específica del subsistema de audio/Timer1, no del
   arranque general).
2. Decompilar a fondo la aritmética de posición/loop del motor
   Sappy/M4A (de dominio público en descompilaciones como
   `pokeemerald`) para entender qué campo real del canal determina
   `r8=0x114` y de ahí derivar si nuestro modelo lo calcula bien.

**136/136 tests, 0 regresiones** — pura investigación con `gdb`,
ningún archivo de `src/`/`generated/` tocado esta entrada.

## 2026-10-23 (continuación) — Decodificado el mixer Y el asignador COMPLETOS con Ghidra; descartadas TODAS las hipótesis de "bug de lógica" por datos ROM-constantes verificados — la única variable real que queda es cuántos ticks de mezcla ya pasaron para este canal, no calibración general de arranque

A pedido explícito del usuario ("seguí sin preguntar, tomá las
decisiones vos"), se decompilaron con `DecompileOne.java` las dos
funciones centrales completas (antes solo se habían leído fragmentos
del `.c` lifteado línea por línea): `func_03000c48` (el mixer, 1485
líneas lifteadas → 175 líneas de pseudo-C legible) y `func_03000094`
(el asignador, 650+ líneas lifteadas → 108 líneas). Mucho más rápido y
mucho más claro que seguir leyendo C generado a mano — confirma que
esta herramienta debería usarse DESDE EL PRINCIPIO en vez de como
último recurso.

**El mixer decompilado revela el algoritmo real de avance de posición
PCM del motor Sappy/M4A** (forward/reverse looping con wraparound,
patrón público conocido de descompilaciones como `pokeemerald`):
`channel[+8]`=puntero de lectura actual (dirección ABSOLUTA de ROM
dentro de los datos de la muestra), `channel[+0xc]`=puntero de fin,
`channel[+0x14]`=paso de reproducción (8.8 fixed point, signo=
dirección), `channel[+0x1c]`/`[+0x28]`=estado de loop. El valor
`local_30` que termina convirtiéndose en el `r12=0xc4` que causa el
crash es la "distancia hasta el fin del buffer, en muestras,
alineada a 4" — **un cálculo perfectamente legítimo para SU propio
uso interno**, confirmado con los datos reales del canal:
`channel[8]=0x08b5009e`, `channel[0xc]=0x08b50164` (distancia real
`0xc6`=198 — una muestra de sonido corta, ~198 bytes, consistente con
un efecto de "confirmar idioma").

**El asignador decompilado revela EXACTAMENTE qué decide el hardcodeo
de voz=8** (línea 67-73 del pseudo-C): `if (*pbVar8 == 2) { bVar2 = 8;
} else { bVar2 = (channel[0x22] & *pbVar8) << 3; }`, donde `pbVar8`
resulta ser el puntero ya conocido de sesiones anteriores
(`mem_read32(0x30002e0) = 0x03000092`, confirmado por
`tools/trace/exec_trajectory_probe.lua` hace varias sesiones: primeros
bytes `02 00 f0 47`). **`*pbVar8 = mem_read8(0x03000092) = 0x02` — ES
DATO ROM CONSTANTE, no estado dinámico.** Esto significa que el
hardcodeo de voz=8 **se dispara exactamente igual en hardware real**
para esta misma ruta de asignación — confirma al 100%, con evidencia
nueva y distinta, la conclusión ya documentada hace varias sesiones
("cualquier canal inicializado por esta ruta SIEMPRE recibe voz=8 por
diseño real del motor, no es un bug").

**Se verificó, uno por uno, que CADA valor relevante de la cadena es
ROM-constante o fijo, descartando sistemáticamente cada hipótesis de
"bug de lógica/lifting":**
- `channel[0x21]=0`: viene de otro gate ROM-constante
  (`*0x30002e4`) + `param_6==0` → rama determinista, sin divergencia
  posible.
- `channel[8]`/`channel[0xc]` (posición/fin real): direcciones ABSOLUTAS
  de ROM, calculadas desde `param_1` (puntero al sonido específico) —
  ROM-constante si `param_1` mismo es correcto (no se encontró
  evidencia de que no lo sea).
- **`param_3` (cuántas muestras mezclar en esta llamada al mixer):
  medido con `gdb` en 5 llamadas reales consecutivas — SIEMPRE
  `0x114`=276, una CONSTANTE FIJA, no un valor que varíe con el
  timing.** Descarta la hipótesis de que la brecha de calibración
  general (ya reducida a ~1.08%) sea la causa directa de ESTE valor
  puntual.

**Conclusión, tras descartar sistemáticamente cada pieza de datos
ROM-constante: la única variable que queda sin verificar es si ESTA
es realmente la PRIMERA vez que el mixer procesa este canal desde su
asignación, o si ya corrieron varios ciclos de mezcla previos que
fueron avanzando `channel[8]` desde un valor inicial más grande hasta
los ~198 bytes-restantes capturados.** Si el número de "ticks de
mezcla ya transcurridos desde la asignación" difiere entre nuestro
modelo y hardware real (aunque cada tick individual sea
determinista/ROM-driven), el REMANENTE exacto en el momento del
crash también diferiría — reconectando con timing, pero de forma
mucho más acotada que "calibración general de arranque": sería
específicamente "cuántos ticks de Timer1/mezcla de audio pasaron
entre la asignación del canal y el primer intento real de
reproducirlo", no el ~1.08% residual ya medido del arranque general.

**No investigado más esta sesión — requiere trazar `channel[8]` a
través de MÚLTIPLES llamadas consecutivas al mixer desde el momento
exacto de la asignación (no solo la última, que ya se hizo), para
confirmar cuántos "ticks" ya pasaron y si ese conteo es plausible o
sospechosamente alto.** Herramientas y método ya están listos
(`DecompileOne.java`, el arnés determinista, los breakpoints de `gdb`
ya usados en esta entrada) — el próximo paso es mecánico, no
exploratorio: repetir el mismo patrón de trazado para el canal entre
su asignación y el crash, contando cuántas veces se reduce
`channel[8]`.

**136/136 tests, 0 regresiones** — pura investigación con Ghidra y
`gdb`, ningún archivo de `src/`/`generated/` tocado.

## 2026-10-23 (continuación) — Localizado el número exacto: nuestro modelo llama al secuenciador de audio UNA vez de más que hardware real para el mismo punto (21 vs 20), pese a arrancarlo 9 frames ANTES — descarta "cuántas muestras pide cada tick" (es una constante ROM fija, 276) y acota la causa a CUÁNDO el secuenciador hace trabajo real

Continuación directa (a pedido explícito del usuario, "seguí sin
preguntar"). Se decompilaron con `DecompileOne.java` dos funciones más:
`func_03001080` (el secuenciador real) y, siguiendo su cadena hasta la
fuente de `param_3` (cuántas muestras mezclar por llamada al mixer),
`FUN_080497f8` (una función ROM de 90 bytes, no catalogada hasta
ahora en `symbols/functions.csv` con ese nombre descriptivo pero sí ya
lifteada bajo `FUN_080497f8`).

**`FUN_080497f8` decodificada por completo:** `param_3` NO se calcula
a partir de ciclos transcurridos — es un **literal ROM fijo, `0x114`
(276)**, devuelto completo cada vez que un gate (comparación de dos
globales IWRAM, `*0x08049864 == *0x08049868`, mas un contador de
"slot" que envuelve cada 4) da verdadero; si no, devuelve `0`. Esto
descarta la hipótesis de la entrada anterior ("quizás `param_3` varía
con el timing") — es binario: 276 o 0, nunca un valor intermedio.

**Medido con `gdb` cuántas veces ya corrió el secuenciador
(`func_03001080`) para el momento exacto en que `func_0802401c` (el
handler de "A presionada", ya confirmado idéntico en ambos lados)
dispara por primera vez:** nuestro modelo, **21 llamadas**. Con un
probe nuevo de BizHawk (`tools/trace/seq_call_count_probe.lua`,
SaveRAM limpio, mismo input real `to_main_menu.csv`), hardware real:
**20 llamadas** — **una de más en nuestro modelo**, con un buffer de
canal de solo ~198 muestras y cada llamada activa consumiendo hasta
276 de un golpe, una sola llamada de más alcanza de sobra para
explicar el crash completo.

**Dato que complica la lectura simple ("arranca antes, suma más
llamadas"):** con un segundo probe nuevo
(`tools/trace/seq_first_call_probe.lua`, sin input, mismo criterio),
**hardware real arranca el secuenciador en el frame natural 30 —
nuestro modelo lo arranca en el frame 21, 9 frames ANTES.** Pese a ese
arranque mucho más temprano, el conteo final de llamadas da
CASI IGUAL (21 vs 20, no ~30 vs 20 como se esperaría si tickeara una
vez por frame sin parar desde el arranque). **Esto significa que el
secuenciador NO hace "trabajo real" en cada frame que corre — tiene su
propio gating interno** (coherente con `FUN_080497f8` devolviendo `0`
la mayoría de las veces) **que, en ambos lados, termina convergiendo a
un conteo de llamadas casi idéntico pese al distinto punto de
arranque — la divergencia real no está en CUÁNDO arranca, está en
exactamente CUÁL de esas ~20 llamadas hace trabajo real y cuál no.**

**Estado: localizado con precisión milimétrica (una llamada de
diferencia, en un punto exacto del arranque) pero NO resuelto —
requiere rastrear llamada por llamada (de las ~20-21) cuáles pasan el
gate de `FUN_080497f8`/`*0x08049864==*0x08049868` en cada lado, para
encontrar la ÚNICA llamada donde diverge.** Es mecánico (mismo patrón
de breakpoints + probes ya usado toda esta entrada) pero son ~20
puntos de comparación, no uno — trabajo real para la próxima sesión,
no algo para resolver "a ciegas" adivinando.

**136/136 tests, 0 regresiones.** Herramientas nuevas, reutilizables:
`tools/trace/seq_call_count_probe.lua`,
`tools/trace/seq_first_call_probe.lua`.

## 2026-10-23 (continuación, cierre de esta investigación) — El gate de `FUN_080497f8` decodificado al detalle: un patrón cíclico de 4 fases ligado a un índice de buffer DMA real — la causa final es sincronización entre DOS relojes distintos (VBlank vs Timer1/DMA), no un solo número que calibrar

Último tramo de esta investigación (a pedido del usuario, "seguí sin
preguntar"). Se instrumentó con `gdb` el gate interno de
`func_080497f8` (dos punteros ROM-constantes, `0x8049864`/`0x8049868`,
que apuntan a EWRAM justo antes del pool de canales —
`0x020008b0`/`0x020008a8` — más un contador de fase en
`0x804986c`→EWRAM `0x020008a4`) a lo largo de 8 llamadas consecutivas
reales, con doble dereferencia correcta (el primer intento confundió
el puntero con el valor — error propio, corregido en la misma
entrada).

**Patrón real observado:** el valor en `0x020008b0` ("índice de buffer
DMA actual", casi seguro incrementado por la IRQ real de recarga del
FIFO de DMA Sound — Timer1, NO VBlank) avanza de a 1 cada ~3-4
llamadas al secuenciador (que SÍ corre una vez por VBlank). Un
contador de fase de 4 valores (`0,1,2,3`, en `0x020008a4`) sincroniza
con ese avance, y **quienes caen en fase `2` saltan la llamada entera
(`gate=0`, cero muestras procesadas esa vez)** — confirmado
empíricamente: llamadas #17 y #21 (de las 22 trazadas) dan `gate=0`,
el resto `gate=1`.

**Conclusión real, distinta a "ajustar un número de calibración":**
esto es la interacción de DOS relojes de hardware reales corriendo a
ritmos distintos — VBlank (el secuenciador, 59.7275 Hz) y Timer1/DMA
FIFO (el "índice de buffer", mucho más rápido, parte del motor DMA
Sound ya implementado en Fase 4) — **sincronizados por una FASE que
depende de la relación EXACTA entre ambos relojes, no de un solo
"costo por ciclo" que se pueda subir o bajar.** La brecha de ~1.08%
de CPU ya cerrada esta sesión puede desplazar esta fase sin cambiar
"cuánto" diverge en total — un error de fase chico en el momento
correcto (como el que separa 20 de 21 llamadas reales) es *más*
sensible a esto que a la magnitud bruta de la brecha general.

**Esto es, honestamente, el límite real de lo que esta sesión puede
resolver sin auditar directamente `src/runtime/audio.c`/`timer.c`
contra la fórmula exacta de GBATEK para el período de recarga del
FIFO de DMA Sound (Timer1 overflow rate) y comparar ESE período
específico, ciclo a ciclo, contra BizHawk — un trabajo acotado,
concreto, pero que necesita su propia sesión dedicada con la cabeza
fresca, no el final de una ya muy larga.** Queda documentado con el
mecanismo COMPLETO (los 4 niveles: secuenciador → gate de 4 fases →
posición PCM del canal → tabla de 13 sub-handlers reusada como índice
de IRQ) para que la próxima sesión audite directamente
`src/runtime/audio.c`/`timer.c` en vez de seguir rastreando con `gdb`
desde cero.

**136/136 tests, 0 regresiones** — pura investigación, ningún archivo
de `src/`/`generated/` tocado en esta entrada ni en las dos
anteriores de hoy.

## 2026-10-23 (corrección final) — `timer.c` auditado: Timer1/DMA Sound YA es preciso (corre sobre el reloj real de hardware, no sobre la estimación de costo de instrucciones) — la causa real es que el secuenciador arranca 9 frames antes de lo debido, y ESO sí es la brecha general de calibración, no algo audio-específico

Último chequeo de esta investigación. Se auditó `src/runtime/timer.c`
contra la entrada anterior (hipótesis: "quizás Timer1 está mal
calibrado"). **Resultado: `timer_step()` se llama con
`PPU_CYCLES_PER_LINE` desde `advance_one_line()` (`scheduler.c`) —
depende de `g_hw_cycles`, el reloj de hardware REAL (scanlines,
`PPU_CYCLES_PER_LINE=1232`, constante fija de GBATEK), NO de
`g_cpu_cycles` (nuestra estimación de costo de las instrucciones del
juego).** Esto significa que el Timer1/DMA Sound FIFO (el "índice de
buffer" que gatilla el patrón de 4 fases de la entrada anterior) **ya
es cycle-accurate contra hardware real por construcción** — no hace
falta auditar su fórmula, GBATEK, ni nada específico de audio.

**Esto reencuadra la causa real:** la pieza que SÍ diverge es CUÁNDO
arranca el secuenciador (frame natural 21 en nuestro modelo, 30 en
hardware real, ya medido en la entrada de hoy sobre
`seq_first_call_probe.lua`) — y como el conteo de frames naturales es
TAMBIÉN reloj-de-hardware-puro (VBlank real, no estimación), un
desfase de 9 frames ahí **no es un misterio de audio: es la brecha
general de calibración de ciclos de CPU (la que bajamos de ~5.5% a
~1.08% hoy mismo) actuando sobre el código de inicialización del
juego que corre ANTES de habilitar el secuenciador** — cuánto trabajo
estimado "entra" en cada VBlank real determina en qué frame natural
se termina ese tramo de inicialización, y un ~1% de error acumulado
sobre ~21-30 frames (~600.000-840.000 ciclos reales) es perfectamente
capaz de mover el resultado varios frames.

**Conclusión real: NO hace falta un proyecto de calibración
específico del motor de audio — hace falta CONTINUAR la bisección
general de calibración ya empezada hoy (`func_08027b88`,
~5.5%→~1.08%), esta vez apuntada al tramo específico entre el
arranque y "el secuenciador se habilita" (frame natural ~21-30), en
vez de seguir explorando el motor Sappy/M4A en sí (que ya se demostró
ROM-constante y determinista en cada pieza auditada hoy).** Esto
simplifica el próximo paso real para la próxima sesión: es la MISMA
bisección de calibración de siempre (mismo método, mismas
herramientas — `exec_cycles_probe.lua`/`gdb`), con un objetivo nuevo y
preciso en vez de uno difuso.

**136/136 tests, 0 regresiones** — auditoría de código existente, sin
cambios.

## 2026-10-23 (verificación de rigor, RESUELTA) — Los "9 frames" SÍ son consistentes: `func_08027b88` ocurre en el frame natural 2 (nuestro) vs 3 (real) — un desfase chico que CRECE a 9 frames hacia el arranque del secuenciador, confirmando que hay OTRA fuente de brecha concentrada todavía sin encontrar, no un error de medición

Antes de seguir construyendo sobre "el secuenciador arranca en el
frame 21 nuestro vs 30 real" se cuestionó la cifra (entrada anterior,
ahora corregida): 9 frames de diferencia parecían demasiado grandes
comparados con los `7354` ciclos (~1.08%) ya medidos en
`func_08027b88`. **Se verificó directamente en qué frame natural
ocurre `func_08027b88` en cada lado — y el misterio se resuelve
solo:** nuestro modelo lo alcanza en el **frame natural 2**
(`g_hw_frames_done=2`, confirmado con `gdb`); hardware real lo
alcanza en el **frame 3** (ya medido hoy mismo con
`exec_cycles_probe.lua`: `HIT #1: frame=3 cycles=688402`). **Un
desfase de apenas 1 frame en ese punto — perfectamente consistente con
~1.08%** (no hay ninguna inconsistencia de referencia entre
`g_hw_frames_done` y `emu.framecount()` de BizHawk, miden el mismo
evento desde el mismo punto).

**La conclusión real, entonces, no es "la medición de 9 frames está
mal" — es que la brecha CRECE de 1 frame (en el punto ~frame 2-3) a 9
frames (en el punto ~frame 21-30), dentro del MISMO arranque.** Esto
es exactamente el mismo patrón ya encontrado y corregido hoy (la
brecha NO es uniforme: se concentra en lugares puntuales, como las dos
copias de `.data` vía software — ver la entrada de hoy sobre
`cycle_mem_access_extra()`) — **hay con casi total seguridad OTRA
fuente de brecha concentrada, de la misma familia, en algún lugar del
tramo entre `func_08027b88` (frame ~2-3) y el arranque del
secuenciador (frame ~21-30), todavía sin localizar.**

**Próximo paso real, bien acotado:** repetir exactamente el mismo
método que ya funcionó hoy (bisección con `exec_cycles_probe.lua` +
`gdb`, buscando una función intermedia entre esos dos puntos,
igual que se hizo para encontrar las copias DMA) dentro de esta
ventana específica, en vez de en todo el arranque como se hizo la
primera vez.

**136/136 tests, 0 regresiones** — verificación de rigor sobre una
conclusión de esta misma sesión; se confirmó como válida en vez de
descartarla sin chequear.

## 2026-10-23 (cierre real de la sesión, sin resolver) — Bisección hasta el punto exacto: `func_08037c0c` (el escaneo de 4 slots de guardado, probablemente protocolo EEPROM real) concentra ~4.15M de los ~6M de ciclos antes de habilitar interrupciones — NO se confirmó si ese monto es correcto contra hardware real

Bisección directa, acotada al tramo ya identificado
(`func_08027b88`/frame~2-3 hasta el arranque del secuenciador/frame
~21-30). Se encontró primero que **ninguna interrupción se sirve en
absoluto antes del frame natural 21** (`func_03001ba0`, el
despachador real de IRQ, nunca corre antes de ese punto) — la causa
raíz es que `main()` (`func_08025c0c`) recién pone `IME=1` en el paso
`func_0801f8a8` (confirmado con `gdb`, watchpoint sobre
`g_io[0x208]`), a los `6064099` ciclos desde el arranque.

**Midiendo cada uno de los ~25 pasos de inicialización de `main()`
hasta ese punto:** la inmensa mayoría de esos ~6M de ciclos está
concentrada en UN SOLO paso, `func_08037c0c` — de
`682014` a `4836507` ciclos, **+4.154.493 ciclos** (más del 70% del
total). El resto de los ~25 pasos suma apenas unos cientos de miles
de ciclos combinados.

**`func_08037c0c` ya estaba identificado desde una investigación
MUCHO más temprana de esta sesión** (antes de toda la cadena de "voz
8") como el loop real que escanea los 4 slots de guardado
(`docs/HARDWARE.md`, ya documentado), y una de sus dependencias
(`func_0804ca80`) ya se decodificó HOY MISMO y se confirmó que YA NO
es costosa (la pista vieja de "~188000 ciclos" murió, ver entrada de
hoy). Pese a eso, el COSTO TOTAL del loop completo sigue siendo
enorme — **candidato fuerte: el protocolo real de EEPROM** (ya
documentado en `docs/DECISIONS.md` 2026-10-19: "transmite 1 bit por
cada unidad de 16 bits transferida"), que en hardware real es
genuinamente lento por diseño (protocolo serial bit a bit, no DMA de
golpe) — **esto podría ser trabajo legítimamente caro que ambos lados
deberían pagar por igual, no necesariamente un bug de calibración.**

**No se confirmó si `4.154.493` ciclos es el monto CORRECTO** (no se
midió el equivalente real contra BizHawk para este paso puntual) —
sin esa medición, no se puede distinguir "esto ya está bien, es
trabajo real de EEPROM" de "esto todavía está mal calibrado". **Esta
es la pregunta concreta y acotada para retomar, con el método ya
probado hoy** (`exec_cycles_probe.lua` apuntado a la entrada/salida de
`func_08037c0c`, comparado contra el mismo punto en nuestro modelo).

**No se corrigió nada esta entrada — es investigación de bisección
pura, llevada hasta el límite de lo verificable sin una medición
nueva contra hardware real.** 136/136 tests, 0 regresiones.

## 2026-10-23 (RESUELTO — "voz 8" arreglado de verdad) — `save_eeprom_dma_write()` nunca cobraba el costo real de una escritura de EEPROM (GBATEK: ~108368 ciclos / ~6.5ms por escritura); con ~500+ escrituras reales durante el escaneo de los 4 slots al arranque, esto era la pieza más grande de la brecha de calibración — corregido, medido, y el crash ya NO ocurre

Siguiendo exactamente la pregunta que dejó abierta la entrada anterior
("¿`func_08037c0c` gasta `4.154.493` ciclos porque es trabajo real de
EEPROM, o porque algo ahí todavía cobra de menos?"): se leyó
`src/runtime/save.c` completo. `save_eeprom_dma_write()` arma la
escritura real de 8 bytes bit a bit (protocolo correcto, ya verificado
en una entrada anterior, 2026-10-19) pero **nunca suma nada a
`g_cpu_cycles`** — ni siquiera el costo genérico de "2 ciclos por
unidad" que paga cualquier otra transferencia DMA en `dma.c`, porque
`run_transfer()` intercepta el DMA de EEPROM (`save_is_eeprom_port()`)
ANTES de llegar al loop genérico que cobra eso.

En hardware real, una escritura de EEPROM no es instantánea: el chip
borra el byte viejo y programa el nuevo internamente, y el juego tiene
que esperar ese ciclo (por polling del bit "listo" o por un delay fijo)
antes de poder seguir. GBATEK (nocash, sección "GBA Cartridge EEPROM")
documenta ese costo en **~108368 ciclos reales (~6.5ms a 16.78MHz)**
por escritura — confirmado por WebSearch contra la fuente primaria, no
inventado. Se agregó `g_cpu_cycles += UINT32_C(108368);` al final de la
rama de escritura real de `save_eeprom_dma_write()` (NO en la rama de
lectura, que solo arma un pedido pendiente — `save_eeprom_dma_read()`
sigue sin costo propio, consistente con que leer no tiene el mismo
ciclo de borrado/programado).

**Medición antes/después, mismo checkpoint ya usado toda la sesión
(`func_0801f8a8`, donde `main()` pone `IME=1`):**

| | frame natural | ciclos |
|---|---|---|
| antes del fix | 21 | 6.064.099 |
| después del fix | 30 | 8.448.195 |
| hardware real (BizHawk, `scratch_ime_real.txt`) | 29 | 8.154.557 |

El desfase de "9 frames" que venía creciendo desde `func_08027b88`
(entrada anterior) prácticamente desaparece (30 vs 29 — 1 frame, el
mismo orden de magnitud que el ~1.08% ya aceptado como piso realista
para este modelo de ciclos no cycle-exact).

**Verificación de que esto arregla el crash de verdad, no solo el
número:** `BOOT_FRAME_LIMIT=900 BOOT_INPUT_CSV=tools/trace/inputs/to_main_menu.csv
./build/test_boot.exe` — antes del fix, esto terminaba con
`dispatch_call(): 0x00000000` (el crash de "voz 8" que bloqueó toda
esta sesión). **Después del fix, completa los 900 frames sin ningún
abort.** Corrida dos veces, salida byte-idéntica (`diff` sin
diferencias) — sigue siendo 100% determinista. `ctest`: **136/136,
0 regresiones.**

Esto cierra, en la práctica, la cadena completa de siete entradas de
hoy sobre "voz 8": no era un bug del asignador de voces, ni del mixer,
ni del secuenciador, ni de lifting en ninguna de las funciones de esa
cadena (todas correctas, confirmado una por una) — era, como las dos
veces anteriores en esta misma sesión (las copias de `.data` vía
software, y antes el wait-state genérico de ROM), un costo de ciclos
real del hardware que el runtime no estaba cobrando. **Patrón a
recordar para la próxima brecha de calibración que aparezca:** cuando
algo "se adelanta" de forma consistente y concentrada en un tramo
puntual, buscar primero una ruta de HLE (BIOS, DMA, EEPROM, lo que
sea) que intercepte ANTES del punto genérico donde normalmente se
cobran ciclos — es el patrón que se repitió las tres veces.

**Pendiente, no bloqueante:** no se volvió a correr la batería amplia
de probes de BizHawk para confirmar que este fix no introduce una
divergencia nueva en otro punto del arranque (solo se re-midió el
checkpoint de IME). Ninguno de los dos invalida la evidencia ya
reunida — son la verificación natural que sigue.

**ACTUALIZACIÓN misma fecha — verificado también con `sims_play.exe`
interactivo, no solo con el arnés determinista.** Se lanzó el binario
real, se le dio foco real de ventana (`SetForegroundWindow` + click en
el área cliente — `AppActivate` de PowerShell resultó NO confiable
para esta ventana SDL: reportaba éxito sin que el teclado real llegara
al proceso) y se enviaron pulsaciones reales de teclado (tecla `Z` =
botón A, `Enter` = Start, flechas) durante más de 90 segundos
corridos, incluyendo exactamente la secuencia que antes crasheaba
(confirmar idioma con A en la pantalla de selección). **El proceso
nunca se cerró ni abortó** — se confirmó input real llegando al juego
(el cursor de selección de idioma se movió visiblemente entre capturas
de pantalla, terminando en "Español" tras varias pulsaciones). Esto
cierra el último punto pendiente de esta entrada: el fix no es solo
correcto en el arnés determinista, sostiene una sesión interactiva
real.

**ACTUALIZACIÓN misma fecha — batería completa de 15 checkpoints
(`tools/trace/multi_step_probe.lua`, ya existente) corrida contra
hardware real (BizHawk, SaveRAM limpio) y contra nuestro modelo (gdb +
`test_boot`, mismo input `to_main_menu.csv`, misma ventana de 35
frames) para descartar una divergencia nueva introducida por el fix en
otro punto del arranque:**

| checkpoint | real (frame/ciclos) | nuestro (frame/ciclos) | diff (real-nuestro) |
|---|---|---|---|
| `main_entry` 08025c0c | 1 / 131490 | 0 / 123490 | +8000 |
| 080393d4 | 1 / 131580 | 0 / 123560 | +8020 |
| 080350a4 | 1 / 131650 | 0 / 123623 | +8027 |
| 0801f854 | 3 / 686006 | 2 / 677973 | +8033 |
| 08027830 | 3 / 686858 | 2 / 679348 | +7510 |
| 0801adf8 | 3 / 687054 | 2 / 679588 | +7466 |
| 08044fa0 | 3 / 688623 | 2 / 681365 | +7258 |
| 08037c0c (entrada savescan) | 3 / 689174 | 2 / 682014 | +7160 |
| 08027d54 | 26 / 7275982 | 26 / 7220603 | +55379 |
| 08047724 | 26 / 7278475 | 26 / 7224065 | +54410 |
| 0800109c | 26 / 7279148 | 26 / 7224421 | +54727 |
| 0800d564 | 27 / 7579061 | 27 / 7651306 | **-72245** |
| 080116b4 | 27 / 7581407 | 27 / 7653986 | -72579 |
| 08016a48 | 27 / 7592566 | 27 / 7668332 | -75766 |
| `IME_enable` 0801f8a8 | 29 / 8154557 | 30 / 8448195 | -293638 |

**Ningún checkpoint muestra una divergencia explosiva** (nada
parecido al "9 frames creciendo sin límite" de antes del fix) — la
brecha final en el punto de IME=1 es de 1 frame y ~3.6% de ciclos
(293638/8154557), consistente con el ~1.08% ya aceptado como piso
realista de este modelo no cycle-exact, más el margen que el propio
fix de EEPROM introdujo (esperable: el costo de escritura real es una
aproximación de GBATEK, no cycle-exact tampoco).

**Hallazgo nuevo, no bloqueante, anotado para una futura sesión de
calibración:** entre `func_0800109c` y `func_0800d564` el signo de la
brecha se invierte de golpe (+54727 → -72245, un swing de ~127.000
ciclos concentrado en un solo tramo) — pasamos de estar ligeramente
ADELANTADOS a hardware real a estar ATRASADOS. Mismo patrón de "la
brecha se concentra en un punto puntual" ya visto tres veces esta
sesión (copias `.data`, wait-states de ROM, EEPROM) — candidato fuerte
para una próxima bisección si se retoma la calibración, pero **no
representa ningún riesgo de crash actual** (test_boot completa 900
frames limpio, `sims_play.exe` sostiene input real sin problema). No
se investigó más a fondo en esta sesión (CLAUDE.md principio 3: tareas
chicas — el objetivo de esta pieza era descartar una regresión nueva
del fix de EEPROM, no abrir una investigación de calibración nueva).

136/136 tests, 0 regresiones — solo medición, sin cambios de código.

## 2026-10-23 (RESUELTO -- bug real distinto, encontrado reproduciendo el reporte del usuario) -- 9 funciones de `symbols/functions.csv` estaban catalogadas como THUMB cuando en realidad son ARM

El usuario reportó, después de confirmar el fix de EEPROM: "aun asi
llega a la pantalla de maxis y se cierra". Reproducirlo a mano con
`sims_play.exe` vía automatización de teclado (SendKeys/SendInput de
PowerShell) resultó poco confiable -- SendKeys pierde pulsaciones
silenciosamente en esta ventana SDL (de 5 "Abajo" enviados, solo 1-2
registraban). El usuario aclaró su secuencia real por
`AskUserQuestion`: "fui al idioma español, apreté la tecla z [A] y
esperé".

**Primer hallazgo: el CSV de regresión existente (`to_main_menu.csv`)
solo prueba el camino con inglés por defecto (nunca presiona Abajo) --
nunca ejercitó "seleccionar un idioma distinto al default".** Se
construyó `tools/trace/inputs/to_espanol.csv` (5 Abajo + A) y se
corrió con el arnés determinista (`BOOT_FRAME_LIMIT=2000`) --
reprodujo un crash real, pero DISTINTO al de "voz 8":
`dispatch_call: direccion no resuelta: 0x0300097E`.

**Causa raíz (gdb + `DumpHalfwords.java`):** la cadena
`func_03001080`->`func_0804a758`->`func_08049f64`->`func_0804cd08`->`func_03000578`->
`dispatch_call(0x0300097e)` muestra que `func_03000578` termina en un
`b` a una dirección **constante literal**, no una tabla de punteros --
el lifter tradujo fielmente el `b` real, pero `func_03000578` estaba
catalogada como **THUMB** (4 bytes) cuando sus bytes reales son
inequívocamente **ARM** (segunda mitad de cada palabra de 32 bits
empieza consistentemente con el nibble de condición `0xE`). Una rama
THUMB de una función que en realidad es ARM no puede producir un
destino válido -- por eso `0x0300097e` caía a mitad de una instrucción
ARM ya catalogada. Mismo patrón ya documentado una vez para
`FUN_03003370` (asumido THUMB por default, era ARM), pero esta vez
afectó a 9 direcciones de una vez, todas descubiertas en sesiones
anteriores vía `discover_and_lift.py` (asume THUMB por default) sin
verificación manual byte a byte posterior.

**Verificadas las 9 con `DumpHalfwords.java`:** `030004b4`, `030004c0`,
`03000578`, `03000604`, `03000684`, `030006a4`, `030007c0`,
`030008a4`, `030008c8` -- todas con el patrón ARM inconfundible.
`030004da` (la única ya verificada manualmente antes) se re-confirmó
genuinamente THUMB.

**Corregidas con `DeleteFunctionAt.java` + `ReseedFunctionAt.java`**
(este último limpia el desensamblado viejo antes de re-fijar el
contexto correcto -- existía de una sesión anterior, nunca se había
usado en lote), una por una, verificando cada tamaño reportado contra
la siguiente dirección conocida. **8 de las 9 encajan perfectamente en
cadena, sin un solo byte de solapamiento ni hueco inesperado**:
`03000604`(128 bytes, termina exacto en `03000684`) -> `03000684`(32,
termina exacto en `030006a4`) -> ... -> `030008a4`(36, termina exacto en
`030008c8`) -> `030008c8`(232, **termina exactamente en `0x030009b0`**,
el límite de la función YA conocida de una sesión anterior) -- fuerte
evidencia de que la re-catalogación es correcta.

**`030004c0` queda EXPLÍCITAMENTE sin resolver, no forzado:** el
lifter detectó (`MalformedFunctionBoundaryError` ya existente) que un
`CBRANCH` en `0x030004d4` salta a `0x030004d8`, un byte antes del
límite calculado (24 bytes) y a solo 2 bytes de `030004da` (función ya
conocida). Mismo patrón de clusters de límites compartidos ya visto
en este proyecto -- investigación real pendiente, sacada del catálogo
en vez de forzada.

**Relifteadas las 8 correctas, tabla de dispatch regenerada, rebuild
limpio, 136/136 tests, 0 regresiones.** Repro de Español corriendo en
background al escribir esto para confirmar si resuelve el crash real
reportado por el usuario (ver próxima entrada).

## 2026-10-24 (investigación completada -- NO es un bug nuevo) -- Con el fix ARM/THUMB aplicado, el camino de Español llega mucho más lejos pero termina en el MISMO mecanismo de "voz 8" ya documentado, solo disparado más tarde

Tras corregir las 9 funciones miscatalogadas (entrada anterior), se
volvió a correr `to_espanol.csv` con `BOOT_FRAME_LIMIT=2000`. El
crash de `0x0300097E` desapareció -- el juego ahora progresa hasta la
VBlankIntrWait real **#80** (antes se detenía en la #29 por el bug de
modo) -- pero termina en **el mismo `dispatch_call: direccion no
resuelta: 0x00000000`** ya exhaustivamente documentado hoy mismo bajo
"voz 8".

**Backtrace idéntico al ya conocido** (confirmado con gdb,
`cpu->target==0`): `func_03000c48` (el mixer, línea 257) ->
`dispatch_call(0)`, llamado desde `func_03001080` (el secuenciador) ->
`func_0804c874` -> `func_0801f680` (handler de VBlank) ->
`func_03001ba0` (`_user_irq_handler`) -> `irq_service` ->
`advance_one_line`. Es EXACTAMENTE la misma cadena que las ~7 entradas
de ayer sobre "voz 8" (asignador de voces con hardcode ROM-constante,
mixer reutilizando un registro de pila como índice de tabla).

**Interpretación, no una regresión nueva:** la brecha de calibración
de ciclos nunca se cerró a cero (documentado explícitamente como
objetivo "mismo orden de magnitud, no exactitud" desde el plan
original de modelar ciclos) -- el fix de EEPROM de ayer la redujo de
~9 frames a ~1 frame en el punto de IME=1, y la batería de 15
checkpoints de ayer mismo ya había encontrado un swing residual de
~127000 ciclos sin investigar entre `func_0800109c` y `func_0800d564`
(ver entrada de ayer). El camino de Español, al reproducir el jingle
de EA + la fanfarria de Maxis (mucho más trabajo de audio sostenido
que "mover el cursor y confirmar" del camino en inglés), simplemente
le da tiempo suficiente a esa brecha residual para volver a agotar el
pool real de canales libres en el punto exacto en que hardware real sí
encuentra uno -- el mismo mecanismo, con más oportunidades de
manifestarse.

**No se fuerza ningún arreglo nuevo esta entrada.** Cerrar esto del
todo requeriría continuar la bisección de calibración ya identificada
como pendiente (el swing `0800109c`/`0800d564`), trabajo real y
acotado pero de la MISMA naturaleza que ya se hizo 3 veces esta sesión
-- no un misterio nuevo. Reportado con transparencia al usuario en vez
de seguir apurando una resolución completa en la misma sesión
(CLAUDE.md principio 3).

**Dos bugs reales, genuinamente distintos, encontrados y corregidos
hoy en el camino de "llegar a Maxis":** (1) 9 funciones
ARM-catalogadas-como-THUMB (entrada anterior, corregido) -- bloqueaba
el camino de Español específicamente, nunca antes ejercitado; (2) la
brecha de calibración de ciclos residual (NO corregida hoy, ya
conocida) -- la causa de que "voz 8" pueda seguir aaparenciendo en
sesiones de juego más largas/con más audio. 136/136 tests, 0
regresiones.

## 2026-10-24 (bisección adicional del swing 0800109c/0800d564) -- Localizado hasta 2 funciones de nivel 4, descartada la hipótesis de wait-states de VRAM/paleta/OAM con evidencia directa

Continuando la bisección pendiente (entrada "aun asi llega a la
pantalla de maxis" de ayer): el swing de ~165000 ciclos entre
`func_0800d564` y `func_0800ad04` (dos checkpoints del arranque de
`main()`) se localizó, nivel por nivel, usando el mismo método de
siempre (checkpoints en BizHawk real + gdb contra `test_boot`, SaveRAM
limpio cada vez):

`func_0800d564` → ... → **`func_0801bafc`** (trampolín de 22 bytes que
llama a 4 subfunciones en secuencia) → dentro de esa cadena,
**`func_0802ead8`** (otro trampolín, de solo 2 subfunciones) →
**`func_080278e4`** (~49000 ciclos de más en nuestro modelo) y
**`func_08024d18`** (~53000 ciclos de más), medidos con precisión
usando un probe de Lua que loguea TODAS las ejecuciones (no solo la
primera) para poder aislar la invocación específica dentro de esta
cadena de llamadas, ya que ambas funciones también se llaman desde
otros puntos del arranque.

**Hipótesis probada y DESCARTADA con evidencia directa:** el propio
código de `cycle_mem_access_extra()` (`src/runtime/cycle_hook.h`) ya
documenta que los wait-states reales de VRAM/paleta/OAM/IO (GBATEK)
nunca se modelaron por falta de evidencia. Se instrumentó
temporalmente (contadores globales, revertido después) para contar
accesos a esas 4 regiones específicamente durante la ventana del
swing (`g_cpu_cycles` entre 7590000 y 7840000) -- **resultado: 0
accesos a paleta/VRAM/OAM, 1 solo acceso a I/O.** La brecha NO es un
wait-state de hardware gráfico sin modelar.

**Ambas funciones son, a su vez, más trampolines** (`func_080278e4`
llama a `func_08027a48`/`func_08027b68`/`func_08027b88`/`func_08027b9c`/`func_08027c00`;
`func_08024d18` llama a `func_08024dc0`/`func_08027a48`) -- el
sobre-costo real está todavía un nivel (o más) más abajo. Nótese que
`func_08027b88` es la MISMA función usada como checkpoint ancla en la
bisección original del crt0 (2026-10-22/23) -- se re-confirma que se
llama múltiples veces durante el arranque, no solo en ese punto
temprano.

**No se siguió bisectando más esta sesión** (CLAUDE.md principio 3:
tareas chicas) -- la hipótesis más probable que queda en pie es una
imprecisión del modelo de costo por instrucción (`estimate_cycles()`
en `tools/lifter/codegen.py`) para el tipo de código que vive en esta
rama (probablemente procesamiento de tablas/texto, dado el contexto de
EA+Maxis), no un wait-state de memoria faltante. Próximo paso real,
bien acotado: repetir el mismo patrón de bisección (probe de
"todas las ejecuciones" + checkpoints en los 5 sub-trampolines) un
nivel más abajo.

Herramientas nuevas reutilizables: `tools/trace/gap_bisect_probe.lua`
(barrido amplio de candidatos, primera ejecución de cada uno),
`tools/trace/gap_bisect2_probe.lua`/`gap_bisect3_probe.lua` (mismo
patrón, lista acotada), `tools/trace/gap_bisect4_probe.lua` (loguea
TODAS las ejecuciones de una lista chica de direcciones, necesario
cuando la misma función se llama desde múltiples puntos del arranque
y hay que aislar una invocación específica).

136/136 tests, 0 regresiones -- instrumentación de diagnóstico
revertida, solo quedan las herramientas de `tools/trace/` nuevas.

## 2026-10-24 (continuación "sigue nomás") -- Descartada la hipótesis de divergencia de datos/iteraciones dentro de `func_080278e4`; el sobre-costo es calibración genérica de instrucción, no un bug de lógica

Bajando un nivel más dentro de `func_080278e4` (uno de los dos
culpables del swing de ~165000 ciclos, entrada anterior): el cuerpo
real de la función tiene un loop genuino (`L_0802790e`, recorre una
tabla de hasta N entradas de 16 bytes, llamando a `func_08027b68` por
cada una -- probablemente una búsqueda de "slot libre/entrada que
coincide", mismo estilo que el asignador de voces ya conocido).

**Hipótesis probada: ¿la invocación específica de este checkpoint
itera MÁS veces en nuestro modelo que en hardware real (divergencia de
datos, no solo de timing)?** Medido con gdb, contando hits reales del
label `L_0802790e` (`generated/func_080278e4.c:180`) acotados
exactamente a ESTA invocación (reseteando el contador en la entrada de
`func_0802ead8`, su único llamador en todo el arranque): **1 sola
iteración.** Se descarta la hipótesis más seria (que habría indicado un
bug real de lógica/estado divergente, no solo de calibración) --
el loop apenas entra y sale casi de inmediato en este punto
específico.

**Conclusión de esta ronda de bisección:** el sobre-costo de
`func_080278e4`/`func_08024d18` (~49000/~53000 ciclos) no viene de un
missing wait-state de hardware (descartado ayer, VRAM/paleta/OAM/IO)
ni de una divergencia de datos/iteraciones (descartado hoy) -- lo que
queda en pie es imprecisión genérica del modelo de costo por
instrucción (`estimate_cycles()` en `tools/lifter/codegen.py`) para el
tipo de instrucciones que dominan este código (muchas comparaciones
con cálculo de flags de acarreo/overflow vía `pcode_carry32`/
`pcode_scarry32`/`pcode_sborrow32`, visible en el cuerpo de
`func_080278e4.c`). Auditar esto a fondo (comparar el costo estimado
de cada tipo de instrucción contra GBATEK instrucción por instrucción,
no solo "¿qué región de memoria toca?") es un tipo de trabajo distinto
y más largo que el resto de esta sesión -- queda como el próximo paso
real, bien delimitado, para una sesión de calibración dedicada.

**No bloqueante para nada actual:** `test_boot` completa el arranque
limpio, `sims_play.exe` sostiene sesiones interactivas reales, y
ningún checkpoint de la batería de 15 (2026-10-23) mostró una
divergencia explosiva. Esto es afinamiento fino de calibración, no
una corrección de un bug que rompa el juego.

136/136 tests, 0 regresiones -- solo investigación/medición esta
entrada, sin cambios de código productivo.

## 2026-10-24 (investigado prior art, PROBADO y REVERTIDO) -- Modelo real de ciclos N/S + implicaciones de gbarecomp: arquitectónicamente correcto, pero invalida la calibración empírica ya hecha; no se mergea hoy

A pedido explícito del usuario ("investigaste bien otros repos de
recomp de GBA donde podamos acortar camino"), se investigó el
ecosistema real de recomps de GBA vía WebSearch/WebFetch: `gbarecomp`
(github.com/mstan/gbarecomp), el motor detrás de `MinishCapRecomp`
(ya citado en las Referencias de este mismo `CLAUDE.md`) y
`lttp-recompiled`. Hallazgo clave: `gbarecomp` modela el bus de ROM
con **ciclos N (primer acceso) vs S (acceso secuencial, vía el
prefetch buffer del GamePak)** -- exactamente la distinción que
nuestro propio código ya documentaba como simplificación deliberada
("se asume siempre N-cycle... no vale la pena distinguir N real vs S
real", `src/runtime/cycle_hook.h`).

**Implementado un prototipo completo:** rastreador global de
secuencialidad del bus de ROM (`g_rom_bus_expected_next`, compartido
entre fetch de instrucción y acceso a dato, igual que el hardware
real comparte un solo bus), tabla real de ciclos S de WAITCNT (bit4,
GBATEK), y un acceso de 32 bits modelado como dos mitades de 16 bits
reales (la segunda siempre secuencial a la primera). `codegen.py`
actualizado para pasar `(dirección, tamaño)` reales a cada fetch.
Relifteadas las 459 funciones, rebuild limpio, **136/136 tests
pasando** (los tests de función individual no dependen del conteo de
ciclos).

**Resultado al re-medir el checkpoint de IME=1 (`func_0801f8a8`,
el ancla de calibración de toda esta sesión): frame 21, 6024866
ciclos -- literalmente el número roto de ANTES del fix de EEPROM de
ayer.** Hasta el checkpoint más temprano y mejor calibrado
(`func_08027b88`, que venía con solo ~1.08% de brecha) empeoró a
~5.3%. El modelo se volvió sustancialmente MÁS RÁPIDO de lo que
debería.

**Diagnóstico (contadores temporales de secuencial/no-secuencial,
revertidos después): ~50.7% de los accesos resultan secuenciales en
el tramo temprano del arranque -- NO es un bug de la lógica de
rastreo.** Es el loop de copia de `.data` del crt0 (`func_08000288`)
interleaving fetch de instrucción y lectura de datos del MISMO bus de
ROM, rompiendo la secuencialidad genuinamente -- comportamiento
realista, nunca antes modelado (antes, cada acceso se cobraba de
forma completamente aislada, sin relación con el anterior).

**La causa real de la regresión no es un bug del modelo nuevo -- es
que TODA la calibración empírica de esta sesión (el costo de escritura
de EEPROM de 108368 ciclos, el fix de wait-states de ROM-como-dato del
`.data`, etc.) se ajustó, instrucción por instrucción, contra el
modelo VIEJO sesgado (siempre N, el caso más lento).** Esos números
siguen siendo reales (vienen de GBATEK), pero el PESO RELATIVO de todo
lo demás en el presupuesto de ciclos total cambia al corregir el sesgo
de raíz -- lo que antes compensaba el sesgo (sin saberlo) ahora
sobre-compensa. Arreglar esto bien requeriría re-calibrar TODO desde
cero contra el modelo correcto, no es un ajuste puntual.

**Revertido explícitamente (no se deja a medio camino):**
`src/runtime/cycle_hook.h`/`.c` y `tools/lifter/codegen.py` vueltos a
su estado commiteado, 459 funciones relifteadas de vuelta,
rebuild limpio, **verificado que el checkpoint de IME vuelve
exactamente a frame=30/cycles=8448195 (el estado conocido-bueno de
ayer).** La implementación completa (incluyendo los contadores de
diagnóstico) queda guardada en
`docs/experiments/ns_s_cycle_model_2026-10-24.diff` como punto de
partida para una sesión FUTURA dedicada exclusivamente a
re-calibración completa -- no es trabajo perdido, es la base real para
la próxima vez que se aborde esto en serio, con el tiempo que
corresponde (no al final de una sesión ya larga).

136/136 tests, 0 regresiones -- el repo queda exactamente como estaba
antes de este experimento.

## 2026-10-24 (retomada la recalibración completa, localizado con precisión -- REVERTIDO de nuevo, trabajo de instrucción-por-instrucción pendiente) -- func_0804c9bc: un escaneo REAL de 1024 unidades de EEPROM, costado ~2x de menos por instrucción

El usuario reportó, probando con teclado físico real, que el crash
en inglés (el camino default) pasa **siempre**, no de forma
intermitente -- corrige una conclusión anterior de esta sesión basada
en pruebas sintéticas de teclado (SendKeys) con muestreo insuficiente
(2/5 en una muestra rápida). Confirmado también reproduciendo
directamente con `sims_play.exe` real (2 de 5 corridas crashearon
igual, consistente con un margen de calibración fino que el timing no
determinista de `sims_play` a veces cruza y a veces no -- pero el
usuario, con timing real de teclado físico, lo cruza consistentemente).
Dado que esto confirma que el problema es el caso NORMAL de juego, no
un edge case, se retomó la recalibración completa (prototipo guardado
ayer en `docs/experiments/ns_s_cycle_model_2026-10-24.diff`).

**Localizado con precisión milimétrica, usando el mismo método de
bisección de siempre pero un nivel más profundo:** con el modelo N/S
reaplicado, el checkpoint de IME=1 volvió a frame 21 (el número roto).
Bisectando el tramo `func_08037c0c`→`func_08027d54` (la cadena ya
conocida de sesiones anteriores: `func_08037c0c`→`func_08037b90`→
`func_08037e9c`→`func_08037fec`→`func_0804c9bc`), se encontró que
`func_0804c9bc` se llama **1044 veces** en un loop ajustado, con costo
muy uniforme en nuestro modelo (~1929 ciclos/llamada).

**Decodificado con `DecompileOne.java`: `func_0804c9bc` ES el
manejador real del protocolo EEPROM (toca `0x0D000000`, el puerto de
EEPROM, vía `func_0804c93c` -- la misma función que una investigación
de 2026-10-22 descartó erróneamente como "busy-wait que nunca se
toma").** Tiene un guard real `if (param_1 < bound) { ...cuerpo
caro... }`. Verificado con gdb (con la desreferencia de puntero
CORRECTA -- un primer intento manual se equivocó, sacando una
conclusión falsa de "bound=0, nunca se toma"): `bound=1024`, que
**coincide exacto con `EEPROM_STORAGE_SIZE/8` (8 KB / 8 bytes = 1024
unidades)**. Confirmado con un breakpoint directo en la rama cara: se
entra exactamente 1044 veces (consistente, la pequeña diferencia
sobre 1024 es de otras llamadas con distinto contexto). **Esto NO es
un bug de lógica -- es un escaneo REAL y legítimo de la EEPROM
COMPLETA, unidad por unidad, al arrancar, que correría igual en
hardware real.**

**La causa real de la regresión del N/S, entonces, es cuantitativa,
no lógica:** usando el total real YA medido hoy con el método de
siempre (BizHawk, SaveRAM limpio) para el tramo completo
`func_08037c0c`→`func_08027d54` (6.586.808 ciclos reales) menos el
costo YA verificado de los 22 commits reales de escritura de EEPROM
(22×108368=2.384.096, el costo explícito que SÍ sigue siendo
correcto), el costo real de "todo lo demás" (dominado por las 1024
iteraciones del escaneo) es **4.202.712 ciclos ≈ 4104 ciclos/iteración
real** -- casi exactamente **el DOBLE** de lo que nuestro modelo N/S
cobra actualmente (~1929/iteración). Esto es la MISMA imprecisión
genérica de `estimate_cycles()` ya identificada ayer para
`func_080278e4` (código denso en cálculos de flags carry/overflow vía
`pcode_carry32`/`pcode_scarry32`), ahora amplificada ×1024 por la
repetición del loop -- no un wait-state faltante, no una divergencia
de datos/iteraciones (ambas hipótesis ya descartadas), sino el
MODELO DE COSTO POR INSTRUCCIÓN subestimando sistemáticamente este
tipo de código, con una magnitud ahora medida con precisión (~2x).

**Revertido de nuevo, explícitamente, antes de terminar la sesión:**
con el N/S aplicado pero esta imprecisión de ~2x sin corregir, el
boot con input por defecto (`to_main_menu.csv`) pasó de "crashear
intermitentemente" (el estado commiteado de ayer) a **crashear
SIEMPRE, de forma determinista** -- peor que el estado anterior.
Verificado tras revertir: `BOOT_FRAME_LIMIT=900` completa limpio de
nuevo, 136/136 tests.

**Próximo paso real, ahora precisamente acotado para la próxima
sesión:** auditar `estimate_cycles()` (`tools/lifter/codegen.py`)
instrucción por instrucción contra GBATEK, específicamente para
patrones con cálculo de flags carry/overflow (ADD/SUB/CMP con
actualización de CY/OV, el patrón dominante en `func_0804c9bc` y
`func_080278e4`) -- buscando dónde el costo genérico actual
(`CYCLE_BASE`+loads/stores/mult) subestima por ~2x este tipo
específico de instrucción. Es trabajo de auditoría meticulosa,
instrucción por instrucción, genuinamente distinto (más lento, más
detallado) que la bisección por checkpoints ya practicada toda esta
sesión -- no se fuerza a continuar a esta hora.

136/136 tests, 0 regresiones -- el repo queda exactamente como antes
de retomar el experimento hoy.

## 2026-10-24 (nuevo hallazgo, SIN resolver) -- cuelgue real (loop infinito confirmado) en el camino de Español, distinto del gap de calibración, dentro de la cadena del mixer de audio

El usuario reportó un comportamiento nuevo: con el fix de ARM/THUMB
de hoy aplicado, el camino de Español ya NO llega hasta Maxis (como
antes del fix, donde terminaba en el crash de "voz 8") -- ahora se
queda pegado ANTES, en las letras verdes de "Electronic Arts" (el
primer tramo de la secuencia real: idioma → letras verdes → símbolo
EA → Maxis).

**Confirmado con rigor que es un cuelgue real, no solo lentitud del
build Debug:** se probó primero la hipótesis "es lento sin optimizar"
-- se armó un build Release (`cmake -S . -B build_release -G Ninja
-DCMAKE_BUILD_TYPE=Release`) y se corrió el mismo escenario
(`to_espanol.csv`). **Resultado: Release llega EXACTAMENTE al mismo
punto (`VBlankIntrWait #103`) que Debug, tanto a los 10s como a los
60s de corrida real** -- descarta por completo la hipótesis de
velocidad (Release debería ser ordenes de magnitud más rápido si
fuera solo falta de optimización). Confirmado además de forma directa:
el archivo de log de otra corrida independiente no creció NI UNA
LÍNEA en 20 segundos reales mientras el proceso seguía consumiendo
CPU activamente (verificado con gdb, el PC se mueve entre llamadas
reales, no está literalmente parado en una instrucción).

**Backtrace real (gdb, dos capturas separadas en el tiempo,
confirmando que el PC avanza DENTRO del mismo ciclo sin completar
nunca el VBlank):** `func_03001080` (secuenciador) → `func_03000c48`
(mixer) → `func_03000afc` (el retrigger de DMA1/DMA2 ya verificado
como correcto en Fase 1/3) → dentro de `scheduler_wait_vblank()` →
`func_03001ba0` (`_user_irq_handler`) → `func_0801f680` (handler de
VBlank) → ... → `main()`. El VBlank nunca llega a completarse (la
línea 160 nunca se alcanza) -- el mixer/secuenciador se re-invoca una
y otra vez dentro del mismo avance de scanline sin que el contador de
frames naturales avance.

**NO investigado más a fondo esta sesión** (ya es de madrugada,
sesión muy larga) -- es un bug REAL y nuevo, distinto del gap de
calibración de instrucciones ya documentado arriba (ese afecta
TIMING/velocidad relativa; este es un cuelgue absoluto, cero
progreso). Candidato de investigación para la próxima sesión: mismo
método de siempre (gdb + breakpoints en la cadena
`03001080`/`03000c48`/`03000afc`, contar iteraciones, encontrar la
condición de salida que nunca se cumple) -- mismo patrón ya resuelto
antes para `FUN_0801f970` (Fase 5, 2026-10-21) y para la causa raíz
original de "voz 8".

No se tocó código esta entrada -- solo investigación/diagnóstico.

## 2026-10-24 (CORRECCIÓN de la entrada anterior) -- NO es un cuelgue infinito, es un acantilado de rendimiento real: avanza en ráfagas separadas por pausas largas, consistente con otro loop grande (como el de EEPROM) interpretado muy lento

La entrada anterior ("cuelgue real... loop infinito confirmado") se
basó en una ventana de observación de solo 20 segundos reales (sin
crecimiento del log). Repitiendo la medición con una ventana más
larga (90 segundos, sin gdb) se encontró el patrón real: **a los 30s
Y a los 60s estaba parado exactamente en el mismo punto
(`VBlankIntrWait #80`), pero entre los 60s y los 90s saltó de golpe
hasta `#103`** -- SÍ progresa, en ráfagas, separadas por pausas muy
largas (30-60+ segundos cada una). No es un loop infinito real.

**Esto es consistente con el MISMO tipo de hallazgo que la entrada
de calibración de hoy** (`func_0804c9bc`, el escaneo de 1024 unidades
de EEPROM): probablemente hay OTRO loop legítimo y grande en el
camino de renderizado de las letras verdes de EA (quizás
caracter-por-caracter a un tilemap, el mismo patrón ya documentado
para otras pantallas de texto en sesiones anteriores), cuyo costo en
ciclos SIMULADOS es razonable pero que nuestro intérprete -- sin
optimizar, con overhead real por cada instrucción GBA interpretada --
tarda decenas de segundos REALES en procesar. Esto NO es un bug de
lógica (ninguna condición de salida rota) -- es un problema de
RENDIMIENTO del intérprete para loops con una cantidad de iteraciones
grande, que ya se perfila como un patrón recurrente en esta ROM (EA
intro, EEPROM scan, posiblemente más pantallas de carga).

**Corregido explícitamente en vez de dejar la conclusión anterior
sin corregir** (CLAUDE.md: corregir conclusiones propias cuando se
encuentran erróneas, mismo criterio ya aplicado antes esta sesión
para el caso de "los 9 frames"). No se investigó más a fondo qué
loop específico es el responsable (de madrugada, sesión ya
extremadamente larga) -- próximo paso real: el mismo método de hoy
(bisección con gdb + conteo de iteraciones) aplicado al tramo
específico entre `VBlankIntrWait #80` y `#103`, para identificar el
loop responsable y, si corresponde, sumar su costo real a la lista de
"loops grandes conocidos" junto al de EEPROM.

No se tocó código esta entrada -- solo corrección de diagnóstico.

## 2026-10-24 (SEGUNDA corrección) -- el "acantilado de rendimiento" probablemente era ruido de medición de reloj de pared (sistema con carga), no una propiedad real de la simulación

Continuando la investigación del "cuelgue"/"acantilado" (entradas
anteriores): se repitió la reproducción (`test_boot` + `to_espanol.csv`)
varias veces más, contando con gdb las llamadas reales a
`func_03000c48`/`func_03001080`/`func_03000afc` durante el tramo
donde antes se vio la pausa larga. **Resultado: solo ~160 llamadas
totales en TODO el tramo hasta `VBlankIntrWait #103`** -- un número
chico, incompatible con "un loop enorme en el mixer/secuenciador"
(la hipótesis de la entrada anterior).

**Más importante: una repetición de la MISMA reproducción, bajo gdb
(que debería ser más lento, nunca más rápido), llegó a
`VBlankIntrWait #103` en solo 35 segundos** -- contra los ~90
segundos (con una pausa de 30-60s) medidos en el intento anterior sin
gdb. Esta variación de 2-3x entre corridas de la MISMA reproducción
determinista es incompatible con una propiedad fija del código
simulado.

**Verificación definitiva: el costo SIMULADO (no de reloj de pared)
por frame, ya impreso en cada línea `VBlankIntrWait` desde el
principio de esta investigación, es NORMAL en todo el tramo #78-103
(~280896 ciclos, el mismo de cualquier frame) -- sin ningún salto.**
Esto descarta con evidencia directa que haya un loop grande
específico de esta pantalla consumiendo ciclos simulados de más. La
variabilidad real observada (30-90s según la corrida, para la MISMA
cantidad exacta de trabajo simulado) apunta a **ruido de medición de
reloj de pared en una máquina con carga variable** (la sesión tuvo
muchas otras aplicaciones corriendo simultáneamente durante toda la
noche -- navegador con video, WhatsApp, launchers de juegos, etc.),
no a una propiedad real y reproducible de la simulación.

**Corrección sobre la corrección:** ni "cuelgue infinito" ni
"acantilado de rendimiento localizado" se sostienen con evidencia
sólida. Lo único confirmado con rigor: el intérprete sin optimizar es
lento en términos absolutos para simular una ROM completa
(confirmado independientemente, múltiples veces, con mediciones
consistentes de "cientos de frames tardan minutos reales") -- pero
NO hay evidencia de un punto específico anómalo en el camino de
Español más allá de eso. Las mediciones de reloj de pared en esta
sesión no son confiables para diagnóstico fino; medir en ciclos
SIMULADOS (ya impresos en cada línea de log) es el método correcto,
y ESE método no muestra ninguna anomalía.

**Lección metodológica para la próxima sesión:** no concluir
"cuelgue" ni "acantilado" a partir de SOLO tiempo de reloj de pared
en una máquina con otras aplicaciones corriendo -- comparar primero
el costo en ciclos SIMULADOS (determinista, ya disponible en los
logs) antes de sacar conclusiones sobre dónde se concentra un
problema real.

No se tocó código esta entrada -- solo corrección de metodología de
diagnóstico. 136/136 tests (sin cambios desde la última corrida).

## 2026-10-24 (RESUELTO -- fix real, verificado contra hardware real y contra el crash en vivo) -- el motor de DMA completaba transferencias disparadas por CPU de forma SINCRONICA; un busy-wait real del juego nunca veia el bit de "ocupado" -- causa real del ~2x de sub-costo en func_0804c9bc y, en la práctica, de la intermitencia del crash de "voz 8"

Continuando la sesión ("segunda corrección" de arriba descartó el
"acantilado" como ruido de medición -- el foco volvió al gap de
calibración de ~2x ya localizado en `func_0804c9bc`, sin resolver
hasta ahora): auditar `estimate_cycles()` instrucción por instrucción
(el plan original) no encontró nada -- los patrones ADD/SUB/CMP-con-
flags en `func_0804c9bc` ya cobran correctamente el costo base de
GBATEK (1S para Data Processing sin shift por registro, confirmado
por WebSearch contra la documentación real de ARM7TDMI). La causa
real estaba en otro lado.

**Hallazgo real:** `func_0804c9bc` llama dos veces a `func_0804c93c`,
que hace un busy-wait real (`L_0804c988`, confirmado leyendo el C
generado: lee CNT_H, prueba el bit de "enable" con AND, repite
mientras siga en 1) esperando que una transferencia de DMA real
(protocolo de EEPROM, lectura+escritura vía `func_0804c93c`)
termine. **Nuestro motor de DMA (`src/runtime/dma.c`,
`run_transfer()`) completaba la transferencia SINCRÓNICAMENTE dentro
de la misma llamada que la dispara** -- el bit de enable se limpiaba
de inmediato, ANTES de que el juego tuviera chance de ejecutar una
sola instrucción más. Un busy-wait real sobre ese bit, por lo tanto,
SIEMPRE salía en la primera vuelta en nuestro modelo. En hardware
real, el DMA es asíncrono: el bit sigue en 1 por el tiempo REAL que
tarda la transferencia (GBATEK "DMA Transfers"), y el busy-wait real
itera varias veces, cada vuelta pagando el costo normal de SUS
PROPIAS instrucciones -- CPU ocupada polleando mientras el DMA
trabaja en paralelo, exactamente lo que nuestro modelo síncrono no
podía representar.

**Fix real, sin inventar ningún número** (`src/runtime/dma.c`/`.h`,
`src/runtime/bus.c`): en vez de cargar el costo de la transferencia
(`generic_cost`/`fifo_special_cost`, YA calculado correctamente con
GBATEK) de una sola vez y limpiar el bit al instante, se DIFIERE
ambas cosas -- se guarda un objetivo (`g_cpu_cycles` en el momento del
disparo + el costo real ya calculado) por canal
(`g_dma_busy_until[4]`), y el bit de enable/IRQ quedan TAL CUAL
(todavía en 1, sin disparar) hasta que una LECTURA real del registro
ocurra con `g_cpu_cycles` ya mas allá de ese objetivo
(`dma_settle_pending_reads()`, llamada desde `read_byte()` en
bus.c -- chequeo barato para el camino común). El propio busy-wait
del juego, con el costo NORMAL de sus propias instrucciones (ya
modelado por `estimate_cycles()`/`cycle_rom_bus_extra()`), es quien
"paga" naturalmente la espera iterando -- mismo mecanismo exacto que
el hardware real, sin ningún factor de corrección adivinado.

**Verificado con el mismo rigor de toda la sesión:**
- `tools/trace/verify_c9bc_probe.lua` (nuevo) midió el costo real de
  `func_0804c9bc` DIRECTAMENTE contra BizHawk (no por resta derivada):
  **~3785 ciclos/llamada real** (promedio de las llamadas #100-#1000,
  dentro del escaneo limpio de EEPROM).
- Nuestro modelo, ANTES del fix: ~1929 ciclos/llamada (el ~2x de
  sub-costo ya documentado). DESPUÉS del fix: **~3746
  ciclos/llamada** -- a menos del 1% del valor real, sin ajustar
  ningún número a mano.
- `tests/runtime/test_dma.c` actualizado para reflejar el
  comportamiento asíncrono correcto (el bit sigue en 1 justo después
  del disparo, se limpia recién con `g_cpu_cycles` suficiente) --
  cambio de comportamiento real, no un parche para esconder nada.
  136/136 tests.
- `BOOT_FRAME_LIMIT=900 BOOT_INPUT_CSV=tools/trace/inputs/to_main_menu.csv`
  sigue completando limpio.
- **La prueba que importa: 8 corridas reales de `sims_play.exe`
  (lanzar, enfocar con `SetForegroundWindow` verificado + click,
  presionar A en inglés) -- 8/8 VIVAS, cero crashes.** Antes del fix
  (misma metodología, mismo día): 2/5 crasheaban.

**No se tocó `estimate_cycles()` -- el plan original (auditar
instrucción por instrucción) resultó innecesario; la causa real era
arquitectónica (DMA síncrono), no de calibración de instrucciones
individuales.** El checkpoint de IME=1 se movió de frame 30
(cycles=8448195, +3.6% sobre lo real) a frame 28 (cycles=7870088,
-3.5%) -- magnitud similar, signo invertido, indicando que queda OTRA
brecha residual menor en sentido contrario, no cerrada hoy -- pero la
métrica que de verdad importa (crash real bajo input real) mejoró
sustancialmente.

Nueva herramienta reutilizable: `tools/trace/verify_c9bc_probe.lua`
(mide costo real por llamada de una función específica contra
BizHawk, directo, sin resta derivada -- patrón a reusar para
verificar futuros fixes de calibración).

136/136 tests, 0 regresiones.

## 2026-10-29 -- CORRECCIÓN del fix de DMA de arriba: el diferido se aplicó a transferencias que en hardware real SÍ son sincrónicas, y el crash real de "voz 8" sobrevive de todas formas a casi cualquier timing de input real

Esta sesión retomó el trabajo exactamente donde quedó: el usuario
probó `sims_play.exe` con teclado físico real y confirmó, dos veces,
que el crash de "voz 8" (`dispatch_call: direccion no resuelta:
0x00000000`) sigue ocurriendo en inglés justo al confirmar el idioma
-- a pesar del fix de DMA de la entrada anterior (commit `74a985c`),
que había reportado "8/8 corridas vivas". Esa contradicción fue el
punto de partida.

**Hallazgo 1 -- bug real en el propio fix de ayer.** Re-medir la
batería de 15 checkpoints (misma metodología de siempre: gdb +
`test_boot` + `to_main_menu.csv`, comparado contra los valores reales
ya establecidos contra BizHawk) encontró una brecha NUEVA, grande
(+561953 ciclos), concentrada exactamente entre `func_080350a4` y
`func_0801f854` -- tramo que NO tocaba la EEPROM para nada. Causa
real: el fix anterior difería la finalización (auto-clear del bit de
enable + IRQ + carga del costo) de **cualquier** transferencia
disparada por CPU en modo inmediato, no solo las del puerto de
EEPROM. `func_080350a4` llama a `func_080350b4` (`ClearGpuMemory`,
limpieza de VRAM por DMA3 con fuente fija) y nunca vuelve a sondear
ese canal -- es un disparo "y olvidar", sin busy-wait. Con el
diferido aplicado también ahí, el costo de esa transferencia (y su
auto-clear/IRQ) quedaba colgado hasta que *algo* releyera por
casualidad ese `CNT_H`, rompiendo el timing en vez de arreglarlo.

**Causa raíz, con respaldo de GBATEK:** el DMA del GBA usa el bus
INTERNO compartido para absolutamente todo excepto un caso: el chip
de guardado EEPROM vive en el bus propio del cartucho (GamePak),
clockeado en serie, bit a bit, a su propio ritmo -- es la única
transferencia donde la CPU de verdad sigue corriendo en paralelo
mientras el DMA trabaja (de ahí que el juego necesite un busy-wait
real sobre el bit, confirmado en `func_0804c93c`). Toda otra
transferencia (VRAM, paleta, OAM, EWRAM/IWRAM genéricas, FIFO de
audio) usa el bus interno, y GBATEK es explícito: "the CPU is paused
during DMA" -- es decir, es sincrónica de verdad, el modelo ORIGINAL
(antes de la entrada de ayer) ya la tenía bien.

**Fix:** acotar el mecanismo de finalización diferida
(`g_dma_busy_until[4]`, `settle_channel()`, `dma_settle_pending_reads()`,
`dma_settle_all_pending()`) exclusivamente a las dos ramas de
`save_is_eeprom_port()` en `run_transfer()` (`src/runtime/dma.c`).
Las ramas de FIFO (A/B) y la genérica vuelven a cargar su costo
(`g_cpu_cycles += cost`) y limpiar el bit de enable/IRQ de inmediato,
en la misma llamada que dispara la transferencia -- exactamente el
comportamiento pre-2026-10-24. Se agregó un flag local `deferred`
(en vez de inferir el caso por `g_dma_busy_until[chan_index] != 0`,
que podía dar falso positivo si un canal reusado todavía tenía un
EEPROM pendiente de otra transferencia) para que el `after_transfer:`
solo tome el camino diferido cuando de verdad se trata del puerto de
EEPROM.

**Verificado:**
- `tests/runtime/test_dma.c` separado en dos escenarios reales: Parte
  1 (EWRAM→EWRAM genérico) ahora espera auto-clear/IRQ INMEDIATO;
  Parte 1b (nueva) arma un pedido real de lectura de EEPROM (header
  "11", chip de 6 bits, `count`=9, vía DMA al puerto fijo
  `EEPROM_PORT_BASE`) y confirma que ESE caso sí queda diferido hasta
  que avance `g_cpu_cycles`. 136/136 tests.
- Batería de 15 checkpoints repetida: los primeros 8 (`08025c0c`
  hasta `08037c0c`, todos antes de cualquier acceso a EEPROM) vuelven
  a calzar EXACTO con los valores ya establecidos antes de CUALQUIER
  fix de DMA (ej. `0801f854`: 677973 ciclos/frame 2, idéntico al
  valor pre-regresión) -- la brecha de +561953 cerró por completo.
  Los checkpoints posteriores al savescan de EEPROM retienen el
  comportamiento ya verificado del fix original (código de esas
  ramas sin cambios).
- `dma_settle_all_pending()` (la red de seguridad por scanline
  agregada hoy mismo, llamada desde `advance_one_line()` en
  `src/runtime/scheduler.c`) se deja en el código: ya no es
  estrictamente necesaria para el caso genérico (que ahora es
  sincrónico de nuevo), pero sigue siendo una red de seguridad legítima
  para el caso EEPROM si algún día un pedido real quedara sin
  sondear -- no hace daño, barata (chequeo de 4 enteros por línea).

**Hallazgo 2 -- el fix de DMA (ninguna de las dos rondas) resuelve el
crash real.** Se generó un barrido de CSVs de input
(`tools/trace/inputs/sweep/a_at_{40,60,80,100,130,160,200,250,300}.csv`,
cada uno presiona A en un frame distinto) y se corrió contra
`test_boot` (`BOOT_FRAME_LIMIT=900`) con el fix ya corregido. **Solo
`a_at_40.csv` llega a los 900 frames sin abortar -- los otros 8
(60/80/100/130/160/200/250/300) crashean con el mismo
`dispatch_call: direccion no resuelta: 0x00000000` de siempre,** el
mismo resultado exacto que ANTES de cualquier fix de DMA esta sesión.
Esto confirma lo que el usuario ya había reportado con teclado físico
real: el crash de "voz 8" es extremadamente sensible al frame exacto
en que se confirma el idioma, y el único valor que lo evita es el que
ya estaba grabado por casualidad en `to_main_menu.csv` (40) -- no hay
margen real alrededor de ese valor.

**Conclusión:** el fix de DMA es real, queda, y corrige una
calibración genuina (el costo real de un busy-wait de EEPROM,
verificado <1% contra BizHawk) -- pero la entrada anterior (ayer)
sobre-afirmó su alcance al reportar "8/8 corridas vivas" como
evidencia de resolución: esa medición usó automatización de teclado
(`SendInput`) contra la ventana de `sims_play.exe`, que ya se había
demostrado antes esta sesión como no confiable para confirmar que el
juego realmente avanzó (ver hallazgo anterior de la "falsa
positiva"). La causa real del crash de "voz 8" bajo timing real de
juego sigue sin encontrarse -- es un problema de calibración de
ciclos más amplio (probablemente en la lógica del mixer/secuenciador
de audio, o en algún otro subsistema cuyo estado en el frame exacto
de la decisión de voz difiere de hardware real), no específico de
DMA. Próximo paso real: retomar la bisección por checkpoints, esta
vez enfocada en el tramo específico donde el mixer decide la voz 8
(ya identificado en sesiones anteriores: `func_03000c48` →
`func_03001080` → `dispatch_call`), comparando contra BizHawk en ESE
punto preciso para los distintos frames del barrido.

## 2026-10-29 (continuación) — Bisección retomada con el decompilador de Ghidra (no leyendo p-code a mano): mecanismo de "voz 8" re-confirmado con el código ACTUAL (no son conclusiones viejas obsoletas), y localizado un eslabón nuevo, concreto, nunca documentado antes -- de dónde viene exactamente el `r12` que termina leyendo NULL

Dado el volumen de investigación histórica ya acumulada sobre "voz 8"
(más de 15 entradas previas en este archivo), antes de seguir
agregando teoría se decidió re-verificar el mecanismo completo contra
el código ACTUAL (post todos los fixes de esta sesión), usando
`tools/analysis/ghidra_scripts/DecompileOne.java` (ya establecido
2026-10-23 como mucho más rápido que leer C lifteado línea por línea)
en vez de confiar en conclusiones de sesiones anteriores que podrían
estar obsoletas.

**Backtrace fresco, confirmado con gdb sobre el build actual
(`a_at_60.csv`, uno de los 8 frames que crashea):** idéntico al
documentado en sesiones anteriores, carácter por carácter --
`dispatch_call(0)` ← `func_03001c1c` ← `dispatch_call` ←
`func_030004da` ← `func_030009b0` ← `dispatch_call` ←
`func_03000c48` (mixer) ← `func_03001080` (secuenciador) ←
`dispatch_call` ← `func_0804c874`. **Esto confirma que el mecanismo
ya documentado sigue vigente tal cual, sin cambios de ninguno de los
fixes de DMA de esta sesión** -- la bisección puede construirse sobre
lo ya sabido con confianza.

**Hallazgo 1 (nuevo, concreto): se encontró QUIÉN escribe el byte de
modo global que fuerza "voz 8", y CUÁNDO.** La entrada original
(2026-10-21) ya había decodificado que `func_03000094` (el alocador
de canales) fuerza `bVar2=8` cuando `*pbVar8==2`, donde `pbVar8` es
un PUNTERO guardado en IWRAM `0x030002e0` (inicializado por el copy
real de `.data` de crt0 a `0x03000092`, confirmado leyendo los bytes
reales de la ROM: `FUN_080000ec` llama a `FUN_08000288` dos veces con
src/dst/dst_end tomados de la literal pool en `0x8000114-0x800012c`
-- copia real ROM→IWRAM de 5552 bytes y ROM→EWRAM de 10232 bytes,
igual a lo ya documentado). **El byte en `0x03000092` arranca en 0 en
la ROM** (confirmado leyendo el byte crudo) -- nunca es 2 al bootear.
Puesto un watchpoint de hardware real sobre `g_iwram[0x92]`
(`tools/trace`, ninguna herramienta nueva, solo gdb directo): **se
escribe exactamente UNA vez por toda la corrida, a 2, desde
`func_080498e0` (llamada con el literal `2`) ← `func_08041258` ←
`func_08041244` ← `func_08025c0c` (main)** -- un árbol de llamadas
DIRECTAS (no por `dispatch_call`), sin ninguna condición intermedia
(decompilado con Ghidra: `func_08041244` escribe un byte fijo y llama
incondicionalmente a `func_08041258`, que a su vez llama
incondicionalmente a `FUN_080498e0(2)` entre otras 5 llamadas). Esto
es consistente con ser el disparador real de "reproducir un efecto de
sonido" (el modo "2" = reproductor de SFX, as opuesto a BGM) -- cada
vez que el juego reproduce CUALQUIER sonido de interfaz, pasa por
acá.

**Dato crítico del barrido:** para `a_at_40.csv` (el único que
sobrevive), **esta escritura NUNCA ocurre en 900 frames simulados**
-- `func_0802401c` sí se ejecuta 426 veces (consistente con las
~427 veces ya documentadas en sesiones anteriores, probablemente el
procesador de eventos de la música de fondo), pero ninguna de esas
426 veces llega a disparar un SFX nuevo. Para `a_at_60.csv` (crashea),
la escritura ocurre en la séptima llamada a `func_0802401c`
(`g_cpu_cycles=8423332`), y el crash final llega poco después
(`g_cpu_cycles=17329278`). Esto reencuadra la pregunta: no es "por
qué el asignador de canales no encuentra un canal libre" (la
hipótesis de hace varias sesiones) -- es "voz 8 es el canal FIJO Y
CORRECTO para cualquier SFX, por diseño real del motor" (confirmado:
`bVar2=8` quedó como un valor literal hardcodeado desde la Fase 1 de
esta investigación), y el verdadero misterio es por qué ESE camino,
que el juego real debe ejecutar constantemente sin problema (cada
clic de menú reproduce un SFX), termina en NULL en nuestro modelo.

**Hallazgo 2 (nuevo, el más concreto de esta entrada): el índice real
de la tabla de 16 "tipos de onda" del mixer NO es solo `voz=8` --
es `canal[0x20] + canal[0x21]` (decompilado con Ghidra,
`func_03000c48` línea ~94: `pcVar10 = *(code**)(iVar9 +
(bVar2+bVar3)*4)`, donde `bVar3=canal[0x20]` es el campo que
`func_03000094` fuerza a 8, y `bVar2=canal[0x21]` es un campo
DISTINTO, relacionado con prioridad/pan, calculado en la misma
función de varias formas según otro flag global (`*pcRam030002e4`).
Esta suma cayendo exactamente en el slot 8 (confirmado: el handler
real ejecutado es `func_030009b0`, ya documentado como "el handler de
la voz 8") implica `canal[0x21]=0` en este caso puntual -- consistente,
no contradictorio con lo anterior.**

**Hallazgo 3 (el más importante, nunca documentado antes con esta
precisión): el `r12` que termina usándose como índice NULL en
`_user_irq_handler` NO viene de `canal[+0x14]` como una entrada MUY
vieja de esta investigación (2026-10-21) había concluido -- viene de
un cálculo completamente DISTINTO y aparentemente NO RELACIONADO,
hecho más arriba en la MISMA llamada al mixer.** Rastreado en el C
lifteado real (no en pseudo-C, para tener la correspondencia exacta
de registros): `cpu->r12 = cpu->r2 & ~3` (`func_03000c48.c:854`),
donde `r2 = mem_read32(r11 - 0x2c)` (`.c:804`, `r11` es el puntero
real al struct del canal que se está procesando, confirmado como
`r12_inicial - 4` al principio de la función). Ningún otro código
entre esa línea y el salto final (`mov lr,pc; bx r6` real, confirmado
en `.c:955-958`, `cpu->lr=0x3000ddc+4; dispatch_call(cpu, cpu->r6 &
~1)`) vuelve a escribir `r12` -- por lo tanto el valor con el que
`_user_irq_handler` indexa su tabla de 13 sub-handlers es,
literalmente, "lo que quedó en `r12` de un cálculo de posición/stack
anterior en el procesamiento de ESTE canal", no un campo con
semántica de "índice de tabla". **Esto es consistente con la
conclusión original de hace varias sesiones ("es un truco real y
deliberado del motor: reusar la cola de `_user_irq_handler` para un
cálculo no relacionado con IRQs") pero la reemplaza en el detalle
exacto: el campo "correcto" que el juego real espera encontrar ahí
(seguramente un valor acotado, bajo, que cae dentro de las 13
entradas de la tabla) depende de la aritmética de reproducción de
ESTE canal particular en ESTE instante -- no de un campo fijo del
struct.**

**Conclusión de esta entrada: no se encontró (todavía) el bug exacto
-- se encontró con precisión DÓNDE mirar.** El valor real de `r2` en
`r11-0x2c` en el momento del crash depende de la posición de
reproducción acumulada del canal de SFX en este tick específico del
mixer -- exactamente el tipo de estado que SÍ es sensible a timing
(cuántas veces se llamó al mixer para este canal desde que se
disparó el SFX). Seguir desde aquí requiere decodificar el resto de
`func_03000c48` (1048 bytes, ya identificada como grande) con
suficiente precisión para calcular a mano qué valor DEBERÍA tener
`r2` en este punto, o cross-referenciar el motor Sappy/M4A real
(pokeemerald, ya listado en CLAUDE.md como referencia) para entender
qué representa fisicamente ese campo -- ninguno de los dos se hizo
todavía esta entrada, dejado como siguiente paso explícito.

**136/136 tests, 0 regresiones -- ningún cambio de código esta
entrada, solo investigación con una herramienta ya existente
(`DecompileOne.java`).** Archivos de decompilación temporales
(`decomp_*.c`) y scripts de gdb de un solo uso, todos borrados al
terminar (nunca se commitea código derivado de la ROM, CLAUDE.md
principio 5).

## 2026-10-29 (continuación, misma sesión) — "Voz 8" NO es una tabla con un slot inválido: el slot 8 es un entry REAL y deliberado del ROM, compartido con el slot 10 -- la causa se reduce a una pregunta concreta y acotada sobre el mixer, pero sigue sin resolverse

Siguiendo el hilo del hallazgo anterior (`pcVar10`/`r6` indexado por
`canal[0x20]+canal[0x21]`), se decidió verificar algo que NINGUNA
entrada anterior (15+) había hecho: leer la tabla real de 16 entradas
directo de los bytes de la ROM, en vez de asumir que el slot 8 era
"inválido" o "basura" por caer en territorio compartido con
`_user_irq_handler`.

**Tabla real leída de la ROM** (la MISMA tabla ya mapeada en Fase 1,
`0x08d6f4a4`, confirmada otra vez por el string RCS `$Id: player.c...`
en la entrada 16): slot 8 = `0x030009b0`, slot 10 = `0x030009b0`
(el MISMO puntero, reusado a propósito), slots 5/6/13/14 = `0x0`
(inválidos, pero NO los que nuestro camino alcanza). **Slot 8 es un
entry real, deliberado, puesto ahí por el compilador/linker
original -- no es basura ni un hueco sin inicializar.** Esto descarta
de raíz la lectura superficial de "voz 8 cae en un slot vacío de la
tabla": el juego real llama a `func_030009b0` cada vez que se retira
(termina de reproducir) un canal de tipo 8 o 10, y esto DEBE pasar
todo el tiempo en software real (cualquier SFX corto, cualquier nota
de canal GB, termina y se retira).

**Re-decompilado `func_030009b0` con Ghidra (el decompilador mismo
da un resultado erróneo/confuso para esta función -- "WARNING:
Unable to read bytes" y basura después del salto, porque Ghidra
interpreta mal un `b` como si fuera `bl` con continuación; YA
confirmado antes, con gdb real, que la función real son 10 bytes,
un solo `b 0x030004da` y nada más).** `FUN_030004da` calcula
`dispatch_call(lr+0xe3c)` -- y como es un `b` (no `bl`), `lr` NUNCA
se actualiza: sigue siendo el valor que el MIXER dejó ahí en su
propio sitio de llamada (`mov lr,pc; bx r6`, una dirección FIJA
dentro del código del propio mixer, la misma en cada ejecución).
**Esto significa que el destino final (`lr+0xe3c = 0x03001c1c`,
dentro de la cola de `_user_irq_handler`) es SIEMPRE el mismo, cada
vez que se retira CUALQUIER canal de tipo 8/10 -- no depende del
canal, ni del timing, ni de nada dinámico.** Esta parte de la cadena
corre igual en hardware real cada vez que se retira un canal de tipo
8/10, sin excepción -- confirma que el juego real SÍ pasa por acá
constantemente sin crashear.

**La pregunta se reduce, con precisión, a UNA sola cosa: qué valor
tiene `r12` en el instante exacto de `bx r6`, porque ESE valor
(heredado sin cambios por `func_030009b0`/`func_030004da`, nunca
tocado por ninguno de los dos) es el que `_user_irq_handler` usa
como índice en su propia tabla de 13 sub-handlers.** Rastreado con
gdb, DIRECTO en el C lifteado (no en pseudo-C, para tener
correspondencia exacta de registros) en la corrida que crashea: la
secuencia real de `r12` en los últimos momentos antes del salto es
`0x40 → 0x8 → 0x10000 → 0x4000 → 0x0 → 0xc4` (el valor final, el
que causa el crash). El último cambio (`0x0 → 0xc4`) ocurre con
`r0=0xc6 r1=0x0 r2=0xc6 r3=0xc6` -- un patrón consistente con una
comparación posición-vs-largo de reproducción (confirmado leyendo el
decompilado completo del mixer: el canal recién asignado como SFX
tiene su posición en `canal[+8]` y su largo total en `canal[+0x28]`,
y cuando la posición alcanza el largo, el mixer llama a `pcVar10`
-- el MISMO puntero de tabla, mismo mecanismo que `r6` -- para
"retirar" el canal).

**Hallazgo nuevo, nunca identificado en 15+ entradas anteriores: hay
DOS sitios de llamada distintos a este mismo puntero de tabla dentro
del mixer, con DISTINTA cantidad de argumentos** (confirmado en el
pseudo-C de Ghidra): uno con 3 argumentos (`(*pcVar10)(pcVar11,iVar9,iVar7)`,
rama `local_34<0` sin desbordar) y otro con 2 argumentos
(`(*pcVar10)(pcVar11,iVar9)`, rama de "posición alcanzó el largo
redondeado a 4"). **Nuestra corrida que crashea llega por el camino
de 2 argumentos** (confirmado: el C lifteado en el sitio de la
llamada real, justo antes del `bx r6`, no muestra ningún registro
extra siendo poblado con un valor "limpio" antes del salto -- `r2`
queda con lo que sea que la aritmética de posición dejó ahí, no con
un parámetro explícito). **Hipótesis fuerte, NO confirmada todavía:**
si hardware real retira este MISMO canal por el camino de 3
argumentos en vez del de 2 (una diferencia de qué condición de
desborde se cumple primero, consistente con la brecha de calibración
residual ya conocida de ~1%), el registro que termina en `r12` podría
quedar con un valor distinto (quizás el propio `iVar7`, un valor
chico y acotado, en vez de la aritmética de posición cruda) --
explicando por qué real jamás crashea acá.

**Cross-referencia externa intentada (motor Sappy/M4A real,
`pokeemerald`, vía WebFetch de `include/gba/m4a_internal.h`):
RESULTADO NO CONCLUYENTE -- el `struct SoundChannel` real de
pokeemerald es de 0x40 bytes, NO de 0x2c como el de esta ROM.** Son
revisiones/compilaciones distintas del mismo motor (ya documentado:
esta ROM usa Sappy compilado con ARM-ADS, pokeemerald con GCC) --
los campos no mapean 1:1 por offset, así que no se puede usar para
inferir offsets exactos de ESTA ROM sin verificación cruzada
adicional. **Dato colateral útil, no descartable:** el repositorio
`pokeemerald-rs` (reimplementación independiente en Rust del mismo
motor) tiene, en su propio issue tracker, bugs reales y reconocidos
en esta MISMA área ("DirectSound voice retirement: a one-shot ending
on the frame boundary remains active for another frame",
"mixer: stop_track leaves retired voices occupying admission slots")
-- consistente con que el retiro de voces DirectSound es un área
genuinamente sutil y sensible a timing en este motor, incluso para
reimplementaciones cuidadosas e independientes. No se tomó como
evidencia de la causa exacta, solo como señal de que la dirección de
investigación (timing de retiro de canal) es plausible.

**Conclusión: NO se encontró el bug exacto todavía, pero se descartó
definitivamente la hipótesis de "slot de tabla vacío/inválido"
(estaba mal desde el principio) y se identificó una hipótesis nueva,
concreta y verificable (los dos sitios de llamada con distinta
cantidad de argumentos) que ninguna sesión anterior había visto.**
Verificarla requiere trazar con BizHawk real, en una retirada
EQUIVALENTE y real de un canal SFX corto, cuál de los dos caminos
toma y qué valor final tiene el registro relevante -- no se hizo
todavía esta entrada (alcance ya grande para una sola sesión, se deja
como siguiente paso explícito en vez de seguir adivinando).

**136/136 tests, 0 regresiones -- ningún cambio de código, solo
investigación.** Mismas herramientas de siempre (`DecompileOne.java`,
gdb); nuevo uso puntual de `WebFetch`/`WebSearch` (sin resultado
concluyente, documentado igual por transparencia). Archivos
temporales borrados al terminar.

## 2026-10-29 (continuación, misma sesión) — Hallazgo más profundo de toda la investigación de "voz 8": el camino reusado de `_user_irq_handler` ESCRIBE un valor basura al registro `IE` real, derivado de aritmética del mixer -- confirmado con 19 muestras reales de BizHawk (registro `r2` SIEMPRE 0x0 en hardware real, 0xc8 en nuestro modelo, en el mismo instante exacto)

Continuando la bisección (a pedido explícito del usuario, "hace todo
nomás"): se decodificó por completo el camino que toma la ejecución
DESPUÉS de `func_030009b0`/`func_030004da` dentro de
`_user_irq_handler` (direcciones `0x03001c1c`→`0x03001c64`→...→
`0x03001cb0`, el punto real de `dispatch_call`) -- nunca decodificado
con este nivel de detalle en ninguna entrada anterior.

**Mecanismo real, confirmado línea por línea en el C lifteado (no en
pseudo-C):**
1. `r1` (heredado SIN CAMBIOS desde el mixer -- el `entry_addr` de
   esta función salta DIRECTO a la etiqueta `L_03001c1c`, saltándose
   por completo el preámbulo real que lee IE/IF frescos desde
   hardware) vale, en esta ejecución, la dirección `0x0300115c` --
   cuyo propio patrón de bits tiene el bit8 (`0x100`) prendido por
   COINCIDENCIA de qué dirección es, no porque sea una bandera real.
   Esto hace que el chequeo `r1 & 0x100` SIEMPRE sea verdadero,
   saltando directo a `L_03001c64` -- confirma, con mucho más detalle
   que la entrada original (2026-10-21), por qué el chequeo de
   "prioridad" se cumple sin ser una interrupción real.
2. En `L_03001c64`: `mem_write16(IO_BASE+2, r0)` -- escribe a
   `REG_IF` (ack real, con el valor `0x100` heredado, NO un bit real
   de interrupción). Luego `r1 = mem_read32(0x3001ce0)` (la máscara
   real `0x20F4`, ya documentada), `r2 = r2 & ~r0` (limpia bit8 de
   `r2`, heredado del mixer, sin efecto real porque ese bit no estaba
   prendido), **`r1 = r1 & r2`**, y **`mem_write16(IO_BASE+0, r1)` --
   escribe directo a `REG_IE`, EL REGISTRO REAL DE HABILITACIÓN DE
   INTERRUPCIONES, con un valor derivado de `r2`, que es pura
   aritmética de posición de reproducción del canal que el mixer
   estaba procesando.**
3. Confirmado con `gdb` que `r2`, en el instante exacto de la
   llamada `mov lr,pc; bx r6` (el sitio real del salto, ROM
   `0x03000ddc`), es la MISMA variable que ya se venía rastreando
   como "posición de reproducción" (`r2=0xc8` en la corrida que
   crashea, línea 886 del `.c` generado: `r2 = r0`, heredado de un
   bloque que ajusta la posición cuando el canal cruza el límite de
   su largo).

**Verificado DIRECTO contra hardware real, sin inventar nada**
(nuevo `tools/trace/mixer_retire_probe.lua`, mismo patrón ya
establecido que `event_selector_probe.lua`: `event.onmemoryexecute`
en la dirección real `0x03000ddc`, con el input real ya validado
`to_main_menu.csv`, SaveRAM limpio): **en las 19 ejecuciones reales
de este camino en 1000 frames reales, `r2` vale EXACTAMENTE `0x0`
las 19 veces** (`R2 = 0x0` en el volcado completo de registros de
BizHawk, sin excepción). En nuestro modelo, para la corrida que
crashea, `r2=0xc8` en el mismo punto exacto. **Esta es la primera vez
en toda la investigación (15+ entradas) que se compara ESTE registro
específico, en ESTE punto específico, directo contra hardware real
con una muestra de este tamaño.**

**Consecuencia directa:** con `r2=0` (hardware real), la escritura a
`REG_IE` en el paso 2 pone `IE=0` (deshabilita interrupciones
momentáneamente, comportamiento normal/esperado dentro de este
camino) y, siguiendo el resto de la función (no rastreado hasta el
final todavía), el índice que se usa para `dispatch_call` queda
chico, dentro de la tabla real de 13 sub-handlers. Con `r2=0xc8`
(nuestro modelo), `REG_IE` queda con un valor corrupto derivado de
esa aritmética, y el r12 heredado (el índice real) termina en
`0xc4`, fuera de la tabla.

**Lo que esto DESCARTA definitivamente** (dos hipótesis de hace
varias sesiones, ya mencionadas como posibles en entradas previas):
no es "el slot de tabla está vacío" (descartado la entrada anterior,
hoy mismo) ni es que el camino sea exclusivo de un canal de SFX
corto -- **el mismo camino (mismo `r6=0x30009b0`) lo atraviesan
MÚLTIPLES canales distintos en hardware real** (confirmado:
direcciones de canal distintas en los 19 hits:
`0x020008b4`/`0x020008e0`/`0x02000938`), consistente con que "voz 8"
(o la suma `canal[0x20]+canal[0x21]`) es un tipo de onda/instrumento
de uso GENERAL, no específico de un SFX de confirmación de idioma --
reencuadra una asunción de varias sesiones atrás (que esto era
"el SFX de confirmar idioma" específicamente) como probablemente
incompleta: el canal que de verdad causa el crash en nuestra corrida
todavía no se aisló con certeza entre los múltiples candidatos que
pasan por el mismo código en la misma ventana de tiempo.

**Lo que queda SIN resolver, documentado con precisión para la
próxima sesión:** la aritmética exacta de las líneas ~700-886 de
`func_03000c48.c` (el bloque de "posición cruzó el límite del largo
del canal, ajustar y seguir" -- variable `r4` como bandera
booleana de desborde vía un patrón `MOVCS`/`MOVCC` sobre el mismo
flag `CY`, ya identificado con precisión) determina el valor final
de `r2`. Por qué ese valor es consistentemente 0 en hardware real y
no en nuestro modelo requiere, o bien decodificar esa aritmética
por completo a mano, o bien instrumentar directamente `canal[+8]`
(posición) y `canal[+0x28]`/`canal[+0xc]` (largo/fin) en BOTH lados
para el MISMO canal identificado con certeza -- no se hizo todavía
(un intento con `gdb` encontró un canal de tipo "resampling/BGM"
de`+3`, no el de SFX esperado, revelando que la correlación exacta
"qué canal → qué corrida de `bx r6`" necesita más cuidado antes de
seguir).

**Herramienta nueva, reutilizable:** `tools/trace/mixer_retire_probe.lua`
(mismo patrón que `event_selector_probe.lua`: vigila una dirección
real con input real, vuelca TODOS los registros con
`emu.getregisters()` en vez de adivinar nombres -- lección aprendida
en el camino: `emu.getregister("R14")` no es un nombre válido para
este core, falla SILENCIOSAMENTE y aborta el script sin avisar,
dejando el log sin la línea final `Fin:` como única señal de que algo
salió mal).

**136/136 tests, 0 regresiones -- ningún cambio de código esta
entrada tampoco, solo investigación.** SaveRAM de BizHawk movido a
`_backup_contaminated/` después de las corridas, siguiendo el
protocolo ya establecido.

## 2026-10-29 (continuación, misma sesión) — CADENA CAUSAL COMPLETA de "voz 8" encontrada de punta a punta: es, después de todo, la brecha de calibración de ciclos residual ya documentada desde hace muchas sesiones -- en el instante exacto del crash, nuestro canal de audio está reproduciendo una MUESTRA DISTINTA a la de hardware real

Continuando (a pedido explícito del usuario, "dale nomás con lo que
sigue"): se aisló con certeza, con un breakpoint condicional
(`g_cpu_cycles > 17300000` → encontró exactamente UNA sola ejecución
real de este camino en toda la corrida que crashea, confirmando que
`canal=0x020008b4` es el canal responsable, sin ambigüedad), y se
decodificó a mano -- VERIFICADO con `gdb` en cada paso, no adivinado
-- la aritmética completa de `func_03000c48.c` líneas ~690-890 para
ESTE canal específico:

1. `local_34` (campo `+0x14` del canal) = `0x10000` (escala de pitch
   = 1.0 en punto fijo 8.8, reproducción a velocidad normal).
2. La condición `posición + 1_tick_completo + 1 < fin` es FALSA
   (quedan 198 bytes, un tick completo necesita 276) -- correcto,
   confirma que el canal está genuinamente cerca de terminar.
3. `local_30 = (fin-posición)*0x4000` dividido por `(local_34>>2)`
   vía el **swi 0x06 real (Div de la BIOS)** -- confirmado con `gdb`
   en el sitio de la llamada: dividendo=`0x318000`, divisor=`0x4000`,
   **resultado=`198`, resto=`0` -- aritméticamente CORRECTO**, nuestra
   implementación de `swi_div()` (`src/runtime/bios.c`) no tiene
   ningún bug aquí.
4. `local_30` se ajusta (+1 porque `local_34!=0`, luego redondeado al
   próximo múltiplo de 4) a `200` -- y como `200 < iVar7(276)`, se
   toma la rama que hace flush de esos 200 bytes vía el puntero de
   tabla reusado (`pcVar10`/`r6`, el mismo mecanismo de "voz 8") SIN
   retirar el canal todavía (break pendiente para después). **`r2`
   en el instante exacto de `bx r6` es `local_30` mismo: `0xc8`=200.**

**Verificado DIRECTO contra hardware real, mismo canal, mismo campo
por campo** (`tools/trace/mixer_retire_probe.lua` extendido para
volcar `canal[+8]`/`canal[+0xc]`/`canal[+0x14]` además de los
registros): el PRIMER hit real (frame 42, el más cercano en tiempo
de juego al escenario que crashea) tiene **el MISMO puntero de fin
exacto que nuestro modelo** (`end=0x08b50164` -- confirma que es
genuinamente LA MISMA muestra de sonido en ambos lados) pero
**`posición=0x08b50166` -- 2 bytes DESPUÉS del fin** (`end-pos=-2`),
no 198 bytes ANTES. **En TODOS los 19 hits reales, `end-pos` cae
siempre en el rango [-3, 0]** -- hardware real SIEMPRE llega a este
código con la posición ya prácticamente en el borde exacto (0 a 3
bytes de diferencia), nunca con un remanente grande como nuestros
198.

**Conclusión real, sin inventar nada:** el canal real y el nuestro
procesan LA MISMA muestra de sonido (mismo puntero de fin,
confirmado), pero en **tick's distintos de su propia reproducción**
-- hardware real ya pasó por el tick donde `remaining<276` bytes
antes de que nuestra simulación llegue ahí, o nuestra simulación
dispara este chequeo un tick ANTES de lo que debería (con 198 bytes
de más margen de los que hardware real jamás ve en este punto). Esto
es, otra vez, la brecha de calibración de ciclos residual **ya
documentada desde 2026-10-23** (~1% después del último fix de
`cycle_mem_access_extra`) -- pero ahora con la cadena causal COMPLETA
trazada por primera vez: esa brecha hace que el mixer, en el momento
exacto en que procesa este canal, calcule un `local_30` grande
(200) en vez del remanente chico (0-3) que tendría en el tick
correcto -- y **ese valor, pasado como argumento legítimo a la
función de la tabla reusada, termina interpretándose como máscara de
bits para `REG_IE`** (ver entrada anterior, misma fecha) -- con
`local_30` chico (0-3), el AND con la máscara real (`0x20F4`) da 0 o
un valor chico sin consecuencia; con `local_30=200=0xC8`, da `0xC0`,
corrompiendo `IE` de verdad y, en última instancia, produciendo el
`r12` fuera de rango que causa el `dispatch_call(0x0)`.

**Esto NO es un bug de traducción, ni del lifter, ni de ninguna
instrucción puntual mal cobrada -- es el mismo tipo de divergencia ya
caracterizado en sesiones anteriores (2026-10-21 a 23): una brecha de
timing acumulada, pequeña en términos relativos (~1%), que en un
punto muy específico y sensible (el tick exacto donde un canal de
audio cruza el final de su muestra) causa una diferencia CUALITATIVA
(qué tan grande es el remanente) en vez de solo cuantitativa.** El
camino real para cerrar esto de raíz es el mismo ya identificado hace
sesiones: seguir cerrando la brecha general de calibración de ciclos
(candidatos ya documentados: modelo N/S real de wait-states de ROM,
revisar `estimate_cycles()` instrucción por instrucción con más
rigor) -- trabajo grande, de varias sesiones, no una bisección
puntual más. **No se tocó ningún archivo de `src/`/`generated/` esta
entrada tampoco.**

136/136 tests, 0 regresiones. SaveRAM de BizHawk limpiado después de
las corridas. `tools/trace/mixer_retire_probe.lua` extendido
(commiteado) con el volcado de campos del canal -- reutilizable para
futuras sesiones que retomen el cierre de la brecha de calibración.

## 2026-10-29 (continuación final, misma sesión) — Re-medida la brecha de calibración (sigue en ~1.07%, sin cambios por los fixes de hoy) y localizado el verdadero mecanismo: la brecha no afecta el RITMO de reproducción de un canal -- afecta a QUÉ SLOT DE CANAL (de 32) se le asigna un SFX nuevo, y eso es lo que hace la diferencia entre crashear y no

A pedido explícito del usuario ("dale, sigue con eso" -- cerrar la
brecha de calibración general): se re-midió el checkpoint ya
establecido (`func_08027b88`, ejecución real) contra BizHawk real,
limpio: **real=688402 (frame 3, idéntico a la medición de
2026-10-23), nuestro modelo=681048 -- brecha=7354 ciclos, ~1.07%,
SIN CAMBIOS por ninguno de los fixes de DMA de hoy** (checkpoint
anterior a cualquier actividad de EEPROM/DMA, consistente con lo ya
confirmado en la batería de 15 checkpoints de esta misma sesión).

**Antes de atacar la brecha general (candidato ya identificado:
modelo N/S real de wait-states de ROM), se verificó una hipótesis
más barata: ¿el RITMO de reproducción del canal 0 (muestras
consumidas por frame) es el que diverge?** Midiendo con `gdb`,
SIN ningún input, el estado de `canal 0x020008b4` en los primeros
70 frames naturales: **el canal está INACTIVO (`+2`=0) en TODOS los
70 frames** -- nunca se activa sin que el jugador apriete nada.
Confirmado además que para `a_at_40.csv` (sobrevive), el canal
TAMPOCO se activa en 900 frames completos -- solo se activa para
`a_at_60.csv` (la corrida que crashea), y lo hace de inmediato,
llegando a "casi terminado" en el MISMO tick en que se activa.

**Esto descarta la hipótesis de "el canal lleva mucho tiempo
reproduciéndose y acumula desvío" -- es un efecto secto de
reproducción, SFX corto que se asigna y termina casi de inmediato.**
El mecanismo real: al apretar A, el asignador de canales
(`func_03000094`) busca un SLOT LIBRE entre los 32 posibles (ver la
entrada de Fase 1/2026-10-21 original, el escaneo `uVar5`) -- CUÁL
slot queda libre en ESE momento exacto depende del estado de TODOS
los otros 31 canales (voces de música de fondo en curso), que SÍ
dependen de cuántos ticks de mixer ya transcurrieron -- y ESO sí es
sensible a la brecha de calibración de ciclos general (determina en
qué frame exacto, relativo al input, el pool de canales llega a tal
o tal estado). **Para `a_at_40`, el SFX se asigna a un slot
DISTINTO de 0 (sin investigar cuál); para `a_at_60`, coincide en el
slot 0 -- que en ESE momento tenía datos de ROM que, combinados con
la aritmética ya documentada (posición/fin/pitch), producen el
remanente grande (200) que corrompe `IE`.**

**Conclusión honesta de esta sesión completa de bisección de "voz
8":** la cadena causal completa (DMA → mode flag → tabla de 16 →
`_user_irq_handler` reusado → corrupción de `IE` → `r12` fuera de
rango) está documentada de punta a punta, con verificación directa
contra hardware real en cada eslabón. **Pero el origen último --
por qué el asignador de canales elige un slot distinto según el
frame exacto de input -- es, una vez más, la brecha de calibración
de ciclos general (~1.07%, estable, re-medida hoy) ya identificada
y perseguida sin éxito en sesiones anteriores (2026-10-21 a 23).**
No hay un bug puntual que corregir en este archivo o esa línea --
cerrarlo de raíz requiere el trabajo YA ESCOPEADO desde hace
sesiones: completar el modelo N/S real de wait-states de ROM
(`docs/experiments/ns_s_cycle_model_2026-10-24.diff`, revertido dos
veces esta sesión por regresiones, PERO esas regresiones eran
contra el bug de DMA que hoy mismo se corrigió -- vale la pena
reintentarlo ahora que esa interacción está resuelta) y/o una
auditoría más estricta de `estimate_cycles()` instrucción por
instrucción contra GBATEK. **Este es, explícitamente, un punto de
corte real para esta sesión** (CLAUDE.md principio 3): el próximo
paso concreto, de alcance ya grande y conocido, es reintentar el
modelo N/S con el fix de DMA de hoy ya aplicado, midiendo el mismo
checkpoint (`func_08027b88`) y el mismo escenario de crash
(`a_at_60.csv`) en cada paso.

136/136 tests, 0 regresiones. Ningún archivo de `src/`/`generated/`
tocado esta entrada -- solo medición + documentación.

136/136 tests, 0 regresiones. No se tocó `estimate_cycles()` ni
ninguna otra calibración de instrucción -- el ámbito de esta entrada
fue exclusivamente corregir el alcance del fix de DMA y documentar
con precisión qué queda realmente resuelto.

## 2026-10-30 — Auditoría instrucción por instrucción de `estimate_cycles()` contra GBATEK (a pedido explícito del usuario): un fix real y verificado (`bl` costaba 3 ciclos, GBATEK dice 4), pero su efecto es demasiado chico para cerrar la brecha -- dos candidatos más descartados con evidencia, no por sospecha

Antes de tocar código, se reconsideró la sugerencia de la entrada
anterior ("reintentar el modelo N/S ahora que el bug de DMA está
corregido") -- y resultó estar MAL orientada: el modelo N/S real
hace que los accesos SECUENCIALES a ROM paguen MENOS ciclos (el caso
barato real), y nuestro modelo ya está POR DEBAJO de hardware real
(681048 contra 688402). Aplicarlo reduciría aún más nuestro costo
total, agrandando la brecha en vez de cerrarla -- la dirección
contraria a lo que hace falta. Se descartó ANTES de implementarlo,
por aritmética, no por prueba y error.

**Candidato 2, descartado con evidencia real:** los wait-states de
VRAM/OAM/paleta (hoy en 0 a propósito). Confirmado que GBATEK no les
asigna ningún wait-state extra más allá del acceso base para el caso
general (CPU accediendo fuera de la ventana de renderizado activo) --
el "+1 ciclo" que a veces se cita es solo para el caso raro de
colisión con la PPU renderizando en el mismo ciclo exacto, un efecto
chico que el proyecto ya decidió (con razón) no modelar. Mantenerlos
en 0 sigue siendo correcto.

**Candidato 3, el que sí dio resultado (chico pero real):**
verificado con `WebSearch` contra GBATEK (no adivinado): Thumb
`B disp` (branch incondicional) = `2S+1N` = 3 ciclos, pero
`BL disp` (llamada con link) = `3S+1N` = **4 ciclos** -- nuestro
modelo (`estimate_cycles()`, `tools/lifter/codegen.py`) cobraba AMBOS
igual (`CYCLE_BASE+CYCLE_BRANCH=3`), porque el chequeo agrupaba todo
opcode de control de flujo (`CBRANCH`/`BRANCH`/`CALL`/`CALLIND`/
`BRANCHIND`/`RETURN`) bajo el mismo costo plano. Confirmado en código
real ya generado (`generated/func_080000ec.c`, la llamada real a
`func_08000288` vía `bl`): el costo emitido era 3, debía ser 4.

**Fix:** nueva constante `CYCLE_CALL_EXTRA=1`, sumada SOLO cuando el
opcode es `CALL` (llamada directa a un target conocido en tiempo de
traducción -- NO a `CALLIND`/`BRANCHIND`, el idiom real `mov lr,pc;
bx rX`, cuyo costo GBATEK real es `BX: 1S+1N=2` -- MENOR que el
`CYCLE_BRANCH` genérico que ya se le cobra, un sobre-cobro YA
EXISTENTE en la dirección CONTRARIA a esta brecha, documentado pero
sin tocar esta sesión para no abrir un segundo frente de calibración
sin medir por separado). Re-lifteado completo: 459/459 funciones
(100%), tabla de dispatch regenerada. **136/136 tests, 0
regresiones.** `tools/trace/inputs/sweep/a_at_40.csv` sigue
sobreviviendo 900 frames, `a_at_60.csv` sigue crasheando igual (sin
cambio de comportamiento observable, esperable dado lo chico del
efecto).

**Medido el impacto real en el checkpoint ya establecido
(`func_08027b88`):** de `681048` a `681069` -- **solo +21 ciclos**
(confirma que `bl` a un target ESTÁTICAMENTE CONOCIDO es poco
frecuente en el tramo de arranque medido; 796 ocurrencias en TODO
`generated/`, la gran mayoría en código de gameplay que corre
después de este checkpoint, no en crt0/`main()` temprano). **La
brecha pasó de 7354 a 7333 ciclos (~1.065%) -- prácticamente sin
cambio.** El fix es real, verificado contra GBATEK, y queda (es
estrictamente más correcto que antes, cero riesgo) -- pero NO es,
ni de lejos, la fuente dominante de la brecha de ~1%.

**Conclusión honesta: tres candidatos bien razonados y verificados
contra GBATEK (N/S de ROM, video wait-states, `bl` vs `b`) agotados
en esta sesión -- dos descartados con evidencia antes de tocar
código, uno implementado con efecto real pero mínimo.** Lo que queda
sin revisar (rama condicional no tomada cobrando el costo de tomada,
ya identificado como sesgo en sentido CONTRARIO; costo fijo de
`swi_div`/`CpuSet` que podría estar ligeramente mal calibrado; multi-
ciclo real de `MUL`/`MLA` con "terminación temprana" dependiente del
VALOR del operando, hoy aproximado con un promedio fijo de 3) son
candidatos cada vez más chicos y cada vez más caros de verificar con
precisión sin arriesgar romper algo ya calibrado. **Este es un punto
de corte honesto:** seguir el mismo método (candidato → verificar
contra GBATEK → medir impacto real) puede seguir dando mejoras
reales como la de hoy, pero cerrar los ~7333 ciclos restantes por
completo, instrucción por instrucción, es trabajo de varias sesiones
más sin garantía de éxito -- consistente con lo que esta MISMA
brecha ya demostró en 2026-10-21/22/23/24 (múltiples intentos,
cerrada de ~2.12x a ~1.08%, nunca del todo a 0).

136/136 tests, 0 regresiones. Commit: "Fase 5: ciclo real de `bl`
(Thumb BL) corregido contra GBATEK -- 4 ciclos, no 3; impacto chico
(+21 de 7354) pero verificado, dos candidatos mas descartados con
evidencia (modelo N/S de ROM, wait-states de video)".

## 2026-10-30 (continuación, misma sesión) — RESUELTO EN GRAN PARTE: cerrado el 87.6% de la brecha de calibración (de ~1.07% a ~0.13%) encontrando un bug real en la interpretación de WAITCNT, verificado con un microbenchmark instrucción-por-instrucción contra hardware real -- metodología nueva inspirada en un proyecto hermano real (gbarecomp), no derivada a ciegas

A pedido explícito del usuario ("porque no revisas en internet, otros
recomp de gba... sigue las mas indicadas"): se clonó
`github.com/mstan/gbarecomp` (el framework real detrás de
`MinishCapRecomp`, ya referenciado en `CLAUDE.md` como prior art, pero
nunca antes LEÍDO a fondo) a un directorio de scratch (solo lectura,
investigación -- nunca se integró ni se commiteó nada de ese código).

**Lectura de `docs/CPU_TIMING.md` y el código real
(`src/gba/gba_waitstates.cpp`, `src/armv4t/runtime_wait_model.h`) de
ese proyecto, cross-validado contra mGBA con 495 mediciones
diferenciales exactas:** confirmó que nuestro modelo de EWRAM y la
estructura general de costos de ROM-como-dato son estructuralmente
sanos (coinciden en los casos verificados). Descartó, con evidencia
dura y ANTES de tocar código, dos candidatos que la entrada anterior
dejó pendientes: (1) el buffer de prefetch del GamePak (mecanismo real
que no modelamos para nada) HARÍA el acceso a ROM secuencial MÁS
BARATO, ensanchando nuestra brecha "por debajo" en vez de cerrarla
-- además, está inactivo durante el crt0 real (WAITCNT arranca en su
default de reset, bit14=0, hasta que `main()` lo reconfigura), así
que ni siquiera aplica a la ventana medida; (2) el "DMA cycle-stealing"
de gbarecomp sigue siendo un GAP ABIERTO en SU PROPIO proyecto (no un
modelo maduro para copiar) -- descartado como fuente de inspiración
por esta sesión.

**El hallazgo real vino de cambiar de método, no de seguir leyendo
documentación:** en vez de perseguir el total acumulado de 681048
ciclos (imposible de localizar con precisión), se construyó un
microbenchmark AISLADO sobre un loop real y simple ya conocido
(`func_08000288`, el loop de copia `.data` de crt0: `ldmia r1!,{r0}` /
`stmia r2!,{r0}` / `sub r3,#4` / `bne`) -- exactamente la técnica que
`docs/CPU_TIMING.md` describe como su propio método de validación
("`timing_rom_tests`: kernels ARM/THUMB chicos... anclas GBATEK
derivadas a mano"). **Medido DIRECTO contra BizHawk** (reusando
`exec_cycles_probe.lua`, `event.onmemoryexecute` en la dirección real
del loop, computando los deltas entre ejecuciones consecutivas =
costo real por iteración, sin resta derivada): **el loop real cuesta
EXACTAMENTE 30 ciclos/vuelta con destino IWRAM y 35 con destino
EWRAM** (miles de muestras, 100% consistentes). Nuestro modelo (antes
del fix de esta entrada) predecía 28/33 -- **un déficit de exactamente
+2, idéntico para ambos destinos** (confirma que el origen NO depende
de la región de destino, señal de que está en la parte COMÚN del
cálculo: la lectura de 32 bits desde ROM, la fuente, igual en ambos
casos).

**Causa raíz real, verificada con `WebFetch` del texto PRIMARIO de
GBATEK (no un resumen parafraseado, que había inducido al error la
primera vez):** la página de `WAITCNT` es explícita en que los
valores `4,3,2,8` de la tabla de "First Access" **SON los
wait-states EXTRA, no el total** -- "the actual access time is 1
clock cycle PLUS the number of waitstates". `cycle_rom_wait_extra()`
(`src/runtime/cycle_hook.h`) resta 1 a esa tabla, asumiendo
(correctamente, verificado con el mismo microbenchmark: el costo de
FETCH de las 4 instrucciones del loop ya calzaba exacto) que
`CYCLE_BASE` ya cuenta ese primer ciclo -- pero
`cycle_mem_access_extra()` **reutilizaba esa MISMA función ya restada
para su propia fórmula de acceso a datos de 32 bits en ROM
(`2*n+1`)**, restando 1 una SEGUNDA vez de forma indebida. La fórmula
`2*n+1` en sí (dos mitades de 16 bits secuenciales del bus real,
aproximado sin distinguir N/S) está bien pensada -- el bug es
puntual: qué valor de `n` recibe.

**Fix:** nueva `cycle_rom_wait_raw()` (devuelve la tabla sin restar),
usada DENTRO de `cycle_mem_access_extra()` para el rango de ROM (en
ambos casos, 8/16 y 32 bits, por consistencia -- el caso de 16 bits no
tiene un microbenchmark real propio todavía, pero un experimento
puntual revirtiéndolo solo a él movió el checkpoint apenas 36 de 911
ciclos, confirmando que no es donde vive la mayor parte de lo que
queda). `cycle_rom_wait_extra()` (el FETCH) queda SIN TOCAR -- ya
verificado correcto por el mismo microbenchmark.

**Verificado en el microbenchmark: el modelo ahora da EXACTO 30/35,
igual que hardware real** (antes: 28/33). **Verificado en el
checkpoint general ya establecido** (`func_08027b88`, ejecución real):
de **681048 (brecha de 7333, -1.065%) a 689313 (brecha de SOLO 911,
+0.132%)** -- real=688402. **Se cerró el 87.6% de la brecha total en
un solo fix, puntual y verificado instrucción por instrucción, no
adivinado.** 136/136 tests, 0 regresiones. `a_at_40.csv` sigue
sobreviviendo 900 frames, `a_at_60.csv` sigue crasheando igual (el
crash de "voz 8" sigue sin resolverse -- la brecha residual de
~0.13%, aunque chica, aparentemente todavía alcanza para desalinear
el tick exacto del canal de audio, igual que ya pasó con el fix de
1.08% de 2026-10-23).

**Lección metodológica reforzada para la próxima sesión:** cuando una
brecha de calibración se resiste a cerrarse persiguiendo el total
acumulado de un checkpoint lejano, la técnica real (confirmada hoy,
tomada de un proyecto hermano maduro) es construir un microbenchmark
AISLADO sobre un loop real, chico, bien entendido -- compara
instrucción por instrucción contra hardware real con una muestra de
miles de repeticiones, no contra un solo checkpoint lejano donde
cientos de funciones distintas contribuyen al mismo número. Repetir
este método (elegir OTRO loop simple y real, por ejemplo uno con
acceso de 16 bits a ROM, o un acceso a OAM/paleta/VRAM, areas todavia
sin microbenchmark propio) es el camino real para seguir cerrando el
0.13% restante, si se retoma.

136/136 tests, 0 regresiones. Ningún archivo ajeno a
`src/runtime/cycle_hook.h` tocado. El clon de `gbarecomp` quedó en el
directorio de scratch de la sesión, nunca integrado al repo.

## 2026-10-30 (continuación, misma sesión) — Dos fixes más, verificados con microbenchmarks reales: doble cobro de wait-state de ROM en el DMA (`dma.c`), y un intento de distinguir N/S en el FETCH que se revierte a propósito tras romper el fix de crt0 ya verificado

A pedido explícito del usuario ("dale, sigue cerrando ese 0.13%
restante"): se re-midió la batería de 15 checkpoints
(`to_main_menu.csv`) contra los valores reales ya documentados
(2026-10-23), encontrando un salto de **+127781 ciclos** en un solo
tramo (entre `0800109c` y `0800d564`, frame 26→27) -- mucho más
grande que el 0.13% general que se venía persiguiendo.

**Hallazgo 1 (verificado, aplicado): doble cobro de wait-state de ROM
en `dma.c`'s `run_transfer()`.** `rom_extra_per_unit` (agregado
2026-10-22, vía `cycle_rom_wait_extra()`) se sumaba APARTE de
`cycle_mem_access_extra(src, ...)` cuando `src` era ROM -- pero esta
última función aprendió a cubrir ROM por sí misma el 2026-10-23, sin
que nadie sacara el término viejo que quedó redundante desde
entonces. Confirmado con las fechas de los propios comentarios del
código (10-22 vs 10-23) contando la historia del bug. Quitado
`rom_extra_per_unit`; `src_extra_per_unit = cycle_mem_access_extra(src, ...)`
directo. **Impacto medido: solo -282 ciclos en el checkpoint general**
(el salto de +127781 NO viene de aquí -- casi ninguna DMA en ese
tramo específico tiene `src` en ROM) -- el fix es real y correcto,
pero no es la fuente del salto grande.

**Investigación del salto de +127781:** aislado con `gdb` (desglose
de `func_0800109c`, que resultó llamar a un asignador de memoria real
-- búsqueda de free-list + `FUN_08027a48`, un `memset` real de 40960
bytes vía `stmia r0!,{r1}` repetido) a dos candidatos de ~205000 y
~216000 ciclos cada uno. **Microbenchmark nuevo sobre el loop de
`FUN_08027a48`** (mismo método que el de crt0, delta real entre
ejecuciones consecutivas vía BizHawk): **real=14 ciclos/iteración;
nuestro modelo (con el fetch SIEMPRE en N, sin distinguir
secuencialidad) predecía 23** -- aplicando el descuento S (GBATEK
"Second/Sequential Access", más barato que N) a las 4 instrucciones
secuenciales del loop (todas menos la cabeza, destino real de un
salto) da 15, a 1 ciclo del real.

**Implementado y luego REVERTIDO a propósito:** se agregó
`g_rom_fetch_expected_next` + `cycle_rom_fetch_extra(pc, size)`
(rastreador de secuencialidad para el FETCH, mismo patrón que
`docs/experiments/ns_s_cycle_model_2026-10-24.diff` pero sobre la
base YA corregida de `cycle_rom_wait_raw()`). **Esto SÍ corrigió el
microbenchmark de `FUN_08027a48` (dio exacto 14), pero ROMPIÓ el
microbenchmark de crt0 ya verificado esta misma sesión (de 30/35
exacto a 22/29)** -- una regresión clara y medida, no sospechada.
Causa real (confirmada contra la nota ya existente en el diff
revertido de 2026-10-24 y en `docs/CPU_TIMING.md` de `gbarecomp`,
ambos ya leídos esta sesión): "fetch de instrucción y acceso a dato
COMPARTEN el mismo rastreador de secuencialidad, porque comparten el
mismo bus físico de GamePak" -- el `LDM` del loop de crt0 lee de un
puntero `.data` LEJANO (no cerca del código), rompiendo la
secuencialidad de la fetch SIGUIENTE también, un mecanismo que se
intentó modelar a mano TRES veces en esta sesión (tres resultados
distintos, ninguno exacto: 26, 28, y el finalmente implementado que
dio 22). **Mismo patrón exacto que ya causó dos reversos anteriores
de este modelo (2026-10-24, 2026-10-29): la interacción real entre
fetch y acceso a datos es más sutil que lo que un modelo simple
puede capturar de forma confiable a mano, sin arriesgar romper un
fix ya verificado.**

**Revertido LIMPIO:** `codegen.py` vuelve a emitir
`cycle_rom_wait_extra()` sin argumentos; `cycle_hook.h`/`.c` sin los
símbolos nuevos (dejado un comentario largo documentando el intento,
el resultado exacto medido en ambos microbenchmarks, y la hipótesis
de por qué -- para que una futura sesión no reintente la misma idea
sin ver este historial). Re-lifteadas las 459 funciones, 136/136
tests. **Confirmado: el microbenchmark de crt0 vuelve a dar exacto
30/35.**

**Estado final de esta sesión:** checkpoint general
(`func_08027b88`) en **689031 ciclos** (real=688402, brecha +629,
~0.091% -- bajó un poco más gracias al fix del doble cobro de DMA,
desde los 689313/+911/0.132% de la entrada anterior). `a_at_40.csv`
sigue sobreviviendo 900 frames, `a_at_60.csv` sigue crasheando igual.
**Lección reforzada, ahora con evidencia de TRES intentos fallidos en
dos sesiones distintas (2026-10-24, 2026-10-29, 2026-10-30):**
cualquier intento futuro de modelar N/S real para el FETCH de
instrucción necesita, como mínimo, que el ACCESO A DATOS comparta el
MISMO rastreador de secuencialidad que el fetch (no uno aparte) --
intentarlo con rastreadores separados, aunque parezca razonable,
produce resultados que calzan en un microbenchmark y rompen otro.

136/136 tests, 0 regresiones. Commit: "Fase 5: doble cobro de
wait-state de ROM en DMA corregido (verificado, -282 ciclos); intento
de N/S en el fetch revertido a propósito tras romper el fix de crt0
ya verificado (documentado con precisión para no reintentarlo a
ciegas)".

## 2026-10-30 (continuación final, misma sesión) — Hallazgo decisivo: el crash de "voz 8" SÍ es una divergencia real (no fragilidad inherente de hardware) -- hardware real, con el MISMO input exacto, llega al mismo canal sin crashear 2 frames más tarde que nuestro modelo; cerrar la brecha de calibración de instrucción a instrucción no alcanza porque el problema real es un desfasaje de FRAMES acumulado durante el arranque

A pedido de "continua" tras el punto de corte de la entrada anterior,
se reconsideró si seguir cazando el ~0.091% de brecha de ciclos de
CPU era el lever correcto. **Primero, un dato que ya era sospechoso:**
re-medido el valor exacto de `r2` (el remanente que corrompe `IE`)
para `a_at_60.csv` DESPUÉS de los dos fixes de hoy (WAITCNT +
doble-cobro de DMA): **sigue siendo EXACTAMENTE `0xc8`=200, sin
cambiar ni un solo ciclo**, a pesar de haber cerrado el 91.6% de la
brecha general. Esto es la primera señal de que el mecanismo de
"voz 8" no es sensible a la calibración de ciclos de CPU de la forma
esperada -- la mezcla de audio (el avance de posición del canal)
ocurre UNA VEZ POR VBLANK, con un paso fijo (`param_3`), ambos
ligados al RELOJ DE HARDWARE (`g_hw_cycles`, PPU_CYCLES_PER_LINE fijo
por línea) y NO al conteo de ciclos de CPU de las instrucciones
lifteadas -- por diseño, esto debería ser EXACTO entre nuestro
modelo y hardware real, sin margen para que una brecha de ~0.09% de
calibración de CPU lo afecte.

**Verificación decisiva: se corrió `a_at_60.csv` (un input SINTÉTICO
nuestro, nunca antes probado contra hardware real) directo en
BizHawk** (`tools/trace/mixer_retire_probe.lua`, SaveRAM limpio).
**Resultado: hardware real, con el MISMO input exacto, llega al
MISMO canal (`0x020008b4`), con el MISMO puntero de fin exacto
(`0x08b50164`, confirma que es la misma muestra de sonido), pero con
remanente CHICO (`end-pos=-2`, igual al patrón ya visto en otros
escenarios) -- NO crashea.** El hit ocurre en el **frame 63** real.
Nuestro modelo, mismo input, llega al evento equivalente en el
**frame 61** (confirmado con `g_hw_frames_done`, no estimado) --
**una diferencia de 2 frames completos en el arranque.**

**Esto prueba, con evidencia directa (no sospecha), que el crash ES
una divergencia real de nuestra simulación, no una fragilidad que
hardware real también tendría con cualquier timing.** Pero TAMBIÉN
revela por qué cerrar la brecha de ciclos de CPU, instrucción por
instrucción, no es suficiente por sí sola: el desfasaje relevante
NO es "cuántos ciclos de CPU cuesta cada instrucción" en el punto
exacto del crash (eso ya está a <0.1%) -- es un desfasaje ACUMULADO
de FRAMES completos durante TODO el arranque (desde el cold boot
hasta este punto, ~61-63 frames después), causado por cuántas veces
el CPU (ejecutando el trabajo de arranque: crt0, 29 subsistemas,
escaneo de EEPROM, etc.) termina "alcanzando" al reloj de hardware
(`g_hw_cycles`) de forma ligeramente distinta a tiempo real,
acumulado sobre MILES de instrucciones y decenas de VBlanks -- un
error minúsculo por instrucción, multiplicado por suficiente
volumen, todavía es capaz de mover el conteo de frames en 2 unidades
completas para este punto específico del arranque.

**Conclusión honesta sobre el alcance real de lo que falta:**
cerrar este desfasaje de 2 frames no es "encontrar un bug más" --
requeriría calibración CYCLE-EXACT real (no la aproximación de
"pacing razonable" que este proyecto adoptó deliberadamente desde
`docs/DECISIONS.md` 2026-10-21, "modelar ciclos de CPU"), lo cual es
un cambio de alcance fundamental, no una corrección puntual. Es
consistente con por qué los 3 intentos de modelar N/S real (esta
sesión y las de 2026-10-24/29) fallaron: ese nivel de precisión
(diferenciar S de N en CADA acceso real, con el acoplamiento real
entre fetch y dato) es EXACTAMENTE lo que hace falta para cerrar un
desfasaje de frames como este, y es trabajo de varias sesiones con
alto riesgo de romper fixes ya verificados, no una bisección chica.

**Esto no invalida ninguno de los fixes reales de hoy** (WAITCNT
raw-vs-reducido, doble cobro de DMA) -- ambos quedan, verificados
independientemente, y acercan el modelo general a hardware real de
forma genuina. Lo que se cierra hoy es la pregunta de *por qué*
cerrar más esa brecha general no alcanza para este crash específico:
la respuesta real es que el crash depende de un desfasaje de FRAMES
acumulado, no de ciclos sueltos, y cerrar ESO requiere el mismo nivel
de precisión (cycle-exact) que las tres sesiones de N/S ya
demostraron ser frágil de alcanzar a mano.

**Punto de corte real y bien fundamentado para esta línea de
investigación.** Próximo paso real, si se retoma: en vez de seguir
cazando candidatos de `estimate_cycles()`/`cycle_hook.h` uno por uno,
medir el desfasaje de frames DIRECTAMENTE (mismo método ya usado hoy:
`a_at_N.csv` sintético vs BizHawk real, comparando `frame` real vs
`g_hw_frames_done` simulado para el MISMO evento) en VARIOS puntos
del arranque para ver si el desfasaje de 2 frames se acumula
GRADUALMENTE (un poco en cada subsistema de los 29) o aparece de
golpe en un tramo puntual (lo que sí sería acotable con un
microbenchmark nuevo, como los de hoy).

136/136 tests, 0 regresiones. Ningún archivo de código tocado esta
entrada -- solo medición + documentación.

## 2026-10-30 (continuación final, misma sesión) — Localizado DÓNDE se acumula el desfasaje de 2 frames: NO es monótono -- oscila (crece, se achica, cambia de signo) en al menos 4 tramos distintos, y el salto más grande (+3 frames) pasa DESPUÉS de IME=1, en el tramo de juego normal antes del crash

A pedido explícito ("mide donde se acumula el desfasaje de 2
frames"): se extendió `tools/trace/multi_step_probe.lua` (ya
existente, 15 checkpoints de `docs/DECISIONS.md` 2026-10-23) para
soportar input real (mismo patrón que `event_selector_probe.lua`) y
se agregó un checkpoint final (`0x03000ddc`, el sitio de "voz 8",
filtrado al canal real `0x020008b4`). Corrido con **el mismo
`a_at_60.csv` sintético** que reveló el desfasaje de 2 frames, tanto
contra BizHawk real (SaveRAM limpio) como contra nuestro modelo
(`gdb`, mismos 16 breakpoints, `g_hw_frames_done` real -- no
estimado).

**Tabla completa (frame real − frame nuestro, mismo checkpoint,
mismo input):**

| checkpoint | frame real | frame nuestro | diff |
|---|---|---|---|
| `main_entry` (`08025c0c`) | 1 | 0 | **+1** |
| `080393d4`/`080350a4` | 1 | 0 | +1 |
| `0801f854`...`08037c0c` (entrada savescan) | 3 | 2 | +1 |
| `08027d54`/`08047724`/`0800109c` | 26 | 26 | **0** |
| `0800d564`/`080116b4`/`08016a48` | 27 | 27 | 0 |
| `IME_enable` (`0801f8a8`) | 29 | 30 | **−1** |
| `voice8_chan0` (el crash) | 63 | 61 | **+2** |

**El desfasaje NO se acumula monótonamente -- oscila en al menos 4
tramos distintos:**

1. **Ya existe ANTES de `main()`** (`+1`, presente desde el primer
   checkpoint, `main_entry` mismo) -- viene de `crt0` (BIOS/reset
   vector, antes de que `main()` ejecute una sola instrucción). Se
   mantiene sin cambios durante los primeros 8 checkpoints (todo el
   arranque temprano + `08037c0c`, el inicio del escaneo de EEPROM).
2. **Desaparece por completo durante el escaneo de EEPROM**
   (`08037c0c`→`08027d54`, el tramo exacto donde hoy mismo se
   encontró y corrigió el doble cobro de ROM en `dma.c`) -- el
   desfasaje pasa de `+1` a `0`: nuestro modelo "alcanza" a
   hardware real exactamente 1 frame en este tramo específico.
3. **Cambia de signo entre `08016a48` e `IME_enable`** -- pasa de
   `0` a `-1`: nuestro modelo ahora le saca 1 frame de VENTAJA a
   hardware real (llega más rápido).
4. **El salto más grande: `+3` frames, DESPUÉS de `IME_enable`**
   (frame 29/30 real/nuestro) **y ANTES del crash** (frame 63/61) --
   un tramo de ~32 frames de juego NORMAL (el menú ya interactivo,
   antes de que el jugador apriete A) donde el desfasaje pasa de
   `-1` a `+2` -- el salto individual más grande de los 4 tramos,
   y el único que ocurre DESPUÉS de que termina el arranque "puro"
   (`main()`'s 29 subsistemas + escaneo EEPROM) y empieza el juego
   interactivo real.

**Conclusión real: esto NO es un solo bug -- son VARIOS errores
pequeños, en subsistemas distintos, que a veces SE CANCELAN
parcialmente (tramo 2) y a veces se SUMAN (tramo 4).** Confirma con
precisión lo que la entrada anterior ya anticipaba: cerrar esto no es
"encontrar un bug más" -- es un trabajo de calibración cycle-exact
real, de varias sesiones, tramo por tramo. **El candidato más
prometedor para una futura sesión, por ser el salto individual más
grande (+3 de los +2 netos) y ocurrir en juego normal (no en
arranque de subsistemas, más fácil de aislar con un microbenchmark
dedicado) es el tramo 4: `IME_enable` → `voice8_chan0`.** El tramo 1
(antes de `main()`, en `crt0`) también es un candidato limpio y
acotado (ya se tiene `func_08000288`, el loop de copia `.data`, como
sospechoso directo -- aunque ya fue auditado hoy y dio exacto contra
su propio microbenchmark, el desfasaje de frame podría venir de
ANTES de ese loop, en el vector de reset/BIOS real, nunca auditado).

136/136 tests, 0 regresiones. `tools/trace/multi_step_probe.lua`
extendido (commiteado) con soporte de input real y el checkpoint de
"voz 8" -- reutilizable para seguir bisectando cualquiera de los 4
tramos identificados.

## 2026-10-30 (continuación): CUARTO intento de modelar N/S real en el
## fetch de ROM, revertido -- pasó los microbenchmarks aislados pero
## reventó la batería completa de 6 checkpoints

Siguiendo el candidato del tramo 1 (crt0/pre-`main()`) de la entrada
anterior, se encontró y verificó un fix que distinguía fetch
secuencial (S, barato) de no-secuencial (N, caro) gateado por el bit
REAL de WAITCNT (bit14, "GamePak Prefetch Buffer", GBATEK) en vez de
por una heurística de "hay un LDM leyendo ROM en el loop" (que ya
había fallado dos veces antes, 2026-10-24 y más temprano hoy mismo --
ver el comentario "INTENTO REVERTIDO" en `cycle_hook.h`). La hipótesis:
con el buffer deshabilitado (como está durante TODO `crt0`, antes de
que `main()` reconfigure `WAITCNT` como su primer acto), el descuento
S nunca debería aplicarse -- el GBA real no se beneficia de fetches
contiguos sin el buffer activo. Con el buffer habilitado (después de
esa reconfiguración), el descuento sí aplica para fetches
address-secuenciales.

Implementado en `cycle_hook.h`/`.c` (`cycle_rom_fetch_extra(pc,
insn_size)`, `g_rom_fetch_expected_next`) y `codegen.py` (pasando
dirección y tamaño reales de cada instrucción). Verificado contra
AMBOS microbenchmarks de referencia simultáneamente, por primera vez
en 4 intentos (3 de hoy + 1 de sesiones anteriores no contado arriba):
`FUN_08000288` (crt0, prefetch OFF) dio exacto 30/35 ciclos/vuelta
(IWRAM/EWRAM), y `FUN_08027a48` (memset del asignador real, prefetch
ON) dio exacto 14 -- ninguno de los dos regresionó al otro.

**Pero al medir contra la batería completa de 6 checkpoints de la
entrada anterior (mismo `a_at_60.csv`, mismos valores reales de
BizHawk ya conocidos), el fix resultó catastrófico, no una mejora:**

| checkpoint | real (frame/ciclos) | modelo nuevo (frame/ciclos) | desfase |
|---|---|---|---|
| `main_entry` | 1 / 131490 | 0 / 131390 | normal (~-100 ciclos) |
| `08037c0c` (savescan) | 3 / 689174 | 2 / 688712 | normal (~-462 ciclos) |
| `08027d54` | 26 / 7275982 | 18 / 5197928 | **-8 frames, -2.08M ciclos** |
| `08016a48` | 27 / 7592566 | 19 / 5509475 | **-8 frames, -2.08M ciclos** |
| `IME_enable` | 29 / 8154557 | 21 / 6032731 | **-8 frames, -2.12M ciclos** |
| `voice8_chan0` (crash) | 63 / 17465913 | 62 / 17583492 | +1 frame (se recupera) |

Comparado con el desfasaje de ±1 a +3 FRAMES (oscilante, documentado
arriba) que daba el modelo YA COMMITEADO antes de este intento, el fix
nuevo introduce una pérdida de **8 frames (~2 millones de ciclos, ~40%
del tramo)** entre `08037c0c` y `08027d54` -- justo el tramo de
inicialización de los 29 subsistemas de `main()`, que corre en su
totalidad con el prefetch YA habilitado (la reconfiguración de
`WAITCNT` es el primer acto de `main()`, antes de ese tramo).

**Causa raíz real (no adivinada): con el prefetch ON, casi TODAS las
instrucciones Thumb en código lineal (sin ramas) son
address-secuenciales entre sí -- el descuento de 2 ciclos/instrucción
que el gate activa para "fetch secuencial" no es un caso raro de un
loop corto, es el caso NORMAL de casi todo el código del juego una vez
que `main()` prende el prefetch.** El GamePak real no sostiene ese
descuento de forma indefinida: el buffer de prefetch tiene profundidad
FINITA, y la CPU lo alcanza (lo vacía) constantemente en código más
largo que los ~4-5 instrucciones de los dos microbenchmarks usados
para validar -- es exactamente el problema que `gbarecomp` modela con
un stall de buffer completo (`rwt_prefetch_stall`, puerto de
`GBAMemoryStall` de mGBA, ver `reference_gbarecomp_prior_art` en
memoria persistente), no con un gate binario simple de "¿está
prendido el bit?".

**Lección (la más importante de este sub-intento): un microbenchmark
aislado de pocas instrucciones puede validar la DIRECCIÓN de un
mecanismo (acá: "el prefetch SÍ importa, gateado por el bit real") sin
validar su MAGNITUD cuando se generaliza a código real más largo. Un
gate binario sin modelo de profundidad de buffer sobregeneraliza el
descuento. Cualquier intento futuro de N/S real en el fetch necesita
simular cuántas instrucciones puede adelantar el buffer antes de que
la CPU lo vacíe -- no alcanza con "secuencial + prefetch-on =>
siempre S".**

Revertido en su totalidad (`cycle_hook.c`, `codegen.py` byte-idénticos
al commit anterior; `cycle_hook.h` conserva solo el comentario
ampliado documentando ESTE intento, sin código funcional nuevo).
Re-lifteado (459/459), rebuild limpio, `ctest` → 136/136 sin
regresiones, idéntico al estado pre-intento. Las dos ganancias reales
de esta sesión (fix de `cycle_rom_wait_raw()` en
`cycle_mem_access_extra()`, y el fix de doble cobro en `dma.c`) NO se
tocaron y siguen en pie, verificadas independientemente contra la
batería completa (no solo contra microbenchmarks aislados).

**Estado de la brecha de calibración de ciclos: sigue en el ±1 a +3
frames oscilante ya documentado arriba -- sin cambios netos por este
intento.** El candidato más prometedor sigue siendo el mismo de la
entrada anterior (tramo `IME_enable`→`voice8_chan0`, o el tramo
`crt0`/pre-`main()`), pero cualquier futuro trabajo en N/S real en el
fetch debe empezar modelando profundidad de buffer, no repetir ninguna
de las 2 variantes de gate binario ya probadas y revertidas hoy.

## 2026-10-30 (continuación): investigación externa -- encontrado el
## algoritmo REAL de mGBA (`GBAMemoryStall`), portado y validado
## 495/495 contra mGBA por un proyecto hermano -- NO implementado
## todavia (verificacion a mano se estanco, requiere build+gdb)

A pedido explicito del usuario ("veo varias sesiones donde no
avanzamos mucho, ¿puedes ver otro metodo y referencia en internet?"),
se investigo como otros recomps/emuladores de GBA modelan el buffer de
prefetch del GamePak. Hallazgo principal: el blog oficial de mGBA
(https://mgba.io/2015/06/27/cycle-counting-prefetch/) confirma que
"ningun emulador se ha acercado nunca a emular el prefetch con
precision" -- pero `gbarecomp` (el mismo repo ya citado en
[[reference_gbarecomp_prior_art]]) SI tiene una implementacion real,
PORTADA LITERALMENTE de mGBA (`src/gba/memory.c GBAMemoryStall`,
commit pineado `1d201b22`), y cross-validada **495/495 casos** contra
ese mismo mGBA pineado (`docs/CPU_TIMING.md` del repo:
`timing_mgba_differential`, mas `codegen_tests` con 655 corridas bajo
5 configuraciones de WAITCNT/EWRAM). Tambien se encontro un repo
hermano mas nuevo, `github.com/mstan/arm-recomp-core` (el core ARM
generico del que `gbarecomp` es una instancia GBA-especifica), cuyo PR
#3 ("Account for GBA fetch wait states and prefetch timing") valida lo
mismo contra Kirby Amazing Mirror.

**EL INSIGHT REAL, que explica mecanicamente los 4 intentos fallidos
de hoy:** el descuento de fetch secuencial NO depende de si el fetch
en si es "secuencial" (direccion contigua) ni solo de si el bit de
WAITCNT (prefetch) esta prendido -- depende de **si el ACCESO A DATO
de la instruccion toca el bus del GamePak** (direccion >= 0x08000000)
o no:

```c
// arm-recomp-core profiles/armv4t_gba/interpreter.cpp:522-531
// "Only CPU data accesses below the cartridge space let the prefetch
//  buffer keep fetching opcodes; a ROM/SRAM data access owns the
//  GamePak bus (mGBA memory.c: `address < GBA_BASE_ROM0`)."
auto stall = [&](uint32_t wait, uint32_t addr) {
    if (addr < 0x08000000u) {
        stall_delta += bus.prefetch_stall((int32_t)wait, i.pc, i.thumb)
                     - (int32_t)wait;
    }
};
```

Esto explica EXACTAMENTE por que nuestros dos microbenchmarks de
referencia se comportan distinto:
- **`FUN_08000288` (crt0, el loop de copia `.data`):** el `ldmia`
  LEE DE ROM (el puntero fuente `.data` vive en `0x08xxxxxx`) -- su
  acceso a dato COMPITE directo por el bus del GamePak, asi que
  `addr<0x08000000` es FALSO y el descuento NUNCA se activa para esta
  instruccion. Coincide EXACTO con nuestro modelo ya verificado
  ("siempre N", 30/35) -- no por casualidad, sino porque en este loop
  especifico el mecanismo real NUNCA tiene oportunidad de activarse.
- **`FUN_08027a48` (memset del asignador real):** el `stmia` ESCRIBE
  A EWRAM -- NO toca el bus del GamePak -- el buffer de prefetch SI
  tiene tiempo libre real para adelantarse durante ese store, y el
  descuento aplica de verdad.

El algoritmo real (`runtime_wait_model.h`, puerto literal de
`GBAMemoryStall`) trackea una posicion de buffer real
(`last_prefetched_pc`) con profundidad maxima de **8 halfwords** y
logica de solapamiento (si dos accesos a dato caen cerca, el segundo
no vuelve a acreditar halfwords ya acreditados por el primero) -- la
pieza que los 2 intentos de "gate binario" de hoy NUNCA modelaron, y
que explica por que el 4to intento (gate por bit de WAITCNT solo)
sobregeneralizo el descuento a casi todo el codigo lineal con
prefetch activo, sin limite de profundidad real:

```c
// gbarecomp src/armv4t/runtime_wait_model.h:32-67 (puerto exacto)
static inline int32_t rwt_prefetch_stall(RuntimeWaitTable* t, int32_t wait,
                                         uint32_t insn_pc, uint32_t thumb) {
    const uint32_t region = insn_pc >> 24;
    if (region < 0x8u || region > 0xDu || !t->prefetch) return wait;
    const uint32_t pc = insn_pc + (thumb ? 4u : 8u);  // mGBA: PC corre 2 adelante
    int32_t previous_loads = 0, max_loads = 8;
    const uint32_t dist = t->last_prefetched_pc - pc;
    if (dist < 16u) { previous_loads = (int32_t)(dist >> 1); max_loads -= previous_loads; }
    const int32_t s = t->s16[region];
    int32_t stall = s + 1, loads = 1;
    while (stall < wait && loads < max_loads) { stall += s; ++loads; }
    t->last_prefetched_pc = pc + 2u*(uint32_t)(loads + previous_loads - 1);
    if (stall > wait) wait = stall;
    wait -= (int32_t)t->n16[region] - s;   // el siguiente fetch, de N pasa a S
    wait -= stall;                          // los `loads` fetches S ya estan pagados
    return wait;
}
```

Y el modelo de fetch "por defecto" de gbarecomp TAMBIEN es distinto al
nuestro: en vez de "todo fetch de ROM paga N siempre" (nuestro modelo
actual, deliberadamente conservador), ellos cargan **S por defecto
SIEMPRE, y recien lo suben a N para la UNA instruccion que sigue
inmediata a un acceso a dato o un multiply** (`next_fetch_nonsequential`,
chequeo estatico de que opcode fue el anterior) -- mas el refuerzo real
de "N+S del target" como surcharge ADITIVO (no reemplazo) en cualquier
escritura de PC, en la region real del destino.

**Intento de verificar a mano ANTES de tocar codigo (metodologia de
este proyecto: nunca adivinar) -- se estanco con una discrepancia real
de ~2 ciclos/iteracion, sin resolver.** Recalculando `FUN_08000288`
(destino IWRAM, bajo WAITCNT default ws0=0/ws0seq=0, como corre crt0 de
verdad) instruccion por instruccion con el modelo S-por-defecto +
credito de prefetch + refill aditivo: el total nuevo da **28
ciclos/iteracion**, no los **30 ya verificados contra hardware real**.
Se revisaron y corrigieron DOS errores de interpretacion propios en el
camino (confundir "refill reemplaza el cargo normal del target" con
"refill es aditivo" -- es ADITIVO, la correccion subio el total de 26 a
28; y una duda sobre la convencion exacta de "extra" vs "total" en la
formula de credito que resulto no importar numericamente en este caso
puntual) -- pero los 2 ciclos finales de diferencia no se lograron
explicar con mas aritmetica a mano, y seguir insistiendo por ese
camino es exactamente el patron que ya fallo 3 veces hoy (y 2 veces en
sesiones anteriores). **Decision: NO implementar a ciegas en base a
una derivacion manual que ya demostro no cerrar -- la proxima sesion
debe implementar el puerto y medirlo DIRECTO contra el microbenchmark
real (gdb, mismo arnes ya establecido: `FUN_08000288` 30/35,
`FUN_08027a48` 14) en vez de seguir ajustando la aritmetica a mano.**

**Plan concreto para la proxima sesion (no iniciado, dejado preciso a
proposito para no perder el analisis ya hecho):**
1. Agregar a `cycle_hook.h`/`.c`: `g_rom_next_fetch_is_n` (flag dinamico,
   actualizado por CADA instruccion ROM segun si ELLA MISMA hizo un
   acceso a dato/multiply -- reemplaza la nocion de "secuencial por
   direccion" de los intentos previos), `g_rom_prefetch_last_pc`
   (posicion real del buffer, mismo campo que `last_prefetched_pc`),
   `cycle_rom_wait_s_extra()` (ya escrito y verificado en el intento
   4, su MAGNITUD era correcta -- el error era CUANDO se aplicaba, no
   cuanto), y `cycle_rom_prefetch_credit(wait, pc, insn_size)` (puerto
   de `rwt_prefetch_stall` arriba, usando la convencion "-1" YA
   verificada de este proyecto para `s`/`n16`, no la convencion cruda
   de gbarecomp -- verificado a mano que da el mismo resultado
   numerico en el caso de prueba, pero confirmar con mas casos).
2. En `codegen.py`: por instruccion ROM, el cargo de fetch pasa a ser
   dinamico (consulta `g_rom_next_fetch_is_n`, no una decision estatica
   de codegen) -- excepto en los branch_targets (incluido `entry_addr`),
   donde el flag se resetea a false (el fetch del target ya esta
   cubierto por el refill del salto que lo precede). Toda instruccion
   LOAD/STORE/INT_MULT en ROM setea el flag a true DESPUES de cobrar su
   propio costo (para la instruccion que sigue). Toda instruccion
   LOAD/STORE en ROM con direccion de dato < 0x08000000 (chequeo en
   RUNTIME, no en codegen) llama a `cycle_rom_prefetch_credit()`
   ADEMAS, y ese credito debe tambien poder CANCELAR el flag si
   corresponde (no solo restar ciclos). Toda rama/salto tomado hacia
   ROM agrega el refill (`cycle_rom_wait_extra()+cycle_rom_wait_s_extra()`)
   de forma ADITIVA sobre su costo normal (NO en reemplazo del `+2`
   generico de `CYCLE_BRANCH` ya existente -- ese error se cometio y
   corrigio durante la verificacion a mano de hoy).
3. Validar PRIMERO con un nuevo `probe_both.gdb` (mismo patron que el
   intento 4) contra AMBOS microbenchmarks exactos (30/35 y 14) -- si
   no calzan ambos exactos, no avanzar a la bateria completa. Si
   calzan, SOLO ENTONCES correr la bateria completa de 6 checkpoints
   (mismo `a_at_60.csv`) antes de declarar exito, exactamente la
   leccion ya aprendida hoy (microbenchmark aislado no prueba
   generalizacion).
4. Fuentes para esta sesion futura (no re-investigar desde cero):
   `github.com/mstan/arm-recomp-core` (clonado hoy en el scratchpad de
   esta sesion, no persiste entre sesiones -- re-clonar),
   especificamente `profiles/armv4t_gba/{bus.h,interpreter.cpp}` y
   `common/`; `github.com/mstan/gbarecomp`
   `src/armv4t/runtime_wait_model.h` + `runtime_wait_inline.h` +
   `src/gba/gba_waitstates.cpp` (la implementacion CONCRETA completa,
   con las tablas reales `kBaseN16/N32/S16/S32`, `kRomN`, `kRomS`);
   `docs/CPU_TIMING.md` del mismo repo (el resumen formal del modelo
   completo, incluyendo los terminos que NO tienen que ver con
   prefetch: el surcharge generico de "+2" por escritura de PC no-rama,
   y el `next_fetch_nonsequential` que decide que opcodes fuerzan N en
   el fetch siguiente). `https://mgba.io/2015/06/27/cycle-counting-prefetch/`
   para el contexto conceptual (sin formulas explicitas, solo
   explicacion del mecanismo).

**Actualizacion (misma sesion, continuacion inmediata): el plan de
arriba SI se implemento y se verifico EMPIRICAMENTE (no solo a mano) --
y tambien se revirtio, por una razon nueva y mas precisa que las 4
veces anteriores.**

Se implemento el modelo completo en `cycle_hook.h`/`.c` +
`tools/lifter/codegen.py` (S por defecto / N tras un acceso a dato via
`g_rom_next_fetch_is_n`, credito de prefetch via
`cycle_rom_prefetch_credit()` puerto literal de `rwt_prefetch_stall`,
refill aditivo N+S en ramas tomadas hacia ROM). Primer resultado
contra un `probe_both.gdb` nuevo (mismo arnes de siempre, `test_boot`
+ gdb, breakpoints en los labels reales de los dos microbenchmarks):
**crt0 exacto (30), memset = 8 (no 14)**. Se encontro y corrigio un
bug real de ORDEN (el credito se emitia ANTES de marcar el flag, asi
que el marcado inmediato pisaba lo que el credito recien habia
limpiado) -- tras corregirlo y volver a medir: **crt0 sigue exacto
(30, sin cambio -- el credito nunca llega a ejecutar su logica para
este loop, se filtra antes por la direccion ROM del LDM y por el
prefetch apagado durante crt0), pero memset bajo a 6 (PEOR, no
mejor)**.

Se investigo la causa con mas profundidad (verificado que la
direccion de destino real es IWRAM, `0x03007dd8`, no EWRAM como se
asumio al principio) y se encontro un caso degenerado real: el WAITCNT
que esta ROM deja configurado da `ws0seq=1` (S_extra=0 en nuestra
convencion) -- la variable `stall` del puerto de `rwt_prefetch_stall`
nunca crece (`stall += s` con `s=0`), haciendo que el credito resulte
practicamente constante (~-3) sin importar la duracion real del
acceso. Esto podria ser el bug real, o podria ser una diferencia sutil
de convencion con gbarecomp (el valor exacto de "wait" que alimenta su
formula, construido a partir de su propio `access_cycles()` con una
base por-acceso que no es necesariamente igual a la nuestra). **No se
pudo determinar cual de las dos con la informacion disponible.**

Se encontro el arnes de pruebas REAL de `gbarecomp`
(`tests/timing/timing_fixture.S` + `timing_test.cpp`, clonado hoy) con
anclas resueltas a mano contra GBATEK, independientes de mGBA: en
particular `a_ldr_iwram` bajo la pasada WAITCNT=4317h (ROM 3/1,
prefetch ON) tiene valor esperado documentado (`idx(1,0,2)=20`, "5 x
(4-2+2)") que SI ejercita el camino de credito de prefetch contra IWRAM
-- exactamente el caso que estamos tratando de modelar. Decodificar
ese valor con precision (mapear cada termino de la formula a una
instruccion ARM real, con su propia convencion de timer/`ldrh` que
difiere de nuestro THUMB) habria sido un CUARTO intento de
reconciliacion manual dentro de la misma respuesta -- se decidio
DETENERSE ahi (CLAUDE.md principio 2: nunca adivinar sin verificar) en
vez de arriesgar un error silencioso mas.

**Revertido en su totalidad** (`cycle_hook.c`/`codegen.py`
byte-identicos al commit anterior; `cycle_hook.h` conserva solo el
comentario documentando este QUINTO intento, con el insight real, el
bug de orden encontrado+corregido, el caso degenerado `s=0`
descubierto, y el proximo paso concreto: compilar el `timing_test` DE
GBARECOMP directamente -- no re-portar su logica a mano otra vez -- y
diffear sus valores intermedios reales para un kernel equivalente a
`t_str_iwram` bajo un WAITCNT equivalente al de esta ROM). Re-lifteado
(459/459), rebuild limpio, `ctest` -> **136/136, 0 regresiones,
idéntico al estado pre-intento**. Sin cambio neto en la brecha de
calibracion de ciclos.

**Balance de la sesion sobre N/S real en el fetch: 5 intentos, 5
reversiones, cada una con una causa DISTINTA y mejor entendida que la
anterior** (comparten tracker fetch/dato -> gate por bit WAITCNT sin
profundidad de buffer -> modelo real de buffer pero con bug de orden
propio -> modelo real de buffer con bug de orden corregido pero un
caso degenerado `s=0` sin resolver). El insight central (gatear por
"el acceso a dato toca el bus del GamePak", no por secuencialidad de
direccion) es SOLIDO y esta confirmado por la fuente autoritativa
(mGBA real) -- lo que falta es la verificacion empirica precisa de la
formula de credito, para lo cual ya se identifico el metodo correcto
(diff contra la implementacion COMPILADA de gbarecomp, no otra
re-derivacion a mano) para la proxima sesion.

## 2026-10-30 (continuación, mismo dia): SEXTO intento -- CERRADO, por
## primera vez calza EXACTO en AMBOS microbenchmarks verificado contra
## el metodo correcto (funciones reales y compiladas de gbarecomp, no
## a mano) -- pero NO resuelve el crash de "voz 8"

A pedido explicito del usuario ("dale una ultima vuelta: compilar el
timing_test de gbarecomp y comparar directo"), se siguio el plan
dejado al final del QUINTO intento. `devkitARM` no esta instalado en
esta maquina, asi que el pipeline completo del fixture ASM (requiere
`arm-none-eabi-gcc`) no era viable -- en su lugar se evito el
ensamblador ARM por completo: se escribio un driver standalone en
C++ que enlaza DIRECTO `src/gba/gba_waitstates.cpp` de gbarecomp (su
implementacion real, sin pasar por su pipeline de recompilacion), con
el submodulo faltante `external/arm-recomp-core` resuelto copiando el
clon ya hecho de ese repo (en vez de `git submodule init`, que
apuntaba a una URL relativa privada del autor). Esto fue MUCHO mas
rapido y directo que compilar su fixture.S completo, y da exactamente
lo que se necesitaba: llamar sus funciones reales con los MISMOS
valores que usa este proyecto.

**Primer hallazgo del driver: el credito de prefetch
(`cycle_rom_prefetch_credit`, el QUINTO intento) YA era byte-exacto
contra la funcion real de gbarecomp** (-3 para el caso de referencia,
en ambas implementaciones) -- confirma que el bug NO estaba ahi, pese
a la sospecha documentada en el QUINTO intento sobre el caso
degenerado `s=0`. El problema real estaba en la convencion del FETCH
mismo (el termino que NO es credito).

**Hallazgo real (probando las dos convenciones posibles sobre los dos
microbenchmarks a la vez, con las funciones REALES de gbarecomp): el
valor crudo de WAITCNT (GBATEK "4,3,2,8"/"2,1") es la extra correcta
SIN restar 1, pero SOLO cuando el prefetch esta HABILITADO (bit14).
Con el prefetch deshabilitado (todo `crt0`), SI hace falta restar 1
(la convencion que este proyecto ya usaba).** Es decir:

```
extra = prefetch_on ? tabla_cruda : (tabla_cruda - 1)
```

Verificado que esta UNICA regla (gateada por el mismo bit de WAITCNT
que ya se usa para el credito) da EXACTO simultaneamente: `crt0`
destino IWRAM (30), `crt0` destino EWRAM (35), y `memset` (14) -- sin
casos especiales. No hay explicacion fisica 100% confirmada de por
que el prefetch agrega +1 a un acceso no-secuencial fallido (podria
ser overhead real del circuito, o una particularidad de como GBATEK
tabula el numero) -- se documenta como hallazgo EMPIRICO (tres
mediciones independientes: BizHawk x2 + gbarecomp compilado x1), no
como certeza fisica.

**Implementado en el proyecto real (`cycle_hook.h`/`.c` +
`codegen.py`, mismo diseño que el QUINTO intento: flag dinamico
`g_rom_next_fetch_is_n`, credito de prefetch, refill aditivo en ramas
tomadas) y verificado via gdb real contra `test_boot.exe` (no el
driver standalone) -- primer intento: `crt0` exacto (30), `memset`=12
(no 14).** Se encontro el SEGUNDO bug real: `cycle_rom_prefetch_credit`
tenia una linea de mas (`g_rom_next_fetch_is_n = 0u;`) heredada sin
cuestionar del QUINTO intento -- en el modelo real de gbarecomp el
credito es un ajuste ADITIVO PURO sobre el costo de la instruccion que
hizo el acceso a dato; la instruccion SIGUIENTE sigue cobrando N sin
condicion (por la regla estatica "N tras un acceso a dato"), y la
MAGNITUD del credito ya compensa eso matematicamente -- no hace falta
(ni es correcto) que el credito tambien manipule el flag que decide
el cargo de la proxima instruccion. Quitada esa linea, re-verificado:
**`crt0`=30 exacto, `memset`=14 exacto -- AMBOS microbenchmarks
calzan por primera vez en 6 intentos, verificado contra el harness
real (gdb + `test_boot.exe`), no a mano.** 136/136 tests.

**Verificado contra la bateria completa de 6 checkpoints
(`a_at_60.csv`, mismos valores reales de BizHawk ya conocidos) --
siguiendo la leccion del CUARTO intento, no declarar exito solo con
los microbenchmarks aislados:**

| checkpoint | real (frame/ciclos) | modelo (frame/ciclos) | desfase |
|---|---|---|---|
| `main_entry` | 1 / 131490 | 0 / 131316 | normal |
| `08037c0c` (savescan) | 3 / 689174 | 2 / 688884 | normal |
| `08027d54` | 26 / 7275982 | 22 / 6210395 | -4 frames |
| `08016a48` | 27 / 7592566 | 23 / 6606812 | -4 frames |
| `IME_enable` | 29 / 8154557 | 26 / 7271935 | -3 frames |
| `voice8_chan0` (crash) | 63 / 17465913 | 61 / 17309824 | **-2 frames** |

**No revienta como el CUARTO intento** (nada cercano a los -8
frames/-2M ciclos de aquella vez) -- pero el desfasaje intermedio
(-4, -4, -3 frames) es MAS GRANDE que el oscilante ±1/0/-1 que daba
el modelo viejo en esos mismos puntos. **Lo que importa: en el punto
del crash (`voice8_chan0`), el desfasaje es EXACTAMENTE -2 frames --
IDENTICO al ya documentado antes de todo el trabajo de hoy** (el
modelo llega al evento equivalente al frame 61, hardware real lo hace
sin crashear en el frame 63). **El crash de "voz 8" NO SE RESUELVE
con este fix.**

**Conclusion honesta:** este sexto intento es una mejora REAL y
VERIFICADA del modelo de ciclos (el fetch de ROM ahora es
mecanicamente correcto, no una aproximacion plana, confirmado contra
dos mediciones reales independientes y contra el algoritmo fuente de
mGBA) -- pero NO mueve la aguja en el problema que realmente bloquea
el juego (el crash al confirmar idioma). Dado que un modelo de fetch
ahora VERIFICADO-CORRECTO deja el desfase del crash EXACTAMENTE
igual, esto es evidencia fuerte de que **el N/S del fetch de
instruccion NUNCA fue la causa del gap de -2 frames que causa el
crash** -- la causa real esta en otra parte (candidatos ya
documentados en entradas anteriores: el tramo `IME_enable`->crash en
si, o algun subsistema de los 29 de `main()` no relacionado con
timing de fetch). **Se mantiene el fix** (es correcto y verificado,
no hay razon para revertirlo) pero se cierra esta linea de
investigacion especifica (N/S en el fetch) como RESUELTA EN SI MISMA
aunque INSUFICIENTE para el objetivo final.

**Commiteado.** 136/136 tests, 0 regresiones. Scripts de verificacion
(`probe_both.gdb`, `battery_recheck.gdb`) usados y borrados (scratch,
no commiteados) -- reconstruibles facil desde esta entrada si hace
falta repetir la medicion.
## 2026-12-09 — Motor de mods: se parchean los DATOS de la ROM, y el codigo se avisa

**Decision:** un mod es un parche a la copia de la ROM que vive en
memoria, aplicado una sola vez en `platform_init()` (despues de
`bus_init()`, antes del primer frame). Formatos: un `.txt` editable a
mano e IPS. La lista de mods es un archivo explicito
(`rom/sims_mods.txt`), no una carpeta que se escanea.

**Por que un parche a la ROM y no otra cosa.** El juego lee todos sus
datos por el bus, de `g_rom`, cada vez que los necesita. Cambiar
`g_rom` es, desde el punto de vista del juego, indistinguible de que la
ROM siempre hubiera sido asi: no hay capa de indireccion, no hay costo
por frame, y no hay ningun caso especial por direccion en el runtime. Es
el mecanismo que ya existia; solo faltaba una puerta para escribirlo.

Esa puerta es `bus_rom_write()`, y esta SEPARADA del camino normal a
proposito. `mem_write*` sigue ignorando toda escritura a la ventana de
ROM, igual que el hardware real, y asi tiene que seguir: si el juego
escribe ahi es un bug nuestro y queremos que se note. Con la excepcion
en una funcion aparte, se puede auditar con un grep en vez de quedar
escondida como un `if` dentro de `mem_write8()`.

**La limitacion, que es la parte importante.** Esto es una recompilacion
estatica. El codigo ARM ya se tradujo a C y se compilo dentro del
ejecutable; en runtime nadie vuelve a leer esos bytes. Entonces un parche
sobre codigo lifteado se aplica sin dar error y no hace absolutamente
nada.

Ese es el peor modo de fallar que podria tener esta funcion: silencioso.
Quien lo intente va a revisar su parche durante horas. Por eso
`mod_apply_all()` lo AVISA, usando los limites reales de
`symbols/functions.csv` -- los mismos con los que se tradujo cada
funcion, no una heuristica de "esto parece codigo".
`tools/lifter/gen_dispatch_table.py` los emite en la tabla generada (461
rangos, 50766 bytes de codigo de ROM), y
`mod_set_code_ranges()`/`mod_lifted_code_ranges()` los conectan.

El parche se aplica IGUAL, solo con el aviso. Rechazarlo seria peor: en
este proyecto ya aparecieron varias funciones con los limites mal puestos
(ver "metadatos de funcion mal puestos" en PROGRESS.md), y un dato que
caiga dentro de un rango mal delimitado tiene que poder parchearse.

Y el aviso es observable (`mod_last_code_bytes()`), no solo un mensaje por
stderr. Un aviso que un test no puede mirar no es parte del contrato: es
una esperanza. Esto salio de un warning de formato del compilador que
delato que esa rama no la ejecutaba ningun test.

**Alternativas descartadas:**

- *Leer una carpeta `mods/`.* Enumerar un directorio no se puede escribir
  en C portable (`dirent.h` es POSIX, no existe en MSVC), y sacarlo a
  `src/platform/` moveria la decision de QUE se aplica y EN QUE ORDEN
  fuera del motor, donde no se puede testear. Con una lista explicita el
  orden es el mismo en cada arranque y en cualquier maquina.
- *Un overlay en la lectura* (`mem_read` consulta una tabla de parches).
  Agrega una comparacion en el camino mas caliente del programa para
  conseguir exactamente el mismo resultado observable, y permitiria
  prender y apagar mods en caliente -- que de todas formas no sirve,
  porque el juego ya copio a RAM lo que iba a usar.
- *Soportar el truncado extendido del IPS.* Agrandar o recortar la ROM no
  significa nada cuando el codigo ya esta compilado. Se ignora con un
  aviso.

**Que se puede modificar hoy, medido y no supuesto.** Se busco cada
trozo de la paleta y de la VRAM vivas dentro de la ROM:

- **Paletas: SI.** Los 512 bytes de la paleta de fondo del menu principal
  estan verbatim en el offset `0x0eefcce`, los 512 iguales.
- **Graficos (tiles): NO directamente.** Cero trozos de los 98304 bytes de
  VRAM viva aparecen en la ROM: estan comprimidos. Se descomprimen por SWI
  del BIOS, que nuestro runtime implementa, asi que un parche
  RECOMPRIMIDO funcionaria -- falta un compresor LZ77 en `tools/`.
- **Texto: NO todavia.** No hay una sola string del juego en ASCII en los
  16 MB (se probaron "Sims", "Maxis", "Tutorial", "New Game", "Espanol",
  etc.). Esta en otra codificacion o comprimido; es un trabajo de
  analisis aparte.

`tools/mods/paleta.py` automatiza el camino que si funciona: `buscar`
toma un volcado de paleta de `BOOT_TRACE_OUT_DIR` y dice en que offset de
la ROM esta cada banco; `hacer` lee esa paleta y escribe el mod con el
efecto pedido.

**Como se verifica un mod, y por que la primera forma estaba mal.** El
primer mod de demostracion se dio por bueno con esta medicion: 36415 de
38400 pixeles distintos (94,8%), y el 100% de esas diferencias
exactamente la transformacion pedida. Las dos cosas eran ciertas. **El
usuario abrio el juego y no vio nada.**

Dos errores distintos, los dos reales:

1. La paleta parchada era la de la pantalla de SELECCION DE IDIOMA, no la
   del menu. El input llega al menu en el frame 950 y la corrida fue de
   640 frames. Y con partida guardada esa pantalla ni aparece.
2. Aun en esa pantalla el cambio era imperceptible: el color dominante
   (87% de los pixeles) pasaba de `(74,0,66)` a `(66,0,74)`, dos violetas
   oscuros iguales a simple vista. "Los pixeles cambian" y "el cambio se
   ve" son afirmaciones distintas, y solo se habia medido la primera.

**Metrica correcta: que porcentaje de la pantalla cambio de forma
NOTABLE** (delta de canal >= 24/255). El promedio no sirve porque mezcla
dos casos opuestos -- "cambio poquito en todos lados" (invisible) y
"cambio muchisimo en un rincon" (visible pero chico) dan el mismo numero.
Con la metrica buena, aquel mod da 6,7% y no 94,8%: la verdad.

`tools/mods/paleta.py verificar` corre el boot con y sin el parche y lo
mide, con tres veredictos: no hizo nada / cambia algo chico, mira el PNG /
se ve. Reproduce ambos errores como fallo.

**Mod de demostracion que SI se ve** (pantalla de titulo, la que aparece
en cada arranque): intercambio de rojo y azul sobre los 240 colores del
bloque de `0x08fc7232`. **61,3% de la pantalla cambiada de forma notable**,
delta promedio 72,7/255. El logo pasa de azul a naranja.

**Y una trampa aparte, que costo el primer intento sobre el titulo:** esa
paleta esta DOS veces en la ROM, en `0x08ee3d7a` y en `0x08fc7232`, y el
juego carga la segunda. Parchear la primera -- la que devuelve cualquier
busqueda -- no cambia un solo pixel. Desde afuera no hay forma de saber
cual es; y escribir una copia que el juego no usa no hace nada malo,
porque son bytes que nadie lee. Asi que `hacer` ahora parchea TODAS las
copias del bloque por defecto, lo que elimina la clase de error entera en
vez de pedirle al usuario que adivine.

**Donde viven los archivos del jugador.** `rom/sims_mods.txt`, junto al
`.sav`, la configuracion y los cheats, por la misma razon de la entrada
anterior: la ruta se deriva de la ROM y no del directorio actual. Un
`parche = archivo.ips` se resuelve relativo al directorio de la lista, no
al cwd.

**No se commitea ningun archivo de mod** (`.gitignore`: `sims_mods.txt`,
`*.ips`). Una paleta modificada es la paleta original con unos bits
cambiados, o sea datos de la ROM: CLAUDE.md principio 5. Las herramientas
si van al repo.
## 2026-12-09 — Alpha blending implementado, y por que NO se ve nada todavia

**Decision:** se implementa el efecto 1 de BLDCNT (alpha blending) con la
formula de GBATEK, y el compositor pasa a conservar el pixel que queda
JUSTO DEBAJO del visible. Se saca el aviso de "no implementado".

**Que lo disparo.** Durante un mes `blend.h` afirmaba que "este juego
nunca lo usa (BLDCNT vale siempre 0x00bf)". Era cierto de lo unico que se
habia medido -- el arranque y los menus -- y falso del juego. Con el
harness cargando la partida guardada (ver la entrada anterior), medido
sobre 3200 frames de partida real:

    BLDCNT=0x1042  efecto 1 = ALPHA, target1=BG1, target2=OBJ   44%
    BLDCNT=0x00ff  efecto 3 = Brightness Decrease, todas        31%
    BLDCNT=0x00c2  efecto 3, solo BG1                            8%
    BLDCNT=0x00bf  efecto 2 = Brightness Increase, todas         6%

con `BLDALPHA=0x0808` (EVA=8, EVB=8). Leccion: "este juego nunca usa X"
solo se puede afirmar de lo que se midio.

**Como se consigue el pixel de abajo.** El compositor pinta de atras hacia
adelante, cada capa pisando lo que ya estaba. Entonces guardar el valor
anterior en CADA escritura deja, al terminar, exactamente el segundo de
arriba: el ultimo que se piso es el que estaba debajo del que gano. No
hace falta ordenar nada ni recordar mas de un nivel. Se escribe en los dos
lugares que componen -- `composite_bg_layer()` y `obj_render_sprite_ex()`,
que gana dos parametros nullables.

**La formula.** GBATEK: `I = MIN(31, I_1st*EVA + I_2nd*EVB)` con EVA/EVB
en dieciseisavos. La division por 16 va DESPUES de sumar los dos terminos,
no en cada uno por separado: `(31*8 + 31*8)/16 = 31` contra
`31*8/16 + 31*8/16 = 30`, un tono perdido en todos los claros al 50%. El
primer borrador lo tenia al reves. Se corrigio verificando contra las dos
implementaciones de referencia que este proyecto ya usa como autoridad:
mGBA (`_mix`) y NanoBoyAdvance (`blend`), que dividen despues de sumar.

**LO QUE NO SE PUEDE AFIRMAR, Y ES LA PARTE IMPORTANTE DE ESTA ENTRADA.**
Con el efecto implementado, el framebuffer del juego **no cambia ni un
pixel**. Medido aislando el efecto (mismo binario, con la rama de alpha
anulada y sin anular, 4 frames comparados): 0 de 38400 pixeles de
diferencia.

La causa esta medida, no supuesta. GBATEK pide DOS condiciones: que la
capa de arriba sea 1st target Y que la de justo abajo sea 2nd target. En
el frame 2400:

    BG1 sobre BG2: 3739      OBJ sobre BG2: 1471
    BG1 sobre BD:   736      OBJ sobre OBJ:  156
    BG0 sobre BG2: 9566      BG2 sobre BD: 22211
    BG0 sobre BG1:  521
    -> BG1 sobre OBJ: CERO

y el motivo de que sea cero: **BG1 tiene prioridad 2 y los 11 sprites
habilitados tambien tienen prioridad 2**. A igual prioridad el sprite gana
sobre cualquier fondo (GBATEK), asi que BG1 nunca puede quedar encima de
un OBJ. Tampoco hay sprites en modo semi-transparente (todos modo 0), que
seria la otra via por la que el hardware fuerza un alpha. Muestreado cada
50 frames en todo el rango donde BLDCNT pide alpha (1780-3200): siempre
cero coincidencias.

O sea: **el juego configura un alpha que su propia geometria de capas no
puede disparar.** Eso es perfectamente posible -- un registro que quedo
seteado y no aplica -- pero NO esta verificado contra hardware real. Si
nuestra regla de empate o nuestras prioridades estuvieran mal, el hardware
podria mostrar una mezcla que nosotros no. Queda como la pregunta abierta
de esta entrada, y se cierra comparando contra BizHawk con la misma
partida y el mismo input.

Lo que si se verifico: la formula (6 casos contra GBATEK, incluido el de
saturacion y el que distingue dividir antes de dividir despues), las dos
condiciones de capa, la mascara de ventanas, y la contabilidad del pixel
de abajo de punta a punta en el compositor (un sprite dibujado debajo de
BG1 produce la mezcla; el mismo BG1 sobre el backdrop queda opaco).

**Subproducto: un test que pasaba por accidente.** Al armar el escenario
de alpha en `test_compositor.c` el sprite le ganaba a un fondo de
prioridad mayor. La causa no tenia nada que ver con el alpha: `clear_all()`
dejaba los 128 slots de OAM en cero, y una entrada de OAM en cero **no es
"no hay sprite"** -- es un sprite valido en (0,0), tile 0, prioridad 0.
Habia 127 sprites fantasma encimados en la esquina. Los escenarios que ya
existian pasaban igual porque sus sprites dibujaban exactamente lo mismo
que los fantasmas. Ahora `clear_all()` los deshabilita (attr0 bit9), y
cada escenario prueba lo que dice que prueba.
## 2026-12-09 — Android: compila y se empaqueta, SIN Gradle

**Decision:** el build de Android vive en `android/`, con su propio
`CMakeLists.txt`, y el APK lo arma `tools/android/build_apk.py` llamando
directo a las herramientas del SDK. **No se usa Gradle.**

**Por que sin Gradle.** Esta maquina tiene JDK 23. El plugin de Android
para Gradle es muy exigente con la version de JDK, y los que soportan 23
son recientes y arrastran su propia cadena de descargas (el wrapper, la
distribucion de Gradle, el plugin, sus dependencias). El `sdkmanager` que
trae este SDK YA no corre con Java 23 -- muere con
`NoClassDefFoundError: javax/xml/bind/annotation/XmlSchema`, porque ese
paquete se saco del JDK en Java 11. Es la misma clase de problema
esperando mas adelante.

Y lo que hace Gradle para un APK de una sola actividad son seis pasos con
herramientas que YA estan en `build-tools`:

    1. cmake + ninja con el toolchain del NDK  -> libmain.so, libSDL2.so
    2. aapt2 link                              -> APK base con el manifest
    3. javac contra android.jar                -> .class
    4. d8                                      -> classes.dex
    5. meter dex y .so en el zip
    6. zipalign + apksigner

Hacerlos a mano los deja a la vista y reproducibles (CLAUDE.md:
"preferir scripts reproducibles en tools/"), sin red en tiempo de build y
sin versiones que negociar. Cuando algo falla, el error es del paso que
fallo. Si algun dia hace falta Gradle (para publicar en Play, por
ejemplo), este script sigue siendo la documentacion ejecutable de que
produce el APK.

**SDL2 compartida, no estatica** (al reves que en escritorio): la
actividad Java hace `System.loadLibrary("SDL2")` y despues llama por JNI
a simbolos que tienen que estar EN esa libreria. Con SDL metido dentro de
`libmain.so`, Java no los encuentra.

**El punto de entrada.** En Android el proceso arranca por Java, y SDL
llama a `SDL_main`. `main_play.c` paso a exponer `sims_main()`, y cada
plataforma pone su entrada: escritorio un `main()` al final del mismo
archivo (bajo `#ifndef SIMS_NO_MAIN`), Android
`src/platform/android_entry.c`. Asi el `#ifdef __ANDROID__` queda dentro
de `src/platform/`, que es donde CLAUDE.md (principio 4) lo quiere, y
`main_play.c` no sabe en que plataforma corre.

**stdout y stderr van a logcat.** En Android los dos descriptores de un
proceso de app van a la nada: nadie los lee. TODO el runtime diagnostica
con `fprintf(stderr, ...)` -- las rutas de configuracion, los avisos del
motor de mods, "esta direccion no esta lifteada". Sin redirigirlos, el
primer arranque que falle seria una pantalla negra sin una sola pista.
`android_entry.c` los reemplaza por un pipe y un hilo que manda cada
linea a logcat, asi `adb logcat -s sims` muestra lo mismo que la consola
en escritorio, sin tocar una linea del runtime.

**Donde esta la ROM, y la decision de diciembre que pago sola.** La app
no puede traer la ROM (es del usuario, principio 5). La actividad Java le
pasa como `argv[1]` la ruta dentro del directorio privado de la app
(`getExternalFilesDir`), que no necesita NINGUN permiso y que adb puede
escribir directo. Y como la configuracion, los cheats, los mods y la
partida se derivan de la ruta de la ROM -- cambio hecho el 2026-12-09 por
un bug de rutas en Windows, no pensando en Android -- los cinco archivos
caen solos en ese directorio **sin una sola linea de codigo especifica de
Android**.

**Dos listas de fuentes, y un chequeo que las ata.** El build de Android
lista sus fuentes a mano igual que `sims_play`. El dia que alguien agregue
un `.c` a una y no a la otra, Android se queda atras en silencio.
`tools/android/verificar_fuentes.py` compara las dos y falla con el
nombre del archivo que falta; las diferencias legitimas (el punto de
entrada, y las dos fuentes que en escritorio llegan via la biblioteca
`generated_funcs`) estan declaradas con su motivo.

**Lo que esta VERIFICADO:**

- Las ~280.000 lineas de C generado compilan con el NDK r27c **sin un
  solo error ni warning**, para **x86_64** (`libmain.so` 38,4 MB) y para
  **arm64-v8a** (47,8 MB). Era el riesgo grande y no se materializo: el
  runtime no tenia ni una API no portable fuera de `src/platform/`
  (medido con grep: cero `windows.h`, cero `_WIN32`).
- El APK se arma y se firma: **44,7 MB** con una sola ABI.
- El build de escritorio sigue intacto: 146/146 tests.

**Lo que NO esta verificado, y es lo que falta:**

- **No se ejecuto todavia.** Las dos AVDs de esta maquina (Pixel 6 Pro,
  Medium Phone) apuntan a imagenes de sistema que NO estan instaladas
  (`system-images/` esta vacio), y bajarlas son ~1,5 GB mas, mas unas
  `cmdline-tools` modernas (~150 MB) porque el `sdkmanager` viejo no corre
  con Java 23.
- **El rendimiento es desconocido.** Y el emulador con GL por software no
  lo contestaria bien de todas formas: un telefono real es la medicion
  que vale.
- **No hay controles tactiles.** Sin teclado, la app arranca y se ve pero
  no se juega. Es el siguiente trabajo, y es de diseno, no de
  portabilidad.
## 2026-12-09 — Android CORRIENDO en un telefono real, a velocidad plena

**Verificado en un Samsung Galaxy S25 (SM-S938B), Android 17, arm64-v8a,
conectado por depuracion USB.** La app se instala, arranca, carga la
partida real del usuario y se juega.

**Rendimiento, que era la pregunta que no se podia contestar sin medir:**

    pantalla de titulo   59,5 - 59,9 fps
    dentro del juego     57,8 - 58,9 fps   (promedio ~58,5)

El GBA real corre a **59,7275 Hz**, asi que dentro del juego esta a ~98%
del ritmo nominal. En la practica es velocidad plena. **Lo que NO esta
medido es si ese 2% que falta es CPU o es el control de ritmo** (el
`SDL_Delay` del frame pacing tiene granularidad de milisegundos, y 2% de
16,7 ms son 0,3 ms). Distinguirlo pide una medicion aparte y no cambia la
conclusion practica.

**Nada de esto necesito codigo especifico de Android.** La configuracion,
los cheats, los mods y la partida se crearon solos en el directorio
privado de la app, porque sus rutas se derivan de la de la ROM -- el
cambio del 2026-12-09, hecho por un bug de rutas en Windows.

**Tres cosas que aparecieron al correrlo de verdad:**

1. **Paginas de 16 KB.** Android 17 detecto solo que las librerias no
   estaban alineadas y mostro un dialogo de "Compatibilidad de apps" al
   arrancar. No es cosmetico: Google ya lo exige para publicar, y en un
   dispositivo que arranque con paginas de 16 KB la app directamente no
   carga. El arreglo son DOS partes y hacen falta las dos: el enlazador
   (`-Wl,-z,max-page-size=16384`, en android/CMakeLists.txt) y zipalign
   (`-P 16`, en build_apk.py), porque desde Android 6 el sistema mapea
   las .so directo del APK sin extraerlas. Verificado con
   `llvm-readelf -l`: los segmentos LOAD pasaron a alineacion 0x4000.

2. **`zipalign -P` y `-p` son excluyentes**, y el `4` del final es un
   argumento posicional obligatorio (la alineacion general de las
   entradas del zip, no el tamanio de pagina). Poner `-P 16 -p 4` hace
   que zipalign imprima su ayuda y salga con error; el APK queda SIN
   FIRMAR y el sintoma despues es un `INSTALL_PARSE_FAILED_NO_CERTIFICATES`
   al instalar, que no se parece en nada a la causa.

3. **El contador de FPS en pantalla es inservible en un telefono.** Son
   3 pixeles de alto escalados, en una esquina que la barra de estado
   tapa; no se lee ni sacando una captura. Ahora `mostrar_fps` ademas lo
   IMPRIME cada 5 segundos por stderr, que en Android va a logcat. Esa
   es la unica forma practica de medir el rendimiento desde afuera, y en
   escritorio tampoco molesta.

**Como se maneja el input desde adb para probar sin controles tactiles:**
`adb shell input keyevent <codigo>` NO alcanza -- manda pulsacion y
suelta en el mismo instante y el runtime muestrea el teclado una vez por
frame, asi que la tecla se pierde entera. Con `--longpress` si llega. Es
el truco que permitio navegar titulo -> menu -> Cargar Sim -> ranura 1 ->
la casa sin tener controles todavia.

**Lo que sigue siendo cierto: sin controles tactiles no se juega.** Todo
lo de arriba se hizo inyectando teclas por USB. En el telefono solo, hoy,
la app arranca y se ve pero no responde a nada.
## 2026-12-09 — Controles tactiles y pantalla de inicio

**Decision:** tres modulos nuevos en `src/platform/`, todos sin SDL y
probados con tests: `ui_draw.c` (primitivas de dibujo sobre un lienzo
ARGB), `touch.c` (donde cae cada boton y que boton toca un dedo) y
`launcher.c` (la pantalla de inicio). La capa de SDL solo traduce eventos
y presenta.

**El lienzo de interfaz es APARTE del framebuffer del GBA.** Mide
540 filas de alto por lo que de el ancho segun la proporcion de la
ventana, y se compone encima. No se dibuja en los 240x160 del juego
porque en un telefono de 2340x1080 el juego ocupa el centro y quedan dos
franjas negras de ~340 px a cada lado: ahi van los controles, y a esa
zona no se llega en coordenadas del GBA. Ademas un boton dibujado a 240
de ancho y escalado nueve veces seria un bloque de pixeles.

Por eso se saco `SDL_RenderSetLogicalSize()`: mantenia la proporcion
solo, pero dejaba esas franjas FUERA del sistema de coordenadas. El
rectangulo del juego lo calcula ahora `ui_actualizar_tamanio()`.

**Los controles NO tapan el juego** cuando hay franjas, que es lo
contrario de lo que hace la mayoria de los emuladores en telefono. Aca el
espacio sobra y este juego tiene barras de necesidades y menus chicos que
conviene no esconder. Si la pantalla es tan cuadrada que no quedan
franjas utiles (una tablet 4:3), ahi si se dibujan encima y
semitransparentes -- es el unico caso, y mejor eso que botones que no
entran.

**La cruceta tiene las teclas mas grandes de lo que se ve.** El area
sensible se extiende en el eje perpendicular a cada brazo, asi que las
cuatro esquinas quedan cubiertas por dos brazos y se puede caminar en
diagonal. Sin ese solape hay que acertar la cruz exacta y el personaje se
traba en las esquinas, que es la queja numero uno de los controles
tactiles. El rectangulo DIBUJADO y el SENSIBLE se guardan por separado
(`dx,dy,dw,dh` contra `x,y,w,h`): el primer intento deducia la
orientacion del brazo comparando ancho con alto, y como el solape va en
el eje perpendicular, un brazo horizontal terminaba mas alto que ancho y
se dibujaba girado.

**La pantalla de inicio no duplica las opciones.** Las filas salen del
mismo modelo que el menu de ESC (`menu_row_count` / `menu_row_text` /
`menu_handle`); lo unico propio es como se ve y la fila de JUGAR. Si se
agrega una opcion al menu, aparece sola. Mantener dos listas seria la
misma trampa que obligo a escribir `tools/android/verificar_fuentes.py`.

**Tocar una fila de VALOR la cambia.** El menu de ESC distingue ENTER
(para las filas que hacen algo) de IZQUIERDA/DERECHA (para cambiar un
valor), que funciona con teclado. En una pantalla tactil solo se puede
tocar, asi que si tocar una fila de valor no hiciera nada, la mitad de
las opciones serian inalcanzables en un telefono -- y justo las que mas
se quieren tocar antes de jugar. Ahora "activar" es ENTER para las que lo
entienden y DERECHA para las de valor, y vale igual con teclado para que
las dos formas coincidan.

**SIN TECLADO NO SE MUESTRAN LAS FILAS DE ASIGNAR TECLAS.** Lo pidio el
usuario y tiene razon: en Android no hay teclado, esas filas no se pueden
completar (hay que APRETAR la tecla que se quiere asignar) y ademas no se
usan, porque ahi se juega tocando. Son 14 de 23 filas: dejarlas entierra
la configuracion que importa detras de un desplazamiento largo. Lo decide
la plataforma con `launcher_set_mostrar_teclas(!tactiles_activos())`.

**Opcion nueva `controles_tactiles`** (0 nunca, 1 siempre, 2 auto;
automatico por defecto, que consulta `SDL_GetNumTouchDevices()`). Sin esa
distincion no hay un valor que sirva para los dos lados: en un telefono
sin controles la app arranca y no responde a nada, y en una PC los
botones se dibujarian encima del juego sin que nadie los pueda usar.

**UN BUG REAL QUE ENCONTRO EL TEST DE LOS CONTROLES: L y R estaban
INVERTIDOS** en todo el runtime, desde la Fase 4. GBATEK ("Keypad Input")
pone **R en el bit 8 y L en el bit 9** -- contraintuitivo, porque en la
consola L esta a la izquierda -- y `src/runtime/input.h` los tenia al
reves. El sintoma era mudo: apretar L le llegaba al juego como R. En este
juego esos botones rotan la camara, asi que se sentia como que gira para
el lado contrario, algo que se le echa la culpa al juego.

No lo encontro nadie jugando: lo encontro `tests/platform/test_touch.c`,
que ata sus propios bits a los del runtime a proposito.
`tests/runtime/test_input.c` **no ejercitaba L ni R** -- solo A, B y
START -- que es por lo que paso un mes y medio sin que se notara. Ahora
ese test fija los diez bits uno por uno contra la tabla de GBATEK.

**Lo que esta verificado y lo que no.** Verificado: el dibujo (mirando
renders a PNG, que encontro tres defectos -- la cruceta cortada contra el
borde, los brazos horizontales girados, y los contornos redondeados con
marcas en las puntas); el acierto de cada boton y las diagonales; que los
controles no invadan el juego; que la pantalla de inicio corra de verdad
en la app y RETENGA al juego (captura de la ventana + el log, que no
llega a la linea del interprete); y que sin teclado desaparezcan
exactamente las filas de tecla.

**NO verificado: el toque real y la transicion JUGAR -> juego.** El
telefono se desconecto a mitad del trabajo, y en escritorio no se pudo
suplir: los eventos de teclado y de boton de mouse SINTETIZADOS no llegan
a SDL. Medido instrumentando el bucle de eventos -- con `SendKeys` llega
`SDL_TEXTEDITING` pero nunca `SDL_KEYDOWN` (SendKeys postea `WM_CHAR`, no
eventos de tecla), y con `keybd_event`/`mouse_event` llegan
`SDL_MOUSEMOTION` y `SDL_WINDOWEVENT` pero ningun boton ni tecla. Es una
limitacion de la inyeccion de input en Windows, no del codigo: el camino
de teclado del launcher es el MISMO que el del menu de ESC, que el
usuario ya confirmo que anda. Queda para probar en el telefono.
## 2026-12-10 — Controles tactiles PROBADOS en el telefono: tres cosas que solo aparecieron ahi

El commit anterior dejo los controles y la pantalla de inicio hechos y
testeados, pero sin probar en un telefono. Al probarlos aparecieron tres
problemas, y ninguno se habria visto de otra forma.

**1. El telefono quedo en VERTICAL.** El manifest pide `sensorLandscape`,
pero `SDLActivity` llama a `setOrientation()` por su cuenta y termina
mandando ella. La via que SDL respeta es
`SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight")`
antes de crear la ventana.

**2. En vertical los controles se dibujaban ENCIMA del juego y encimados
entre si** (SELECT sobre la cruceta, START sobre A/B). La disposicion
solo miraba las franjas LATERALES; en vertical no hay ninguna, pero sobra
muchisimo arriba y abajo -- el juego ocupa un tercio de la altura. El
usuario lo vio y pidio que fueran al negro de abajo, que es exactamente
lo correcto.

Ahora hay tres disposiciones, en orden: franjas laterales (acostado),
franja de abajo (parado), y encima del juego solo como ultimo recurso
(una tablet 4:3 donde no sobre nada). `touch_layout()` se reescribio
entera en vez de seguir parchandola: lo importante es que **START y
SELECT se reservan PRIMERO** y el resto de los botones se reparte lo que
queda. Al reves -- que era como estaba -- la cruceta se quedaba con toda
la franja y despues SELECT se dibujaba encima.

**3. La barra de estado del sistema tapaba los 185 px de arriba** (de
1080), que es justo donde caen L, R, MENU y el turbo: se veian cortados
por la mitad, y en la pantalla de inicio cortaba el titulo. Se podia
reservar un margen de ese tamanio, pero eso desperdicia un sexto de la
pantalla en escritorio para arreglar algo que solo pasa en Android. La
solucion correcta para un juego es pedir **pantalla completa en Android**
(`SDL_WINDOW_FULLSCREEN` bajo `#ifdef __ANDROID__`), que hace que
SDLActivity entre en modo inmersivo y la barra desaparezca.

**Un bug de los botones que el test encontro solo: A y B se SOLAPABAN.**
Estaban desplazados 3/5 del radio desde el centro, lo que deja la
distancia entre centros en 1,70 radios cuando hacen falta 2 -- un dedo
apoyado entre los dos apretaba A y B A LA VEZ. Con 4/5 la distancia es
2,26 radios. No es cosmetico: mandar dos botones con un dedo es un bug de
jugabilidad.

**Y el test que lo encontro cambio de forma.** El primero comparaba
rectangulos, y eso no sirve: las zonas redondas se tocan por la CAJA sin
tocarse de verdad, asi que o deja pasar solapes reales o inventa los que
no existen. Ahora **barre la pantalla punto por punto** y verifica que
un dedo nunca active una combinacion prohibida (A+B, L+R,
START+SELECT, arriba+abajo, izquierda+derecha, o un boton de juego junto
con una accion del emulador). Las diagonales de la cruceta son la unica
combinacion permitida, y son a proposito. Eso prueba lo unico que el
jugador puede notar, en vez de una propiedad geometrica que se le parece.

**Tambien: una sola escala de texto para todas las filas** de la pantalla
de inicio. La calculaba por fila, y en el telefono cada renglon salia de
un tamanio distinto ("ESCALADO NITIDO" enorme y "TAMANIO DE VENTANA"
chiquito), porque cada uno se agrandaba hasta llenar su propio ancho.

**VERIFICADO EN EL TELEFONO (Galaxy S25, Android 17), tocando de
verdad:** la pantalla de inicio se ve entera y en horizontal; JUGAR entra
al juego; START pasa del titulo al menu; la cruceta mueve la seleccion; A
elige y carga la partida real del usuario; y se juega a 59-60 fps con los
controles en las franjas negras sin tapar nada.
## 2026-12-10 (cont.) — Botones mas grandes y cruceta de 8 direcciones

Pedido del usuario despues de probar los controles en el telefono.

**Diagonales VISIBLES.** Antes existian pero eran invisibles: salian de
agrandar el area sensible de cada brazo hasta que se solaparan en las
esquinas. Funcionaba, pero nadie puede adivinar que el hueco entre dos
brazos camina en diagonal -- y un control tactil no tiene relieve, asi
que lo que no se dibuja no existe para quien lo usa.

Ahora la cruceta es una cuadricula de 3x3 donde las cuatro esquinas son
celdas propias que mandan las dos teclas de su diagonal. Con eso **ya no
hace falta ningun solape**: las nueve celdas se tocan sin huecos, y el
area sensible vuelve a coincidir con la dibujada en los brazos. Las
esquinas se dibujan un poco mas chicas que su area sensible, para que la
cruz se siga leyendo como una cruz y no como un cuadrado -- pero sin
dejar huecos muertos donde el dedo pasa al girar (lo verifica el test,
recorriendo toda la cruceta punto por punto).

**Botones mas grandes:** A y B pasan de 2/3 a 5/6 de la tecla de la
cruceta, L y R de 1/2 a 2/3, y MENU/turbo quedan del tamanio de los
hombros (antes 3/4 de eso).

**Agrandarlos rompio la disposicion, y lo encontro el test, no el ojo.**
Con los radios nuevos: en vertical L se metia dentro de la cruceta y MENU
dentro de L; en horizontal MENU y el turbo se solapaban con los hombros.
Ahora los cuatro chicos (L, R, MENU, turbo) van JUNTOS y lejos de donde
caen los pulgares: en la franja libre de arriba si la hay (telefono
parado), o arriba de cada franja lateral con los atajos en el borde y los
hombros debajo (telefono acostado).

**Y un defecto visual que solo se vio renderizando:** al apretar
izquierda se encendian tambien las dos diagonales que la contienen,
porque el resaltado preguntaba "alguna de mis teclas esta apretada". Con
"todas mis teclas" la cruceta vuelve a mostrar una sola direccion.

**Verificado en el telefono:** START (mas grande) responde, y la diagonal
abajo-derecha mueve la seleccion del menu del juego.
## 2026-12-10 (cont.) — La barra de estado y el menu tactil que "no hacia nada"

Dos problemas reportados por el usuario al jugar en el telefono.

**1. Una barra con el nombre de la app tapaba el 10% de arriba.** La
causa no era Android: era un bug nuestro. `menu_apply_live()` comparaba
el estado REAL de la ventana (pantalla completa, puesta asi al crearla en
Android) contra la opcion de configuracion "pantalla completa" -- que
vale "no" por defecto -- y, al no coincidir, APAGABA la pantalla
completa. O sea que la barra volvia en cuanto se tocaba cualquier opcion
del menu.

En Android la ventana es siempre toda la pantalla y su tamanio lo decide
el sistema, asi que ese bloque entero no tiene nada que manejar ahi y
queda bajo `#ifndef __ANDROID__`. El `#ifdef` encierra SOLO ese bloque:
el primer intento puso un `return` arriba de la funcion y de paso se
saltaba el filtro de escalado y la latencia de audio, que en Android si
hacen falta.

Y las dos filas que lo provocaban (TAMANIO DE VENTANA y PANTALLA
COMPLETA) ahora no se muestran cuando se juega con el dedo: no significan
nada en un telefono.

**2. El menu tactil no hacia nada.** Era cierto y la causa es de fondo:
el menu de ESC dibujaba un panel compacto DENTRO del framebuffer de
240x160 y solo entendia teclado. En un telefono eso es inservible por
partida doble -- no hay teclado con que moverse, y a esa escala las filas
quedan de tres pixeles de alto. Abrirlo dejaba el juego congelado sin
forma de volver.

**El arreglo no fue agregarle toque a ese menu, sino borrarlo.** La
pantalla de inicio ya sabia mostrar ESAS MISMAS filas en grande y
responder al dedo, asi que ahora sirve para los dos momentos
(`LauncherModo`): en INICIO el boton de arriba dice JUGAR, en PAUSA dice
VOLVER AL JUEGO y el fondo va semitransparente para dejar ver la partida
detenida. Mantener dos interfaces para el mismo modelo de opciones es la
clase de duplicacion que siempre termina desincronizada.

Se borraron `menu_render()` y el dibujo de `menu.c` (unos 80 renglones).
Lo que queda ahi es el MODELO: que filas hay, que dice cada una y que
hace cada accion -- que es lo que las dos pantallas comparten y lo que
los tests de `menu.c` siguen cubriendo.

**Un detalle que importa y es facil de errar:** cancelar (ESC) en PAUSA
vuelve al juego, pero en la pantalla de INICIO sale de la app.
Confundirlos seria cerrarle la partida a alguien que aprieta ESC. Lo fija
un test.
## 2026-12-10 (cont.) — Dos bugs del toque que solo aparecen en Android

Probando el menu de pausa en el telefono aparecieron dos defectos reales
del manejo de toque. Ninguno se puede ver en escritorio, porque los dos
son consecuencia de como Android entrega los eventos.

**1. CADA TOQUE CONTABA DOBLE.** Android manda DOS eventos por cada
toque: el de dedo y uno de raton SINTETIZADO a partir de el, para que
las apps viejas que solo entienden raton sigan andando. El bucle de la
pantalla de opciones atendia los dos, asi que un solo toque en
"velocidad del turbo" lo movia de 4X a 6X en vez de a 5X. Medido asi,
tocando una fila una sola vez y mirando cuanto cambiaba.

SDL marca los sintetizados con `SDL_TOUCH_MOUSEID`, y ahora se ignoran
(`es_raton_sintetizado()`). El raton de verdad sigue andando en
escritorio, que es para lo que estaba ese camino.

**2. EL BOTON DE MENU ABRIA UNA DE CADA DOS VECES.** La accion se
decidia MUESTREANDO que dedos habia al terminar de leer los eventos del
frame. Un toque corto puede entrar y salir de la cola DENTRO del mismo
frame -- llegan el apoyar y el levantar juntos -- y entonces al muestrear
no hay ningun dedo y la accion se pierde entera.

Ahora el menu se dispara con el EVENTO de apoyar el dedo, que no se puede
perder. Los botones del juego (cruceta, A/B, hombros) siguen por
muestreo, que es lo correcto para algo que se sostiene: ahi lo que
importa es si el dedo esta puesto, no cuando se apoyo.

**Y el contador de FPS mentia despues de una pausa.** Promedia sobre un
segundo de reloj de PARED, y ese segundo incluia el rato que el menu
estuvo abierto: marcaba 3,9 fps al volver al juego. Se reinicia la
ventana de medicion al salir del menu -- y tambien el reloj del proximo
frame, porque si no el control de ritmo cree que se atraso todo lo que
duro la pausa y el juego sale corriendo para recuperar un tiempo que
nunca tuvo que simular.

**Verificado en el telefono:** un toque en una fila la mueve UN paso; el
boton de MENU abre las tres veces de tres y VOLVER AL JUEGO devuelve al
juego; y el FPS al volver marca 59,6-59,9 en vez de 3,9.

## 2026-12-10 (cont.) — Publicar en GitHub: qué sube, qué no, y por qué los binarios no van al repo

Pedido del usuario: subir el proyecto a un repositorio **público**, con un
README, y dejar el `.exe` y el `.apk` para descargar.

### Qué se auditó antes de subir

El riesgo no es el repo de hoy, es la **historia**: en un repo público queda
expuesto todo commit que alguna vez existió. Se revisó, no se supuso:

- **Archivos prohibidos en toda la historia** (`git log --all --diff-filter=A`
  filtrado por `rom/`, `generated/`, `traces/`, `.gba`, `.sav`, `.ips`,
  `.apk`, `.exe`, `.bin`): lo único que apareció fueron los dos `.gitkeep`
  de `rom/` y `generated/`. El `.gitignore` hizo su trabajo desde el primer
  commit.
- **Blobs grandes de la historia**: el más grande es `docs/DECISIONS.md`.
  No hay un solo binario.
- **Bytes de ROM en archivos de texto rastreados** (tiras de 16+ pares hex):
  cero coincidencias.
- **Desensamblado del juego en `docs/`**: 7 líneas, en una sola explicación
  (el auto-parche de `0300004C`). Comentario de análisis, no un listado.
- **`symbols/functions.csv`**: direcciones, tamaños y modo ARM/Thumb, con
  nombres `FUN_<dirección>` genéricos. El único nombre propio es
  `_user_irq_handler`, que lo pusimos nosotros. **Nada copiado de la decomp
  matching de terceros** (ver `reference_tsbodp`): se usó solo para
  *verificar* nuestros límites, nunca como fuente de nombres.
- **Datos personales en archivos rastreados** (usuario de Windows, correo,
  rutas absolutas): cero. Las rutas que aparecen son genéricas
  (`C:\ruta\a\...`) o ya estaban anonimizadas (`C:/Users/.../BizHawk/...`).

### Decisión: el código fuente sube entero; los binarios van a Releases

**El repositorio no cambia de contenido.** Los 392 archivos rastreados son
obra propia: runtime, lifter, herramientas, tests y documentación. Se agregan
solo `README.md` y `LICENSE`.

**Los binarios NO se commitean**, y no es por tamaño. `sims_play.exe`
(10,9 MB en Release) y el `libmain.so` del APK (50 MB) son las ~280.000 líneas
de C traducido de la ROM **ya compiladas**: son el principio 5 de `CLAUDE.md`
en forma binaria. Van **adjuntos a un GitHub Release**, que es un mecanismo
aparte del repositorio:

- no entran en la historia de git, así que no engordan el clon de nadie para
  siempre;
- se pueden **borrar** sin reescribir la historia, que es exactamente la
  propiedad que se quiere tener si alguna vez hay que bajarlos;
- no chocan con los límites de GitHub (100 MB por archivo en el repo; los
  assets de un Release llegan a 2 GB).

Se agregó `dist/` al `.gitignore` como lugar de armado, con un
`SHA256SUMS.txt` para que una descarga se pueda verificar.

**Lo que sí se dice en voz alta en el README:** el `.exe` y el `.apk` no
traen la ROM (medido: 0 de 20 fragmentos de 64 bytes de la ROM aparecen
dentro del `.exe`; el APK tiene 8 entradas y ninguna es la ROM), y no sirven
sin una copia propia del juego. Pero el **código traducido sí está adentro**,
y eso es una obra derivada del programa original. Es la misma postura que
toman los recomps del ambiente (*Zelda 64: Recompiled* y compañía) y la misma
que recibe reclamos cuando el titular de los derechos se da cuenta. Es
decisión del usuario, tomada con ese dato a la vista; el repositorio de
código, por su lado, queda limpio porque `generated/` nunca se commitea: lo
que se publica es la **herramienta** que produce la traducción, no la
traducción.

### Licencia: MIT, con el alcance escrito aparte

MIT para el código propio. Lo importante no es la elección (es la habitual en
el ambiente) sino el párrafo que se le agregó debajo: una licencia solo puede
cubrir lo que es de uno. El `LICENSE` dice explícitamente que **no** cubre
nada que venga de la ROM — ni el código del juego, ni el C que el traductor
produce a partir de él, ni gráficos, sonidos, paletas o texto. Sin ese
párrafo, un `LICENSE` MIT suelto arriba de un recomp da a entender que se
está licenciando el juego, que es justo lo que no se puede hacer.

### Alternativas descartadas

- **Subir los binarios al repo** (o con Git LFS): entierra código traducido
  de la ROM en la historia de git, donde borrarlo exige reescribirla.
- **No publicar binarios** y dejar solo el camino de compilar desde cero:
  más limpio legalmente, pero ese camino pide Ghidra y una corrida de
  análisis de horas. El usuario pidió los binarios sabiendo el riesgo.
- **Publicar el build de Debug** (el que el usuario venía jugando, ya
  verificado en su máquina): se descartó a favor de compilar Release y
  **validarlo**, no asumirlo (ver abajo). Pesa menos de la mitad (10,9 MB
  contra 24,6 MB).

### Hallazgo: `-O2` destapó una corrupción de pila en un test

Compilar en Release no era trámite: optimizar 280.000 líneas de C generado por
una máquina es justo donde aparece el comportamiento indefinido que en Debug
pasa desapercibido. Por eso el binario de Release se pasó por los 148 tests
antes de publicarlo — y **uno se cayó con SIGSEGV**.

No era el código traducido: era el **modelo de referencia del propio test**.
En `test_func_0801155c.c`, `compute_expected()` escribe hasta `max_entries`
entradas, y el caso de overflow real (`param=-600`, `bound1=67`) pasa
`cap=72`... en un `int32_t expect_table[64]`. Escribía 67 en 64 y pisaba la
pila del test. En Debug caía en relleno y el test pasaba **de casualidad**;
con `-O2` el armado de la pila cambia y el proceso se muere.

Arreglado con un tope (`EXPECT_TABLE_MAX`) y, más importante, un chequeo de
`cap` contra ese tope que convierte el caso en un **fallo visible** en vez de
en corrupción silenciosa. 148/148 en Debug y en Release.

**Lección**: un test que pasa en una sola configuración no está verificado,
está sin contradecir. Una suite entera que nunca se corrió con optimizaciones
puede tener comportamiento indefinido escondido en los tests mismos, y ahí el
síntoma aparece lejos de la causa (acá, en un binario que se iba a publicar).
