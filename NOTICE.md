# Alcance de la licencia

La licencia [MIT](LICENSE) de este repositorio cubre **únicamente el código
propio**: el runtime de hardware (`src/`), el traductor y las herramientas
(`tools/`), los tests (`tests/`) y la documentación (`docs/`). Todo eso es obra
original de sus autores.

**No cubre — ni puede cubrir — nada que provenga de la ROM de *The Sims:
Bustin' Out* (Game Boy Advance):**

- el código original del juego;
- el C que el traductor produce a partir de ese código (lo que termina en
  `generated/`, que por eso nunca se commitea);
- los gráficos, sonidos, paletas y texto del juego.

Esos derechos son de sus titulares y este proyecto no los distribuye ni los
licencia. Para usar cualquier cosa de acá hace falta una copia legítima propia
del juego; el SHA-1 que esperan los scripts está en
[`docs/HARDWARE.md`](docs/HARDWARE.md).

Una licencia solo puede cubrir lo que es de uno. Este archivo existe para que
el `LICENSE` MIT de arriba no dé a entender que se está licenciando el juego,
que es justamente lo que no se puede hacer.

## Los binarios publicados

Los archivos adjuntos a los [Releases](../../releases) (`sims_play.exe`,
`sims.apk`) **no contienen la ROM** ni sus gráficos, sonidos o texto, y no
funcionan sin una copia propia del juego. Sí contienen el **código traducido**
de la ROM ya compilado, que es una obra derivada del programa original: se
publican con ese dato a la vista.

## Terceros

- **SDL2** se descarga durante el build y no está incluido en este
  repositorio. Tiene su propia licencia (zlib).
- **Ghidra** (usado para el análisis estático) es software aparte, con su
  propia licencia (Apache 2.0). No se redistribuye nada de él.

---

*The Sims* es propiedad de Electronic Arts; el juego original es de Maxis y
Griptonite Games. Este proyecto no tiene ninguna relación con ellos ni está
avalado por ellos: es un trabajo de ingeniería inversa, hecho por interés
técnico y de preservación.
