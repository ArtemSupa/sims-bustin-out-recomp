cmake_minimum_required(VERSION 3.20)
project(sims_bustin_out_android C)

# Build nativo para Android (Fase 6). Produce libmain.so, que es lo que
# la actividad de SDL carga por JNI.
#
# POR QUE UN CMakeLists APARTE Y NO EL DE LA RAIZ. El de la raiz arma 146
# tests, baja SDL2 con FetchContent y produce EJECUTABLES. En Android no
# hay ejecutables que valgan: el sistema carga una libreria compartida
# desde Java. Meter los dos mundos en un archivo lo llenaria de
# `if(ANDROID)` en cada target, y esto en cambio reusa las MISMAS fuentes
# sin tocar nada de lo que ya funciona en escritorio.
#
# Lo que SI tiene que seguir en sincronia es la lista de fuentes. Esta
# abajo una sola vez y se compara contra la de sims_play en
# tools/android/verificar_fuentes.py, que falla si alguien agrega un .c a
# una y no a la otra -- que es exactamente el bug que haria que Android
# se quede atras sin que nadie se entere.

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

# ---------------------------------------------------------------------
# SDL2
# ---------------------------------------------------------------------
# Se espera en android/third_party/SDL2, puesto ahi por
# tools/android/preparar.py. No se usa FetchContent: en Android el build
# lo dispara el script de APK, muchas veces sin red, y una descarga en
# medio de la compilacion es una fuente de fallos intermitentes que no
# dicen nada. Bajarlo es un paso aparte, explicito y cacheado.
#
# COMPARTIDA, no estatica (al reves que en escritorio): la actividad Java
# de SDL hace System.loadLibrary("SDL2") y despues llama por JNI a
# simbolos que tienen que estar en ESA libreria. Con SDL metido adentro
# de libmain.so esos simbolos no estan donde Java los busca.
set(SDL_SHARED ON  CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL2/CMakeLists.txt")
    message(FATAL_ERROR
        "Falta android/third_party/SDL2. Correr primero:\n"
        "    python tools/android/preparar.py")
endif()
add_subdirectory(third_party/SDL2 EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------
# Codigo generado por el lifter
# ---------------------------------------------------------------------
file(GLOB GENERATED_SOURCES "${REPO_ROOT}/generated/*.c")
list(LENGTH GENERATED_SOURCES GENERATED_COUNT)
if(GENERATED_COUNT EQUAL 0)
    message(FATAL_ERROR
        "generated/ esta vacio. Correr tools/lifter/lift_all.py y "
        "tools/lifter/gen_dispatch_table.py primero.")
endif()
message(STATUS "Android: ${GENERATED_COUNT} fuentes generadas")

# ---------------------------------------------------------------------
# libmain.so
# ---------------------------------------------------------------------
add_library(main SHARED
    ${REPO_ROOT}/src/main_play.c
    ${REPO_ROOT}/src/platform/android_entry.c
    ${REPO_ROOT}/src/platform/sdl_platform.c
    ${REPO_ROOT}/src/platform/audio_ring.c
    ${REPO_ROOT}/src/platform/config.c
    ${REPO_ROOT}/src/platform/font.c
    ${REPO_ROOT}/src/platform/menu.c
    ${REPO_ROOT}/src/platform/ui_draw.c
    ${REPO_ROOT}/src/platform/touch.c
    ${REPO_ROOT}/src/platform/launcher.c
    ${REPO_ROOT}/src/runtime/cheat.c
    ${REPO_ROOT}/src/runtime/mod.c
    ${REPO_ROOT}/src/runtime/bus.c
    ${REPO_ROOT}/src/runtime/dma.c
    ${REPO_ROOT}/src/runtime/save.c
    ${REPO_ROOT}/src/runtime/irq.c
    ${REPO_ROOT}/src/runtime/irq_service.c
    ${REPO_ROOT}/src/runtime/timer.c
    ${REPO_ROOT}/src/runtime/audio.c
    ${REPO_ROOT}/src/runtime/ppu.c
    ${REPO_ROOT}/src/runtime/bg_render.c
    ${REPO_ROOT}/src/runtime/obj_render.c
    ${REPO_ROOT}/src/runtime/compositor.c
    ${REPO_ROOT}/src/runtime/blend.c
    ${REPO_ROOT}/src/runtime/window.c
    ${REPO_ROOT}/src/runtime/input.c
    ${REPO_ROOT}/src/runtime/scheduler.c
    ${REPO_ROOT}/src/runtime/dispatch_hook.c
    ${REPO_ROOT}/src/runtime/cycle_hook.c
    ${REPO_ROOT}/src/runtime/bios.c
    ${REPO_ROOT}/src/runtime/interp.c
    ${REPO_ROOT}/src/runtime/stack_balance.c
    ${GENERATED_SOURCES}
)

target_include_directories(main PRIVATE
    ${REPO_ROOT}/src
    ${REPO_ROOT}/src/runtime
    ${REPO_ROOT}/src/platform
)

# SIMS_NO_MAIN: la entrada la pone android_entry.c, no main_play.c.
#
# ROM_PATH: en escritorio apunta a rom/baserom.gba del repo. Aca no
# existe tal cosa, y de todas formas la ruta REAL la pasa la actividad
# Java por argumentos (el directorio privado de la app). Este valor es
# solo el ultimo recurso, y se deja apuntando a algo que se entienda en
# un log si alguna vez se usa.
target_compile_definitions(main PRIVATE
    SIMS_NO_MAIN
    ROM_PATH="baserom.gba")

target_compile_options(main PRIVATE -Wall -Wextra)

# -O2 explicito: el build de Android por defecto para Debug no optimiza,
# y este recomp son 280 mil lineas de C generado donde cada instruccion
# del GBA son varias lineas. Sin optimizar, la pregunta "corre a
# velocidad jugable" se contesta con un numero que no significa nada.
target_compile_options(main PRIVATE $<$<CONFIG:Debug>:-O2>)

target_link_libraries(main PRIVATE SDL2 SDL2main android log)

# ---------------------------------------------------------------------
# Paginas de 16 KB
# ---------------------------------------------------------------------
# Android paso de paginas de 4 KB a 16 KB, y una libreria alineada a 4 KB
# no se puede mapear en un dispositivo con paginas de 16. El telefono de
# prueba (Galaxy S25, Android 17) lo detecto solo y mostro un dialogo de
# "Compatibilidad de apps" al arrancar: "Esta app no es compatible con 16
# KB... Las siguientes bibliotecas no estan alineadas".
#
# No es cosmetico: Google ya exige 16 KB para publicar, y en un
# dispositivo que arranque con paginas de 16 KB la app directamente no
# carga. El arreglo son dos partes y hacen falta las dos:
#
#   - aca, que el ENLAZADOR deje los segmentos alineados a 16 KB;
#   - y en tools/android/build_apk.py, que zipalign deje los .so
#     alineados a 16 KB DENTRO del zip del APK (zipalign -P 16), porque
#     desde Android 6 el sistema los mapea directo del APK sin
#     extraerlos.
#
# Alinear solo de un lado no sirve y el aviso sigue apareciendo.
target_link_options(main PRIVATE "-Wl,-z,max-page-size=16384")
if(TARGET SDL2)
    target_link_options(SDL2 PRIVATE "-Wl,-z,max-page-size=16384")
endif()
