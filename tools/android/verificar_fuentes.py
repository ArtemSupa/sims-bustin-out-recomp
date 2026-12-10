#!/usr/bin/env python3
"""Chequea que android/CMakeLists.txt y el target sims_play compilen las
MISMAS fuentes de src/.

POR QUE EXISTE. El build de Android lista sus fuentes a mano, igual que
el de escritorio, y son dos listas separadas. El dia que alguien agregue
un `src/runtime/loquesea.c` al build de escritorio y se olvide del otro,
Android va a fallar al linkear -- en el mejor caso. En el peor va a
linkear igual (si el simbolo no se usa en el camino que se prueba) y
quedarse en silencio atras del build de escritorio, que es la clase de
desincronizacion que no se nota hasta que alguien prueba la app meses
despues.

Un chequeo que compara las dos listas cuesta nada y convierte eso en un
error inmediato con el nombre del archivo que falta.

Se permiten diferencias DECLARADAS: cada plataforma tiene su punto de
entrada, y Android necesita dos fuentes que el escritorio saca de otro
lado. Van abajo con el motivo, para que una diferencia nueva tenga que
justificarse en vez de colarse.

Uso:
    python tools/android/verificar_fuentes.py
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# Diferencias esperadas, con su motivo. Clave: ruta relativa al repo.
SOLO_ANDROID = {
    "src/platform/android_entry.c":
        "el punto de entrada de Android (SDL_main); en escritorio es el "
        "main() de main_play.c",
    "src/runtime/interp.c":
        "el interprete de respaldo; en escritorio lo arrastra la "
        "biblioteca generated_funcs, que Android no usa (compila los .c "
        "generados directo)",
    "src/runtime/stack_balance.c":
        "idem interp.c: viene de generated_funcs en escritorio",
}
SOLO_ESCRITORIO: dict[str, str] = {}


def fuentes_de_sims_play() -> set[str]:
    texto = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    m = re.search(r"add_executable\(sims_play\s*(.*?)\n\s*\)", texto, re.S)
    if not m:
        raise SystemExit("No se encontro add_executable(sims_play ...) en "
                         "CMakeLists.txt")
    return {l.strip() for l in m.group(1).splitlines()
            if l.strip() and not l.strip().startswith("#")}


def fuentes_de_android() -> set[str]:
    texto = (ROOT / "android" / "CMakeLists.txt").read_text(encoding="utf-8")
    m = re.search(r"add_library\(main SHARED\s*(.*?)\n\)", texto, re.S)
    if not m:
        raise SystemExit("No se encontro add_library(main SHARED ...) en "
                         "android/CMakeLists.txt")
    fuentes = set()
    for linea in m.group(1).splitlines():
        linea = linea.strip()
        if not linea or linea.startswith("#"):
            continue
        if "${GENERATED_SOURCES}" in linea:
            continue  # el glob de generated/, que escritorio toma por otra via
        fuentes.add(linea.replace("${REPO_ROOT}/", ""))
    return fuentes


def main() -> int:
    escritorio = fuentes_de_sims_play()
    android = fuentes_de_android()

    faltan_en_android = escritorio - android - set(SOLO_ESCRITORIO)
    faltan_en_escritorio = android - escritorio - set(SOLO_ANDROID)

    problemas = 0
    for f in sorted(faltan_en_android):
        print(f"FALTA en android/CMakeLists.txt: {f}")
        problemas += 1
    for f in sorted(faltan_en_escritorio):
        print(f"FALTA en sims_play (o declarar como solo-Android): {f}")
        problemas += 1

    if problemas:
        print()
        print(f"{problemas} fuente(s) desincronizada(s). Si la diferencia es "
              f"a proposito, agregarla a SOLO_ANDROID/SOLO_ESCRITORIO en "
              f"este script CON EL MOTIVO.")
        return 1

    comunes = len(escritorio & android)
    print(f"OK: las dos plataformas compilan las mismas {comunes} fuentes de "
          f"src/, mas {len(SOLO_ANDROID)} declarada(s) como solo-Android.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
