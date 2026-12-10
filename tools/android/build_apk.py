#!/usr/bin/env python3
"""Compila la app de Android y arma un APK instalable.

POR QUE SIN GRADLE. Gradle + el plugin de Android son muy exigentes con
la version de JDK: este entorno tiene Java 23, y los plugins de Android
que andan con JDK 23 son recientes y arrastran su propia cadena de
descargas (el wrapper, la distribucion, el plugin, sus dependencias).
Encima el `sdkmanager` viejo que trae este SDK ya NO corre con Java 23
(quitaron javax.xml.bind), que es la misma clase de problema.

Todo lo que hace Gradle para un APK de una sola actividad son seis pasos
con herramientas que YA estan en build-tools, y hacerlos a mano los deja
a la vista y reproducibles, que es lo que pide CLAUDE.md. Sin red, sin
versiones que negociar, y cuando algo falla el error es del paso que
fallo y no de una capa de build.

Los seis pasos:
    1. cmake + ninja con el toolchain del NDK -> libmain.so y libSDL2.so
    2. aapt2 link                             -> APK base con el manifest
    3. javac contra android.jar               -> .class
    4. d8                                     -> classes.dex
    5. meter dex y .so en el zip del APK
    6. zipalign + apksigner (keystore de debug generada al vuelo)

Uso:
    python tools/android/build_apk.py                  # x86_64 (emulador)
    python tools/android/build_apk.py --abi arm64-v8a  # telefono real
    python tools/android/build_apk.py --abi todos      # las dos
    python tools/android/build_apk.py --instalar       # ademas lo instala
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from preparar import encontrar_ndk, encontrar_sdk  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ANDROID_DIR = ROOT / "android"
BUILD_DIR = ANDROID_DIR / "build"
PAQUETE = "com.recomp.simsbustinout"
ABIS_VALIDAS = ("x86_64", "arm64-v8a", "armeabi-v7a", "x86")
API_NATIVA = 24


def correr(cmd: list[str], **kw) -> subprocess.CompletedProcess:
    r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True, **kw)
    if r.returncode != 0:
        print(f"FALLO: {' '.join(str(c) for c in cmd[:3])} ...", file=sys.stderr)
        if r.stdout.strip():
            print(r.stdout[-4000:], file=sys.stderr)
        if r.stderr.strip():
            print(r.stderr[-4000:], file=sys.stderr)
        raise SystemExit(1)
    return r


def exe(path: Path) -> Path:
    """En Windows las build-tools son .exe/.bat; en el resto, sin extension."""
    for cand in (path, path.with_suffix(".exe"), path.with_suffix(".bat")):
        if cand.exists():
            return cand
    raise SystemExit(f"No se encontro {path} (ni .exe ni .bat)")


def mejor_build_tools(sdk: Path) -> Path:
    def clave(p: Path):
        try:
            return tuple(int(x) for x in p.name.split("."))
        except ValueError:
            return (0,)
    versiones = sorted((sdk / "build-tools").glob("*"), key=clave)
    if not versiones:
        raise SystemExit("No hay build-tools en el SDK")
    return versiones[-1]


def mejor_android_jar(sdk: Path) -> Path:
    def clave(p: Path):
        try:
            return int(p.name.split("-")[1])
        except (IndexError, ValueError):
            return 0
    plats = sorted((sdk / "platforms").glob("android-*"), key=clave)
    plats = [p for p in plats if (p / "android.jar").exists()]
    if not plats:
        raise SystemExit("No hay ninguna plataforma con android.jar")
    return plats[-1] / "android.jar"


# ------------------------------------------------------------------
# 1. nativo
# ------------------------------------------------------------------
def compilar_nativo(sdk: Path, ndk: Path, abi: str) -> tuple[Path, Path]:
    out = BUILD_DIR / abi
    toolchain = ndk / "build" / "cmake" / "android.toolchain.cmake"
    print(f"  [{abi}] cmake ...")
    correr(["cmake", "-S", ANDROID_DIR, "-B", out, "-G", "Ninja",
            f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
            f"-DANDROID_ABI={abi}",
            f"-DANDROID_PLATFORM=android-{API_NATIVA}",
            "-DCMAKE_BUILD_TYPE=Release"])
    print(f"  [{abi}] compilando (son ~280 mil lineas, tarda) ...")
    correr(["cmake", "--build", out])
    libmain = out / "libmain.so"
    libsdl = out / "third_party" / "SDL2" / "libSDL2.so"
    for p in (libmain, libsdl):
        if not p.exists():
            raise SystemExit(f"No se genero {p}")
    mb = lambda p: p.stat().st_size / (1024 * 1024)
    print(f"  [{abi}] libmain.so {mb(libmain):.1f} MB, "
          f"libSDL2.so {mb(libsdl):.1f} MB")
    return libmain, libsdl


# ------------------------------------------------------------------
# 2-4. recursos, java, dex
# ------------------------------------------------------------------
def compilar_java(sdk: Path, bt: Path, trabajo: Path) -> Path:
    android_jar = mejor_android_jar(sdk)
    fuentes = sorted((ANDROID_DIR / "java").rglob("*.java"))
    if not fuentes:
        raise SystemExit("No hay fuentes Java. Correr tools/android/preparar.py")
    clases = trabajo / "clases"
    clases.mkdir(parents=True, exist_ok=True)
    print(f"  javac: {len(fuentes)} archivos contra {android_jar.parent.name}")
    # android.jar va en el CLASSPATH, no en el bootclasspath.
    #
    # Con -bootclasspath, javac busca TODAS las clases del nucleo ahi
    # dentro, y android.jar no trae `LambdaMetafactory` -- que es lo que
    # genera una lambda de Java 8. Las clases de SDL usan lambdas, asi
    # que la compilacion muere con "Unable to find method metafactory",
    # un error que no se parece en nada a "falta desazucarar".
    #
    # Y no hace falta: el que convierte las lambdas a algo que Android
    # entiende es d8 (por eso se le pasa --lib android.jar mas abajo), no
    # javac. Dejando android.jar solo en el classpath, javac usa el
    # nucleo del JDK para resolver el lenguaje y android.jar para las
    # clases de Android, que es el reparto correcto.
    #
    # -nowarn y -Xlint:-options: las clases de SDL son viejas y generan
    # ruido de deprecacion que no es nuestro, y sin bootclasspath javac
    # avisa de eso mismo en cada corrida.
    correr(["javac", "-nowarn", "-Xlint:-options",
            "-source", "8", "-target", "8",
            "-classpath", android_jar,
            "-d", clases, *fuentes])

    d8 = exe(bt / "d8")
    print("  d8 -> classes.dex")
    class_files = sorted(clases.rglob("*.class"))
    correr([d8, "--release", "--lib", android_jar, "--min-api", str(API_NATIVA),
            "--output", trabajo, *class_files])
    dex = trabajo / "classes.dex"
    if not dex.exists():
        raise SystemExit("d8 no genero classes.dex")
    return dex


def empaquetar_recursos(sdk: Path, bt: Path, trabajo: Path) -> Path:
    aapt2 = exe(bt / "aapt2")
    android_jar = mejor_android_jar(sdk)
    base = trabajo / "base.apk"
    print("  aapt2 link")
    # Sin directorio de recursos: la app no tiene ni iconos ni layouts
    # propios (la pantalla la dibuja SDL entera). El label sale de un
    # literal del manifest.
    correr([aapt2, "link",
            "-I", android_jar,
            "--manifest", ANDROID_DIR / "AndroidManifest.xml",
            "--min-sdk-version", str(API_NATIVA),
            "--target-sdk-version", "33",
            "--debug-mode",
            "-o", base])
    return base


# ------------------------------------------------------------------
# 5-6. armado y firma
# ------------------------------------------------------------------
def armar_apk(base: Path, dex: Path, libs: dict[str, list[Path]],
              destino: Path) -> None:
    shutil.copy(base, destino)
    print("  metiendo classes.dex y las librerias nativas")
    with zipfile.ZipFile(destino, "a", zipfile.ZIP_DEFLATED) as z:
        z.write(dex, "classes.dex")
        for abi, archivos in libs.items():
            for lib in archivos:
                # Las .so NO se comprimen y van alineadas: desde Android 6
                # el sistema las mapea directo del APK, y si estan
                # comprimidas tiene que extraerlas a disco primero.
                z.write(lib, f"lib/{abi}/{lib.name}",
                        compress_type=zipfile.ZIP_STORED)


def buscar_keytool() -> Path:
    """keytool, que NO siempre esta en el PATH aunque java si lo este.

    En esta maquina `java` y `javac` vienen de un directorio puente de
    Oracle (`Common Files/Oracle/Java/javapath`) que solo tiene cuatro
    ejecutables, y keytool no es uno. Buscarlo por PATH falla con un
    "El sistema no puede encontrar el archivo especificado" que no dice
    cual archivo.
    """
    directo = shutil.which("keytool")
    if directo:
        return Path(directo)

    candidatos: list[Path] = []
    jh = os.environ.get("JAVA_HOME")
    if jh:
        candidatos.append(Path(jh) / "bin")
    javac = shutil.which("javac")
    if javac:
        candidatos.append(Path(javac).parent)
    for base in (Path("C:/Program Files/Java"),
                 Path("C:/Program Files/Eclipse Adoptium"),
                 Path("C:/Program Files/Android/Android Studio/jbr"),
                 Path("/usr/lib/jvm")):
        if base.is_dir():
            candidatos.append(base / "bin")
            candidatos.extend(sorted(p / "bin" for p in base.iterdir() if p.is_dir()))

    for d in candidatos:
        for nombre in ("keytool", "keytool.exe"):
            p = d / nombre
            if p.exists():
                return p
    raise SystemExit(
        "No se encontro keytool (viene con cualquier JDK). Poner JAVA_HOME "
        "apuntando a un JDK, o agregar su bin/ al PATH.")


def keystore_de_debug(bt: Path, trabajo: Path) -> Path:
    ks = ANDROID_DIR / "debug.keystore"
    if ks.exists():
        return ks
    keytool = buscar_keytool()
    print(f"  generando keystore de debug con {keytool}")
    correr([keytool, "-genkeypair", "-v",
            "-keystore", ks, "-storepass", "android", "-keypass", "android",
            "-alias", "androiddebugkey", "-keyalg", "RSA", "-keysize", "2048",
            "-validity", "10000",
            "-dname", "CN=Android Debug,O=Android,C=US"])
    return ks


def firmar(bt: Path, apk: Path, trabajo: Path) -> Path:
    zipalign = exe(bt / "zipalign")
    apksigner = exe(bt / "apksigner")
    alineado = trabajo / "alineado.apk"
    print("  zipalign (paginas de 16 KB)")
    # -P 16: las .so quedan alineadas a 16 KB dentro del zip.
    #
    # Android paso de paginas de 4 KB a 16 KB. Desde Android 6 el sistema
    # mapea las librerias DIRECTO del APK sin extraerlas, asi que su
    # offset dentro del zip tiene que caer en un limite de pagina. Con 4
    # KB, un telefono moderno muestra un dialogo de "Compatibilidad de
    # apps" al arrancar (pasó de verdad, Galaxy S25 con Android 17) y en
    # un dispositivo con paginas de 16 KB la app no carga.
    #
    # Esta es la mitad del arreglo; la otra es que el enlazador alinee
    # los segmentos, en android/CMakeLists.txt. Hacen falta las dos.
    #
    # OJO con la linea de comandos: `-P` y `-p` NO se pueden combinar
    # (`-p` es el modo viejo de 4 KB), y el `4` del final NO es el
    # tamanio de pagina sino la alineacion general de las entradas del
    # zip, que es un argumento posicional obligatorio. Poner "-P 16 -p 4"
    # hace que zipalign imprima su ayuda y salga con error, y el APK
    # queda SIN FIRMAR -- el sintoma despues es un
    # INSTALL_PARSE_FAILED_NO_CERTIFICATES al instalar, que no se parece
    # en nada a la causa.
    correr([zipalign, "-f", "-P", "16", "4", apk, alineado])
    ks = keystore_de_debug(bt, trabajo)
    print("  apksigner")
    correr([apksigner, "sign",
            "--ks", ks, "--ks-pass", "pass:android",
            "--key-pass", "pass:android",
            "--min-sdk-version", str(API_NATIVA),
            "--out", apk, alineado])
    return apk


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--abi", default="x86_64",
                    help="x86_64 (emulador), arm64-v8a (telefono), o 'todos'")
    ap.add_argument("--instalar", action="store_true",
                    help="instala el APK en el dispositivo conectado (adb)")
    args = ap.parse_args()

    abis = list(ABIS_VALIDAS[:2]) if args.abi == "todos" else [args.abi]
    for a in abis:
        if a not in ABIS_VALIDAS:
            raise SystemExit(f"ABI desconocida: {a} (hay: {', '.join(ABIS_VALIDAS)}, todos)")

    sdk = encontrar_sdk()
    ndk = encontrar_ndk(sdk)
    bt = mejor_build_tools(sdk)
    print(f"SDK {sdk}")
    print(f"NDK {ndk.name}, build-tools {bt.name}")

    if not (ANDROID_DIR / "third_party" / "SDL2" / "CMakeLists.txt").exists():
        raise SystemExit("Falta SDL2. Correr: python tools/android/preparar.py")

    trabajo = BUILD_DIR / "apk"
    if trabajo.exists():
        shutil.rmtree(trabajo)
    trabajo.mkdir(parents=True)

    libs: dict[str, list[Path]] = {}
    for abi in abis:
        libmain, libsdl = compilar_nativo(sdk, ndk, abi)
        libs[abi] = [libmain, libsdl]

    dex = compilar_java(sdk, bt, trabajo)
    base = empaquetar_recursos(sdk, bt, trabajo)

    apk = ANDROID_DIR / "sims.apk"
    armar_apk(base, dex, libs, apk)
    firmar(bt, apk, trabajo)

    mb = apk.stat().st_size / (1024 * 1024)
    print()
    print(f"APK: {apk}  ({mb:.1f} MB, ABIs: {', '.join(abis)})")

    if args.instalar:
        adb = exe(sdk / "platform-tools" / "adb")
        print("  adb install")
        correr([adb, "install", "-r", apk])
        destino = (f"/sdcard/Android/data/{PAQUETE}/files/baserom.gba")
        print()
        print("Instalado. Falta la ROM (no se distribuye, es del usuario):")
        print(f"    adb push rom/baserom.gba {destino}")
        print("Y para ver los mensajes del runtime:")
        print("    adb logcat -s sims SDL")
    else:
        print()
        print("Para instalarlo:")
        print(f"    adb install -r {apk}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
