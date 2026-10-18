# tests/runtime/

Tests para `src/runtime/` y para las funciones que genera el lifter
(`tools/lifter/`).

## Tests de funciones lifteadas

`generated/` nunca se commitea (contiene código derivado de la ROM, ver
CLAUDE.md principio 5), así que antes de poder correr un test como
`test_func_08000288.c` hay que regenerar el `.c` correspondiente:

```sh
python tools/lifter/lift.py --function 08000288
```

CMake detecta automáticamente si el archivo generado existe y agrega el
target de test solo en ese caso (si no existe, la configuración muestra un
aviso y sigue sin ese test, no falla).

## Dobles de prueba

- `mem_test_double.c`: implementación de `src/runtime/bus.h` que es un
  arreglo plano cubriendo el rango de EWRAM. Para las funciones lifteadas
  que acceden memoria. **No es el runtime real** (eso es Fase 4).
- `dispatch_stub.c`: implementación de `src/runtime/dispatch.h` que aborta
  si se llega a llamar — las funciones lifteadas hasta ahora no hacen
  saltos indirectos, así que si esto se dispara es señal de que falta
  cubrir ese caso.
