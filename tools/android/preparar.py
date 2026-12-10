#!/usr/bin/env python3
"""Deja el entorno listo para compilar la app de Android.

Hace tres cosas, todas idempotentes (se puede correr de nuevo sin romper
nada):

  1. Encuentra el SDK y el NDK, y dice exactamente que falta si falta.
  2. Baja el codigo fuente de SDL2 a android/third_party/SDL2 -- la MISMA
     version que usa el build de escritorio, leida de CMakeLists.txt para
     que no se puedan desincronizar.
  3. Copia las clases Java de SDL (org.libsdl.app) desde ese fuente a
     donde las espera el build del APK.

POR QUE UN PASO APARTE Y NO FetchContent COMO EN ESCRITORIO: el build de
Android lo dispara tools/android/build_apk.py, que puede correr sin red.
Una descarga en medio de la compilacion es una fuente de fallos
intermitentes cuyo mensaje de error no se parece en nada a la causa.
Bajarlo aparte, una vez, es explicito y cacheado.

NADA DE ESTO SE COMMITEA: android/third_party/ es codigo de terceros y
esta en .gitignore, igual que generated/.

Uso:
    python tools/android/preparar.py
"""

from __future__ import annotations

import os
import re
import shutil
import sys
import tarfile
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ANDROID_DIR = ROOT / "android"
THIRD_PARTY = ANDROID_DIR / "third_party"
SDL_DIR = THIRD_PARTY / "SDL2"
JAVA_OUT = ANDROID_DIR / "java"


def sdl_version_del_build_de_escritorio() -> str:
    """Lee la version de SDL2 del CMakeLists de la raiz.

    Asi no hay dos numeros que mantener: si alguien sube SDL en
    escritorio, Android lo sigue solo. Dos versiones distintas darian
    bugs que solo pasan en una plataforma, que es la peor clase.
    """
    texto = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    m = re.search(r"release-(\d+\.\d+\.\d+)/SDL2-(\d+\.\d+\.\d+)\.tar\.gz", texto)
    if not m:
        raise SystemExit(
            "No se pudo leer la version de SDL2 de CMakeLists.txt. "
            "Cambio la URL de FetchContent?")
    if m.group(1) != m.group(2):
        raise SystemExit(f"CMakeLists.txt tiene dos versiones de SDL2 distintas: "
                         f"{m.group(1)} y {m.group(2)}")
    return m.group(1)


def encontrar_sdk() -> Path:
    for var in ("ANDROID_SDK_ROOT", "ANDROID_HOME"):
        v = os.environ.get(var)
        if v and Path(v).is_dir():
            return Path(v)
    candidatos = [
        Path(os.environ.get("LOCALAPPDATA", "")) / "Android" / "Sdk",
        Path.home() / "AppData" / "Local" / "Android" / "Sdk",
        Path.home() / "Android" / "Sdk",
        Path.home() / "Library" / "Android" / "sdk",
    ]
    for c in candidatos:
        if c.is_dir():
            return c
    raise SystemExit(
        "No se encontro el SDK de Android. Poner ANDROID_SDK_ROOT o "
        "instalarlo con Android Studio.")


def encontrar_ndk(sdk: Path) -> Path:
    v = os.environ.get("ANDROID_NDK_HOME")
    if v and Path(v).is_dir():
        return Path(v)
    ndks = sorted((sdk / "ndk").glob("*")) if (sdk / "ndk").is_dir() else []
    ndks = [n for n in ndks if (n / "build" / "cmake" / "android.toolchain.cmake").exists()]
    if not ndks:
        raise SystemExit(
            f"No hay NDK en {sdk / 'ndk'}.\n"
            "Bajarlo (unos 745 MB) con:\n"
            "  curl -L -o ndk.zip https://dl.google.com/android/repository/"
            "android-ndk-r27c-windows.zip\n"
            f"y descomprimirlo dentro de {sdk / 'ndk'}")
    return ndks[-1]


def bajar_sdl(version: str) -> None:
    if (SDL_DIR / "CMakeLists.txt").exists():
        print(f"  SDL2 ya esta en {SDL_DIR}")
        return
    url = (f"https://github.com/libsdl-org/SDL/releases/download/"
           f"release-{version}/SDL2-{version}.tar.gz")
    THIRD_PARTY.mkdir(parents=True, exist_ok=True)
    tgz = THIRD_PARTY / f"SDL2-{version}.tar.gz"
    print(f"  bajando {url} ...")
    urllib.request.urlretrieve(url, tgz)
    print(f"  descomprimiendo ...")
    with tarfile.open(tgz) as tf:
        tf.extractall(THIRD_PARTY)
    extraido = THIRD_PARTY / f"SDL2-{version}"
    if SDL_DIR.exists():
        shutil.rmtree(SDL_DIR)
    extraido.rename(SDL_DIR)
    tgz.unlink()
    print(f"  SDL2 {version} en {SDL_DIR}")


def copiar_java_de_sdl() -> int:
    """Las clases org.libsdl.app, que son la mitad Java de SDL.

    Vienen dentro del tarball de SDL (android-project/). Se copian en vez
    de compilarlas desde ahi para que el build del APK tenga un solo
    directorio de fuentes Java y no dependa del layout interno de SDL.
    """
    origen = SDL_DIR / "android-project" / "app" / "src" / "main" / "java"
    if not origen.is_dir():
        raise SystemExit(f"El tarball de SDL no trae {origen}")
    destino = JAVA_OUT / "org" / "libsdl" / "app"
    if destino.exists():
        shutil.rmtree(destino)
    destino.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(origen / "org" / "libsdl" / "app", destino)
    n = len(list(destino.glob("*.java")))
    print(f"  {n} clases de org.libsdl.app copiadas a {destino}")
    return n


def main() -> int:
    print("Preparando el build de Android")
    sdk = encontrar_sdk()
    print(f"  SDK: {sdk}")
    ndk = encontrar_ndk(sdk)
    print(f"  NDK: {ndk}")

    plataformas = sorted((sdk / "platforms").glob("android-*"))
    if not plataformas:
        raise SystemExit(f"No hay ninguna plataforma en {sdk / 'platforms'}")
    print(f"  plataformas: {', '.join(p.name for p in plataformas)}")

    build_tools = sorted((sdk / "build-tools").glob("*"))
    if not build_tools:
        raise SystemExit(f"No hay build-tools en {sdk / 'build-tools'}")
    print(f"  build-tools: {', '.join(p.name for p in build_tools)}")

    version = sdl_version_del_build_de_escritorio()
    print(f"  SDL2 {version} (la misma que el build de escritorio)")
    bajar_sdl(version)
    copiar_java_de_sdl()

    print()
    print("Listo. Siguiente paso:")
    print("    python tools/android/build_apk.py")
    return 0


if __name__ == "__main__":
    sys.exit(main())
