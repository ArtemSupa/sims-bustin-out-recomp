cmake_minimum_required(VERSION 3.20)
project(sims_bustin_out_recomp C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

add_executable(sims_recomp
    src/main.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
    src/runtime/ppu.c
    src/runtime/bg_render.c
    src/runtime/obj_render.c
    src/runtime/compositor.c
    src/runtime/blend.c
    src/runtime/window.c
    src/runtime/input.c
)
# src/runtime/irq_service.c todavia no se linkea aca: irq_service() llama
# a func_03001ba0 (una funcion lifteada de generated/, que no se
# commitea), y sims_recomp todavia no tiene un main loop que dispare IRQs
# de verdad (eso es trabajo de la Fase 5). Se prueba de forma aislada en
# test_irq (mas abajo), que SI linkea generated/func_03001ba0.c a
# proposito. irq.c (irq_raise/irq_pending, sin esa dependencia) y dma.c
# (que llama a irq_raise) SI se linkean -- bus.c los necesita siempre
# (ver dma_notify_cnt_write() en mem_write16/32).

target_include_directories(sims_recomp PRIVATE src)

if(MSVC)
    target_compile_options(sims_recomp PRIVATE /W4)
else()
    target_compile_options(sims_recomp PRIVATE -Wall -Wextra)
endif()

# SDL2 via CMake FetchContent -- unica dependencia externa real
# (CLAUDE.md principio 4), usada por src/platform/ para el primer
# build jugable (sims_play, mas abajo, adelanta parte de la Fase 6).
# Se construye SDL2 desde su fuente oficial (release 2.30.x) en vez de
# asumir una instalacion del sistema -- este entorno no tenia SDL2
# disponible via ningun gestor de paquetes (MSYS2/vcpkg) al momento de
# integrarla. SDL2_DISABLE_INSTALL evita que FetchContent intente
# instalar SDL2 en el sistema (no hace falta, solo se linkea estatico
# dentro de este build).
include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_Declare(SDL2
    URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz
)
FetchContent_MakeAvailable(SDL2)

enable_testing()

add_executable(test_pcode_ops
    tests/runtime/test_pcode_ops.c
)
target_include_directories(test_pcode_ops PRIVATE src/runtime)
if(MSVC)
    target_compile_options(test_pcode_ops PRIVATE /W4)
else()
    target_compile_options(test_pcode_ops PRIVATE -Wall -Wextra)
endif()
add_test(NAME pcode_ops COMMAND test_pcode_ops)

# Test del HLE de BIOS (src/runtime/bios.c): desde que swi 0x05
# (VBlankIntrWait, primera pieza de la Fase 5) se prueba con la cadena
# REAL de dispatch (igual que test_irq -- ver ese target para el
# detalle completo del patron), este target tambien necesita los 3
# mismos .c generados y se omite si no existen todavia.
set(BIOS_TEST_FUNCS 03001ba0 0801fa28 0804ccf0)
set(BIOS_TEST_SOURCES "")
set(BIOS_TEST_ALL_EXIST TRUE)
foreach(FUNC_ADDR ${BIOS_TEST_FUNCS})
    set(GEN_FILE "${CMAKE_SOURCE_DIR}/generated/func_${FUNC_ADDR}.c")
    if(NOT EXISTS "${GEN_FILE}")
        set(BIOS_TEST_ALL_EXIST FALSE)
        message(STATUS "generated/func_${FUNC_ADDR}.c no existe -- correr "
            "'python tools/lifter/lift.py --function ${FUNC_ADDR}' para "
            "generarlo y habilitar el test bios")
    endif()
    list(APPEND BIOS_TEST_SOURCES "${GEN_FILE}")
endforeach()
if(BIOS_TEST_ALL_EXIST)
    add_executable(test_bios
        tests/runtime/test_bios.c
        src/runtime/bios.c
        src/runtime/bus.c
        src/runtime/dma.c
        src/runtime/save.c
        src/runtime/irq.c
        src/runtime/irq_service.c
        src/runtime/timer.c
        src/runtime/audio.c
        src/runtime/ppu.c
        src/runtime/scheduler.c
        src/runtime/cycle_hook.c
        src/runtime/dispatch.c
        ${BIOS_TEST_SOURCES}
    )
    target_include_directories(test_bios PRIVATE src/runtime)
    target_compile_definitions(test_bios PRIVATE
        ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
    if(MSVC)
        target_compile_options(test_bios PRIVATE /W4)
    else()
        target_compile_options(test_bios PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME bios COMMAND test_bios)
endif()

add_executable(test_bus
    tests/runtime/test_bus.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
)
target_include_directories(test_bus PRIVATE src/runtime)
target_compile_definitions(test_bus PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_bus PRIVATE /W4)
else()
    target_compile_options(test_bus PRIVATE -Wall -Wextra)
endif()
add_test(NAME bus COMMAND test_bus)

# Test del controlador de IRQ (src/runtime/irq.c): a diferencia de
# add_lifted_function_test() (que siempre linkea el doble de prueba
# tests/runtime/mem_test_double.c), este test necesita el bus REAL
# (src/runtime/bus.c) + el dispatcher REAL (src/runtime/dispatch.c) para
# ejercitar la cadena completa irq_service() -> _user_irq_handler ->
# dispatch_call() -> VCount real. Igual que add_lifted_function_test(), se
# omite con un aviso si generated/ todavia no tiene las funciones que
# hacen falta (correr tools/lifter/lift.py para generarlas).
set(IRQ_TEST_FUNCS 03001ba0 0801fa28 0804ccf0)
set(IRQ_TEST_SOURCES "")
set(IRQ_TEST_ALL_EXIST TRUE)
foreach(FUNC_ADDR ${IRQ_TEST_FUNCS})
    set(GEN_FILE "${CMAKE_SOURCE_DIR}/generated/func_${FUNC_ADDR}.c")
    if(NOT EXISTS "${GEN_FILE}")
        set(IRQ_TEST_ALL_EXIST FALSE)
        message(STATUS "generated/func_${FUNC_ADDR}.c no existe -- correr "
            "'python tools/lifter/lift.py --function ${FUNC_ADDR}' para "
            "generarlo y habilitar el test irq")
    endif()
    list(APPEND IRQ_TEST_SOURCES "${GEN_FILE}")
endforeach()
if(IRQ_TEST_ALL_EXIST)
    add_executable(test_irq
        tests/runtime/test_irq.c
        src/runtime/bus.c
        src/runtime/dma.c
        src/runtime/save.c
        src/runtime/irq.c
        src/runtime/irq_service.c
        src/runtime/timer.c
        src/runtime/audio.c
        src/runtime/cycle_hook.c
        src/runtime/dispatch.c
        ${IRQ_TEST_SOURCES}
    )
    target_include_directories(test_irq PRIVATE src/runtime)
    target_compile_definitions(test_irq PRIVATE
        ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
    if(MSVC)
        target_compile_options(test_irq PRIVATE /W4)
    else()
        target_compile_options(test_irq PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME irq COMMAND test_irq)
endif()

# Test de scheduler_tick() (src/runtime/scheduler.c, tercer punto de
# sincronizacion -- ver docs/DECISIONS.md 2026-10-21 "modelar ciclos de
# CPU"): mismo patron que test_irq (cadena real _user_irq_handler ->
# dispatch_call -> VCount real) para el caso de preservacion de contexto,
# mas el bus/PPU/timer reales para los casos de avance basico y el
# invariante post-scheduler_wait_vblank().
set(SCHEDULER_TEST_FUNCS 03001ba0 0801fa28 0804ccf0)
set(SCHEDULER_TEST_SOURCES "")
set(SCHEDULER_TEST_ALL_EXIST TRUE)
foreach(FUNC_ADDR ${SCHEDULER_TEST_FUNCS})
    set(GEN_FILE "${CMAKE_SOURCE_DIR}/generated/func_${FUNC_ADDR}.c")
    if(NOT EXISTS "${GEN_FILE}")
        set(SCHEDULER_TEST_ALL_EXIST FALSE)
        message(STATUS "generated/func_${FUNC_ADDR}.c no existe -- correr "
            "'python tools/lifter/lift.py --function ${FUNC_ADDR}' para "
            "generarlo y habilitar el test scheduler")
    endif()
    list(APPEND SCHEDULER_TEST_SOURCES "${GEN_FILE}")
endforeach()
if(SCHEDULER_TEST_ALL_EXIST)
    add_executable(test_scheduler
        tests/runtime/test_scheduler.c
        src/runtime/bus.c
        src/runtime/dma.c
        src/runtime/save.c
        src/runtime/irq.c
        src/runtime/irq_service.c
        src/runtime/timer.c
        src/runtime/audio.c
        src/runtime/ppu.c
        src/runtime/scheduler.c
        src/runtime/cycle_hook.c
        src/runtime/dispatch.c
        ${SCHEDULER_TEST_SOURCES}
    )
    target_include_directories(test_scheduler PRIVATE src/runtime)
    target_compile_definitions(test_scheduler PRIVATE
        ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
    if(MSVC)
        target_compile_options(test_scheduler PRIVATE /W4)
    else()
        target_compile_options(test_scheduler PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME scheduler COMMAND test_scheduler)
endif()

# Test del motor de DMA (src/runtime/dma.c): reusa FUN_0803513c
# ("ClearGpuMemory" de VRAM, ya lifteada y confirmada en Fase 3) por el
# bus real para demostrar una transferencia DMA3 real de punta a punta.
set(DMA_TEST_FUNC_FILE "${CMAKE_SOURCE_DIR}/generated/func_0803513c.c")
if(EXISTS "${DMA_TEST_FUNC_FILE}")
    add_executable(test_dma
        tests/runtime/test_dma.c
        src/runtime/bus.c
        src/runtime/dma.c
        src/runtime/save.c
        src/runtime/irq.c
        src/runtime/timer.c
        src/runtime/audio.c
        src/runtime/cycle_hook.c
        "${DMA_TEST_FUNC_FILE}"
    )
    target_include_directories(test_dma PRIVATE src/runtime)
    target_compile_definitions(test_dma PRIVATE
        ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
    if(MSVC)
        target_compile_options(test_dma PRIVATE /W4)
    else()
        target_compile_options(test_dma PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME dma COMMAND test_dma)
else()
    message(STATUS "generated/func_0803513c.c no existe -- correr "
        "'python tools/lifter/lift.py --function 0803513c' para "
        "generarlo y habilitar el test dma")
endif()

# Test del motor de timers (src/runtime/timer.c): escenario sintetico
# (timer_step) + FUN_08049870 real (configura TM0CNT_H, ya lifteada)
# por el bus real.
set(TIMER_TEST_FUNC_FILE "${CMAKE_SOURCE_DIR}/generated/func_08049870.c")
if(EXISTS "${TIMER_TEST_FUNC_FILE}")
    add_executable(test_timer
        tests/runtime/test_timer.c
        src/runtime/bus.c
        src/runtime/dma.c
        src/runtime/save.c
        src/runtime/irq.c
        src/runtime/timer.c
        src/runtime/audio.c
        src/runtime/cycle_hook.c
        "${TIMER_TEST_FUNC_FILE}"
    )
    target_include_directories(test_timer PRIVATE src/runtime)
    target_compile_definitions(test_timer PRIVATE
        ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
    if(MSVC)
        target_compile_options(test_timer PRIVATE /W4)
    else()
        target_compile_options(test_timer PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME timer COMMAND test_timer)
else()
    message(STATUS "generated/func_08049870.c no existe -- correr "
        "'python tools/lifter/lift.py --function 08049870' para "
        "generarlo y habilitar el test timer")
endif()

add_executable(test_ppu
    tests/runtime/test_ppu.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
    src/runtime/ppu.c
)
target_include_directories(test_ppu PRIVATE src/runtime)
target_compile_definitions(test_ppu PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_ppu PRIVATE /W4)
else()
    target_compile_options(test_ppu PRIVATE -Wall -Wextra)
endif()
add_test(NAME ppu COMMAND test_ppu)

add_executable(test_bg_render
    tests/runtime/test_bg_render.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
    src/runtime/bg_render.c
)
target_include_directories(test_bg_render PRIVATE src/runtime)
target_compile_definitions(test_bg_render PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_bg_render PRIVATE /W4)
else()
    target_compile_options(test_bg_render PRIVATE -Wall -Wextra)
endif()
add_test(NAME bg_render COMMAND test_bg_render)

add_executable(test_obj_render
    tests/runtime/test_obj_render.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
    src/runtime/obj_render.c
)
target_include_directories(test_obj_render PRIVATE src/runtime)
target_compile_definitions(test_obj_render PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_obj_render PRIVATE /W4)
else()
    target_compile_options(test_obj_render PRIVATE -Wall -Wextra)
endif()
add_test(NAME obj_render COMMAND test_obj_render)

add_executable(test_compositor
    tests/runtime/test_compositor.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
    src/runtime/bg_render.c
    src/runtime/obj_render.c
    src/runtime/compositor.c
    src/runtime/blend.c
    src/runtime/window.c
)
target_include_directories(test_compositor PRIVATE src/runtime)
target_compile_definitions(test_compositor PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_compositor PRIVATE /W4)
else()
    target_compile_options(test_compositor PRIVATE -Wall -Wextra)
endif()
add_test(NAME compositor COMMAND test_compositor)

add_executable(test_blend
    tests/runtime/test_blend.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
    src/runtime/blend.c
    src/runtime/window.c
)
target_include_directories(test_blend PRIVATE src/runtime)
target_compile_definitions(test_blend PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_blend PRIVATE /W4)
else()
    target_compile_options(test_blend PRIVATE -Wall -Wextra)
endif()
add_test(NAME blend COMMAND test_blend)

add_executable(test_window
    tests/runtime/test_window.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
    src/runtime/window.c
)
target_include_directories(test_window PRIVATE src/runtime)
target_compile_definitions(test_window PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_window PRIVATE /W4)
else()
    target_compile_options(test_window PRIVATE -Wall -Wextra)
endif()
add_test(NAME window COMMAND test_window)

# Control de RITMO del audio (src/platform/audio_ring.c). Esta aparte de
# sdl_platform.c justamente para poder probarlo: no necesita SDL, ni la
# ROM, ni funciones lifteadas. El bug que motivo este archivo (el anillo
# arrancaba vacio, asi que cada bloque que pedia la placa se vaciaba a
# mitad de camino y sostenia la ultima muestra el resto) el usuario lo
# OYO y ningun test lo podia ver.
add_executable(test_audio_ring
    tests/platform/test_audio_ring.c
    src/platform/audio_ring.c
)
target_include_directories(test_audio_ring PRIVATE src/platform)
if(MSVC)
    target_compile_options(test_audio_ring PRIVATE /W4)
else()
    target_compile_options(test_audio_ring PRIVATE -Wall -Wextra)
endif()
add_test(NAME audio_ring COMMAND test_audio_ring)

# Configuracion persistida (src/platform/config.c). Tampoco necesita SDL ni
# la ROM: las teclas se guardan por NOMBRE y la traduccion a codigos la hace
# la capa de SDL, justamente para que esto se pueda probar. Lo que verifica
# que importa de verdad: que un archivo editado a mano con un typo no tire
# la configuracion entera.
add_executable(test_config
    tests/platform/test_config.c
    src/platform/config.c
)
target_include_directories(test_config PRIVATE src/platform)
if(MSVC)
    target_compile_options(test_config PRIVATE /W4)
else()
    target_compile_options(test_config PRIVATE -Wall -Wextra)
endif()
add_test(NAME config COMMAND test_config)

# Menu de configuracion (src/platform/menu.c) y la fuente de 3x5
# (src/platform/font.c). La logica esta separada del dibujo y sin SDL para
# poder probarla: lo que se verifica es lo que se rompe y cuesta caro
# (remapeos duplicados, rangos que se pasan, caracteres sin glifo), no "se
# ve bonito".
add_executable(test_menu
    tests/platform/test_menu.c
    src/platform/menu.c
    src/platform/config.c
    src/platform/font.c
)
target_include_directories(test_menu PRIVATE src/platform)
if(MSVC)
    target_compile_options(test_menu PRIVATE /W4)
else()
    target_compile_options(test_menu PRIVATE -Wall -Wextra)
endif()
add_test(NAME menu COMMAND test_menu)

# Controles tactiles (src/platform/touch.c) y las primitivas de dibujo
# de interfaz (src/platform/ui_draw.c). Igual que el menu: la logica esta
# separada de SDL para poder probar DONDE cae cada boton sin abrir una
# ventana -- un boton mal puesto se encuentra aca o con el telefono en la
# mano, y lo segundo cuesta una sesion. Linkea src/runtime/input.h solo
# por los #define de las teclas (el test ata los bits de touch.h a los
# del runtime para que no se desincronicen).
add_executable(test_touch
    tests/platform/test_touch.c
    src/platform/touch.c
    src/platform/ui_draw.c
    src/platform/font.c
)
target_include_directories(test_touch PRIVATE src/platform src/runtime)
if(MSVC)
    target_compile_options(test_touch PRIVATE /W4)
else()
    target_compile_options(test_touch PRIVATE -Wall -Wextra)
endif()
add_test(NAME touch COMMAND test_touch)

# Pantalla de inicio (src/platform/launcher.c). Reusa el modelo de filas
# del menu de ESC, asi que linkea menu.c: lo que se prueba aca es la
# navegacion propia (la fila de JUGAR), el toque, y que el dibujo no se
# salga de los rectangulos que despues usa para acertar los toques.
add_executable(test_launcher
    tests/platform/test_launcher.c
    src/platform/launcher.c
    src/platform/menu.c
    src/platform/config.c
    src/platform/ui_draw.c
    src/platform/font.c
)
target_include_directories(test_launcher PRIVATE src/platform)
if(MSVC)
    target_compile_options(test_launcher PRIVATE /W4)
else()
    target_compile_options(test_launcher PRIVATE -Wall -Wextra)
endif()
add_test(NAME launcher COMMAND test_launcher)

# Test del interprete ARM7TDMI de respaldo (src/runtime/interp.c). Usa el
# bus REAL (bus.c + la ROM) porque escribe y ejecuta instrucciones en
# IWRAM de verdad, no un mock -- asi tambien queda cubierto que el
# interprete hace fetch a traves del bus como el hardware. Linkea
# dispatch_stub.c: ningun caso de este test salta a una direccion
# lifteada, y el stub aborta si alguno lo hiciera (seria un bug del test,
# no del interprete).
add_executable(test_interp
    tests/runtime/test_interp.c
    tests/runtime/dispatch_stub.c
    src/runtime/interp.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
    src/runtime/bios.c
    src/runtime/cycle_hook.c
)
target_include_directories(test_interp PRIVATE src/runtime)
target_compile_definitions(test_interp PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_interp PRIVATE /W4)
else()
    target_compile_options(test_interp PRIVATE -Wall -Wextra)
endif()
add_test(NAME interp COMMAND test_interp)

# Test del chequeo de balance de pila (src/runtime/stack_balance.c).
# Verifica la parte que NO es obvia: distinguir al culpable de las
# victimas en una cadena de llamadas. No necesita ni ROM ni bus: llama a
# stack_balance_enter/leave igual que lo hace el codigo generado.
add_executable(test_stack_balance
    tests/runtime/test_stack_balance.c
    src/runtime/stack_balance.c
)
target_include_directories(test_stack_balance PRIVATE src/runtime)
target_compile_definitions(test_stack_balance PRIVATE RECOMP_STACK_BALANCE)
if(MSVC)
    target_compile_options(test_stack_balance PRIVATE /W4)
else()
    target_compile_options(test_stack_balance PRIVATE -Wall -Wextra)
endif()
add_test(NAME stack_balance COMMAND test_stack_balance)

# Herramienta (no es un test): renderiza con NUESTRO compositor un estado
# de video capturado del HARDWARE REAL, para poder comparar el
# renderizador contra BizHawk sin depender de que las dos corridas esten
# en el mismo punto del juego -- en una sesion larga divergen enseguida.
# Ver tools/trace/render_real_state.c.
add_executable(render_real_state
    tools/trace/render_real_state.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
    src/runtime/ppu.c
    src/runtime/bg_render.c
    src/runtime/obj_render.c
    src/runtime/compositor.c
    src/runtime/blend.c
    src/runtime/window.c
    src/runtime/cycle_hook.c
)
target_include_directories(render_real_state PRIVATE src/runtime)
target_compile_definitions(render_real_state PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(render_real_state PRIVATE /W4)
else()
    target_compile_options(render_real_state PRIVATE -Wall -Wextra)
endif()

add_executable(test_input
    tests/runtime/test_input.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
    src/runtime/input.c
)
target_include_directories(test_input PRIVATE src/runtime)
target_compile_definitions(test_input PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_input PRIVATE /W4)
else()
    target_compile_options(test_input PRIVATE -Wall -Wextra)
endif()
add_test(NAME input COMMAND test_input)

add_executable(test_save
    tests/runtime/test_save.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
)
target_include_directories(test_save PRIVATE src/runtime)
target_compile_definitions(test_save PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_save PRIVATE /W4)
else()
    target_compile_options(test_save PRIVATE -Wall -Wextra)
endif()
add_test(NAME save COMMAND test_save)

# Motor de cheats (src/runtime/cheat.c). Escribe por el bus igual que todo
# lo demas, asi que necesita el bus y la ROM, pero nada de SDL.
add_executable(test_cheat
    tests/runtime/test_cheat.c
    src/runtime/bus.c
    src/runtime/cheat.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
)
target_include_directories(test_cheat PRIVATE src/runtime)
target_compile_definitions(test_cheat PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_cheat PRIVATE /W4)
else()
    target_compile_options(test_cheat PRIVATE -Wall -Wextra)
endif()
add_test(NAME cheat COMMAND test_cheat)

add_executable(test_mod
    tests/runtime/test_mod.c
    src/runtime/bus.c
    src/runtime/mod.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
)
target_include_directories(test_mod PRIVATE src/runtime)
target_compile_definitions(test_mod PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_mod PRIVATE /W4)
else()
    target_compile_options(test_mod PRIVATE -Wall -Wextra)
endif()
add_test(NAME mod COMMAND test_mod)

add_executable(test_audio
    tests/runtime/test_audio.c
    src/runtime/bus.c
    src/runtime/dma.c
    src/runtime/cycle_hook.c
    src/runtime/save.c
    src/runtime/irq.c
    src/runtime/timer.c
    src/runtime/audio.c
)
target_include_directories(test_audio PRIVATE src/runtime)
target_compile_definitions(test_audio PRIVATE
    ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
if(MSVC)
    target_compile_options(test_audio PRIVATE /W4)
else()
    target_compile_options(test_audio PRIVATE -Wall -Wextra)
endif()
add_test(NAME audio COMMAND test_audio)

# Test de la tabla de dispatch COMPLETA (generated/dispatch_table.c,
# autogenerada por tools/lifter/gen_dispatch_table.py -- primer paso
# real de la Fase 5): a diferencia de src/runtime/dispatch.c (tabla
# chica a mano, la usan los tests de abajo), esta linkea TODAS las
# funciones conocidas de generated/ de una. Se omite si no existe
# todavia (correr el script despues de lift_all.py).
# Sigue usando el bus mock (mem_test_double.c) en vez del real: desde
# que dispatch_call() puede necesitar sincronizar hardware real antes de
# ciertas direcciones conocidas (ver src/runtime/dispatch_hook.c y
# docs/DECISIONS.md 2026-10-21), solo linkea el hook liviano (sin
# subsistemas pesados) -- queda sin registrar (NULL) aca, igual que
# bios_set_vblank_wait_hook en los tests que no lo necesitan. Solo
# test_boot.c, mas abajo, lo registra de verdad.
set(DISPATCH_TABLE_FILE "${CMAKE_SOURCE_DIR}/generated/dispatch_table.c")
if(EXISTS "${DISPATCH_TABLE_FILE}")
    file(GLOB ALL_GENERATED_FUNCS "${CMAKE_SOURCE_DIR}/generated/func_*.c")
    # Biblioteca estatica compartida por test_dispatch_table/test_boot/
    # sims_play (ver docs/DECISIONS.md 2026-10-22, "ld.exe crashea al
    # linkear ~470 objetos sueltos"): pasarle a ld.exe un .a ya armado en
    # vez de 470 argumentos .c/.o sueltos en la linea de comando evita un
    # crash real y reproducible de esta build de binutils (access
    # violation en msvcrt.dll, confirmado con el Visor de sucesos de
    # Windows -- no es antivirus, ni un bug de este repo). Efecto
    # colateral bueno: ar solo re-empaqueta los .o que cambiaron, asi que
    # recompilar/relinkear despues de tocar 1-2 funciones es mas rapido.
    # src/runtime/interp.c va ACA, junto a la tabla de despacho completa,
    # porque es su fallback: generated/dispatch_table.c interpreta la
    # direccion cuando no esta en la tabla (ver interp.h y
    # tools/lifter/gen_dispatch_table.py). Los ~120 tests de funcion
    # individual usan la OTRA implementacion (src/runtime/dispatch.c,
    # tabla chica a mano) y por eso no necesitan linkear el interprete.
    add_library(generated_funcs STATIC
        "${DISPATCH_TABLE_FILE}"
        "${CMAKE_SOURCE_DIR}/src/runtime/interp.c"
        "${CMAKE_SOURCE_DIR}/src/runtime/stack_balance.c"
        ${ALL_GENERATED_FUNCS}
    )
    target_include_directories(generated_funcs PRIVATE src/runtime)
    # RECOMP_STACK_BALANCE activa el chequeo de balance de pila que el
    # codigo generado ya llama en cada retorno (ver
    # src/runtime/stack_balance.h). Se define SOLO aca, en la biblioteca
    # que usan test_boot/test_dispatch_table/test_interp_diff/sims_play:
    # los ~120 tests de funcion individual compilan los generated/*.c por
    # su cuenta, sin esta definicion, y ahi las llamadas quedan inertes.
    # PUBLIC y no PRIVATE porque los consumidores tambien incluyen el
    # header (para leer el informe) y tienen que ver la MISMA version.
    target_compile_definitions(generated_funcs PUBLIC RECOMP_STACK_BALANCE)

    add_executable(test_dispatch_table
        tests/runtime/test_dispatch_table.c
        tests/runtime/mem_test_double.c
        src/runtime/bios.c
        src/runtime/dispatch_hook.c
        src/runtime/cycle_hook.c
    )
    target_link_libraries(test_dispatch_table PRIVATE generated_funcs)
    target_include_directories(test_dispatch_table PRIVATE src/runtime)
    target_compile_definitions(test_dispatch_table PRIVATE
        SYMBOLS_CSV_PATH="${CMAKE_SOURCE_DIR}/symbols/functions.csv")
    if(MSVC)
        target_compile_options(test_dispatch_table PRIVATE /W4)
    else()
        target_compile_options(test_dispatch_table PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME dispatch_table COMMAND test_dispatch_table)

    # Test DIFERENCIAL del interprete de respaldo contra el C lifteado de
    # la MISMA funcion real de la ROM (ver tests/runtime/test_interp_diff.c).
    # Necesita la tabla de despacho COMPLETA (para poder llamar a cualquier
    # funcion lifteada por direccion) y el bus/subsistemas REALES (porque
    # compara memoria de verdad, no un mock). La lista de funciones la
    # genera tools/lifter/gen_interp_diff_list.py.
    set(INTERP_DIFF_LIST "${CMAKE_SOURCE_DIR}/generated/interp_diff_funcs.h")
    if(EXISTS "${INTERP_DIFF_LIST}")
        add_executable(test_interp_diff
            tests/runtime/test_interp_diff.c
            src/runtime/bus.c
            src/runtime/dma.c
            src/runtime/save.c
            src/runtime/irq.c
            src/runtime/timer.c
            src/runtime/audio.c
            src/runtime/ppu.c
            src/runtime/bg_render.c
            src/runtime/obj_render.c
            src/runtime/compositor.c
            src/runtime/blend.c
            src/runtime/window.c
            src/runtime/input.c
            src/runtime/dispatch_hook.c
            src/runtime/cycle_hook.c
            src/runtime/bios.c
        )
        target_link_libraries(test_interp_diff PRIVATE generated_funcs)
        target_include_directories(test_interp_diff PRIVATE
            src/runtime "${CMAKE_SOURCE_DIR}/generated")
        target_compile_definitions(test_interp_diff PRIVATE
            ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
        if(MSVC)
            target_compile_options(test_interp_diff PRIVATE /W4)
        else()
            target_compile_options(test_interp_diff PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME interp_diff COMMAND test_interp_diff)
        set_tests_properties(interp_diff PROPERTIES TIMEOUT 300)
    else()
        message(STATUS "generated/interp_diff_funcs.h no existe -- correr "
            "'python tools/lifter/gen_interp_diff_list.py' para habilitar el "
            "test interp_diff")
    endif()
    # Test exploratorio de boot real (Fase 5, primer intento): el MISMO
    # generated/dispatch_table.c + TODOS los .c de generated/, pero con
    # el bus/DMA/IRQ/timers/PPU/BIOS REALES (no mem_test_double.c) --
    # ejecuta func_08000000 (entry point real) de punta a punta. Ver
    # tests/runtime/test_boot.c para el detalle completo.
    add_executable(test_boot
        tests/runtime/test_boot.c
        src/runtime/bus.c
        src/runtime/mod.c
        src/runtime/dma.c
        src/runtime/save.c
        src/runtime/irq.c
        src/runtime/irq_service.c
        src/runtime/timer.c
        src/runtime/audio.c
        src/runtime/ppu.c
        src/runtime/bg_render.c
        src/runtime/obj_render.c
        src/runtime/compositor.c
        src/runtime/blend.c
        src/runtime/window.c
        src/runtime/input.c
        src/runtime/scheduler.c
        src/runtime/dispatch_hook.c
        src/runtime/cycle_hook.c
        src/runtime/bios.c
    )
    target_link_libraries(test_boot PRIVATE generated_funcs)
    target_include_directories(test_boot PRIVATE src/runtime)
    target_compile_definitions(test_boot PRIVATE
        ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
    if(MSVC)
        target_compile_options(test_boot PRIVATE /W4)
    else()
        target_compile_options(test_boot PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME boot COMMAND test_boot)
    # Desde que test_boot registra scheduler_tick() como hook de ciclos
    # (ver docs/DECISIONS.md 2026-10-21, "modelar ciclos de CPU"), cada
    # frame real hace trabajo de hardware genuino (PPU/timers/IRQ avanzan
    # linea por linea, no solo en VBlankIntrWait) -- mas lento que el
    # camino anterior, pero todavia deberia ser cuestion de segundos para
    # FRAME_LIMIT=5 frames. Este TIMEOUT sigue siendo una red de seguridad
    # (un cuelgue real -- ej. un loop que nunca llega a VBlank -- debe
    # reportarse como fallo, nunca trabar la suite entera esperando).
    set_tests_properties(boot PROPERTIES TIMEOUT 120)

    # Primer build jugable (ver src/main_play.c, src/platform/sdl_platform.c):
    # mismo runtime completo que test_boot, pero con una ventana SDL2 real
    # en vez de un arnes de test con setjmp/longjmp.
    add_executable(sims_play
        src/main_play.c
        src/platform/sdl_platform.c
        src/platform/audio_ring.c
        src/platform/config.c
        src/platform/font.c
        src/platform/menu.c
        src/platform/ui_draw.c
        src/platform/touch.c
        src/platform/launcher.c
        src/runtime/cheat.c
        src/runtime/mod.c
        src/runtime/bus.c
        src/runtime/dma.c
        src/runtime/save.c
        src/runtime/irq.c
        src/runtime/irq_service.c
        src/runtime/timer.c
        src/runtime/audio.c
        src/runtime/ppu.c
        src/runtime/bg_render.c
        src/runtime/obj_render.c
        src/runtime/compositor.c
        src/runtime/blend.c
        src/runtime/window.c
        src/runtime/input.c
        src/runtime/scheduler.c
        src/runtime/dispatch_hook.c
        src/runtime/cycle_hook.c
        src/runtime/bios.c
    )
    target_include_directories(sims_play PRIVATE src/runtime src/platform)
    target_compile_definitions(sims_play PRIVATE
        ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
    target_link_libraries(sims_play PRIVATE generated_funcs SDL2::SDL2-static)
    if(MSVC)
        target_compile_options(sims_play PRIVATE /W4)
    else()
        target_compile_options(sims_play PRIVATE -Wall -Wextra)
    endif()
else()
    message(STATUS "generated/dispatch_table.c no existe -- correr "
        "'python tools/lifter/gen_dispatch_table.py' (despues de "
        "tools/lifter/lift_all.py) para generarlo y habilitar los tests "
        "dispatch_table y boot")
endif()

# Tests de funciones lifteadas: generated/ nunca se commitea (contiene
# codigo derivado de la ROM, ver CLAUDE.md principio 5), asi que cada uno
# tiene que regenerarse localmente con tools/lifter/lift.py antes de que
# el target exista. Si falta algun .c generado, se omite ese test con un
# aviso en vez de fallar la configuracion entera.
#
# add_lifted_function_test(<nombre_test> <archivo_test.c>
#                           FUNCS <direccion_hex>... [REAL_DISPATCH | RECORD_DISPATCH])
# <direccion_hex>...: funciones de generated/func_<direccion>.c que hace
# falta linkear (la funcion bajo prueba, mas cualquier otra que llame
# directo y tambien necesite estar resuelta en tiempo de link).
# REAL_DISPATCH: linkea src/runtime/dispatch.c (el dispatcher real) en vez
# de tests/runtime/dispatch_stub.c (que aborta si se usa) -- pasarlo solo
# en los tests que de verdad ejercitan un salto/llamada indirecta.
# RECORD_DISPATCH: linkea tests/runtime/dispatch_record_stub.c, que
# registra el destino en g_last_dispatch_target en vez de llamarlo o
# abortar -- para verificar "intento saltar a la direccion correcta" sin
# necesitar que ese destino ya este lifteado (util para arranque/boot).
# EXTRA_SOURCES <archivo.c>...: fuentes adicionales que no vienen de
# generated/ (ej. dobles de prueba a medida para las funciones que una
# funcion grande llama DIRECTO -- no via dispatch_call -- cuando no tiene
# sentido liftear/entender esas 31 funciones todavia solo para probar la
# que las llama).
function(add_lifted_function_test TEST_NAME TEST_SRC)
    cmake_parse_arguments(ALFT "REAL_DISPATCH;RECORD_DISPATCH" "" "FUNCS;EXTRA_SOURCES" ${ARGN})
    set(GENERATED_SOURCES "")
    set(ALL_EXIST TRUE)
    foreach(FUNC_ADDR ${ALFT_FUNCS})
        set(GEN_FILE "${CMAKE_SOURCE_DIR}/generated/func_${FUNC_ADDR}.c")
        if(NOT EXISTS "${GEN_FILE}")
            set(ALL_EXIST FALSE)
            message(STATUS "generated/func_${FUNC_ADDR}.c no existe -- correr "
                "'python tools/lifter/lift.py --function ${FUNC_ADDR}' para "
                "generarlo y habilitar el test ${TEST_NAME}")
        endif()
        list(APPEND GENERATED_SOURCES "${GEN_FILE}")
    endforeach()

    if(NOT ALL_EXIST)
        return()
    endif()

    if(ALFT_REAL_DISPATCH)
        set(DISPATCH_SOURCE src/runtime/dispatch.c)
    elseif(ALFT_RECORD_DISPATCH)
        set(DISPATCH_SOURCE tests/runtime/dispatch_record_stub.c)
    else()
        set(DISPATCH_SOURCE tests/runtime/dispatch_stub.c)
    endif()

    add_executable(${TEST_NAME}
        ${TEST_SRC}
        tests/runtime/mem_test_double.c
        src/runtime/bios.c
        src/runtime/cycle_hook.c
        ${DISPATCH_SOURCE}
        ${GENERATED_SOURCES}
        ${ALFT_EXTRA_SOURCES}
    )
    target_include_directories(${TEST_NAME} PRIVATE src/runtime)
    target_compile_definitions(${TEST_NAME} PRIVATE
        ROM_PATH="${CMAKE_SOURCE_DIR}/rom/baserom.gba")
    if(MSVC)
        target_compile_options(${TEST_NAME} PRIVATE /W4)
    else()
        target_compile_options(${TEST_NAME} PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
endfunction()

add_lifted_function_test(test_func_08000288 tests/runtime/test_func_08000288.c
    FUNCS 08000288)

add_lifted_function_test(test_func_0801fa28 tests/runtime/test_func_0801fa28.c
    FUNCS 0801fa28 0804ccf0)

add_lifted_function_test(test_func_03000afc tests/runtime/test_func_03000afc.c
    FUNCS 03000afc)

add_lifted_function_test(test_func_03001ba0 tests/runtime/test_func_03001ba0.c
    FUNCS 03001ba0 0801fa28 0804ccf0
    REAL_DISPATCH)

add_lifted_function_test(test_func_080000c0 tests/runtime/test_func_080000c0.c
    FUNCS 080000c0
    RECORD_DISPATCH)

add_lifted_function_test(test_func_08000000 tests/runtime/test_func_08000000.c
    FUNCS 08000000 080000c0
    RECORD_DISPATCH)

add_lifted_function_test(test_func_080000ec tests/runtime/test_func_080000ec.c
    FUNCS 080000ec 08000288 080000c0
    RECORD_DISPATCH)

add_lifted_function_test(test_func_08025c0c tests/runtime/test_func_08025c0c.c
    FUNCS 08025c0c
    EXTRA_SOURCES tests/runtime/main_subsystem_stubs.c)

add_lifted_function_test(test_func_08027cac tests/runtime/test_func_08027cac.c
    FUNCS 08027cac
    EXTRA_SOURCES tests/runtime/frame_update_subsystem_stubs.c)

add_lifted_function_test(test_func_0801f9f0 tests/runtime/test_func_0801f9f0.c
    FUNCS 0801f9f0 0804ccf0)

add_lifted_function_test(test_func_0801fa60 tests/runtime/test_func_0801fa60.c
    FUNCS 0801fa60)

add_lifted_function_test(test_func_0801fa88 tests/runtime/test_func_0801fa88.c
    FUNCS 0801fa88)

add_lifted_function_test(test_func_0801fab0 tests/runtime/test_func_0801fab0.c
    FUNCS 0801fab0)

add_lifted_function_test(test_func_0801f8a8 tests/runtime/test_func_0801f8a8.c
    FUNCS 0801f8a8)

add_lifted_function_test(test_func_08047724 tests/runtime/test_func_08047724.c
    FUNCS 08047724 0804c8c4)

add_lifted_function_test(test_func_08041244 tests/runtime/test_func_08041244.c
    FUNCS 08041244
    EXTRA_SOURCES tests/runtime/stub_func_08041258.c)

add_lifted_function_test(test_func_0803530c tests/runtime/test_func_0803530c.c
    FUNCS 0803530c
    EXTRA_SOURCES tests/runtime/stub_func_08027864.c)

add_lifted_function_test(test_func_0801f304 tests/runtime/test_func_0801f304.c
    FUNCS 0801f304
    EXTRA_SOURCES tests/runtime/stub_func_0801f304_deps.c)

add_lifted_function_test(test_func_080350a4 tests/runtime/test_func_080350a4.c
    FUNCS 080350a4
    EXTRA_SOURCES tests/runtime/stub_func_080350a4_deps.c)

add_lifted_function_test(test_func_0803e448 tests/runtime/test_func_0803e448.c
    FUNCS 0803e448)

add_lifted_function_test(test_func_0803e460 tests/runtime/test_func_0803e460.c
    FUNCS 0803e460)

add_lifted_function_test(test_func_0800ad04 tests/runtime/test_func_0800ad04.c
    FUNCS 0800ad04
    EXTRA_SOURCES tests/runtime/stub_func_08027864.c)

add_lifted_function_test(test_func_08039184 tests/runtime/test_func_08039184.c
    FUNCS 08039184
    EXTRA_SOURCES tests/runtime/stub_func_08027864.c)

add_lifted_function_test(test_func_0800d564 tests/runtime/test_func_0800d564.c
    FUNCS 0800d564
    EXTRA_SOURCES tests/runtime/stub_func_0800d600.c)

add_lifted_function_test(test_func_0801bafc tests/runtime/test_func_0801bafc.c
    FUNCS 0801bafc
    EXTRA_SOURCES tests/runtime/stub_func_0801bafc_deps.c)

add_lifted_function_test(test_func_080458b8 tests/runtime/test_func_080458b8.c
    FUNCS 080458b8
    EXTRA_SOURCES tests/runtime/stub_func_080458d0.c)

add_lifted_function_test(test_func_0802ce7c tests/runtime/test_func_0802ce7c.c
    FUNCS 0802ce7c
    EXTRA_SOURCES tests/runtime/stub_func_0802ce7c_deps.c)

add_lifted_function_test(test_func_08044fa0 tests/runtime/test_func_08044fa0.c
    FUNCS 08044fa0
    EXTRA_SOURCES tests/runtime/stub_func_08044fc0.c tests/runtime/stub_func_08027864.c)

add_lifted_function_test(test_func_0801f8ec tests/runtime/test_func_0801f8ec.c
    FUNCS 0801f8ec)

add_lifted_function_test(test_func_08027830 tests/runtime/test_func_08027830.c
    FUNCS 08027830
    EXTRA_SOURCES tests/runtime/stub_func_08027b20.c)

add_lifted_function_test(test_func_08016a48 tests/runtime/test_func_08016a48.c
    FUNCS 08016a48 0804c8c4)

add_lifted_function_test(test_func_0801adf8 tests/runtime/test_func_0801adf8.c
    FUNCS 0801adf8
    EXTRA_SOURCES tests/runtime/stub_func_0801adf8_deps.c tests/runtime/stub_func_08027864.c)

add_lifted_function_test(test_func_0801f854 tests/runtime/test_func_0801f854.c
    FUNCS 0801f854)

add_lifted_function_test(test_func_080393d4 tests/runtime/test_func_080393d4.c
    FUNCS 080393d4)

add_lifted_function_test(test_func_08039e78 tests/runtime/test_func_08039e78.c
    FUNCS 08039e78 0804c8c4)

add_lifted_function_test(test_func_08046eb0 tests/runtime/test_func_08046eb0.c
    FUNCS 08046eb0
    EXTRA_SOURCES tests/runtime/stub_func_08046eb0_deps.c)

add_lifted_function_test(test_func_0802b11c tests/runtime/test_func_0802b11c.c
    FUNCS 0802b11c
    EXTRA_SOURCES tests/runtime/stub_func_08027864_multi.c)

add_lifted_function_test(test_func_080116b4 tests/runtime/test_func_080116b4.c
    FUNCS 080116b4
    EXTRA_SOURCES tests/runtime/stub_func_080116b4_deps.c)

add_lifted_function_test(test_func_08027d54 tests/runtime/test_func_08027d54.c
    FUNCS 08027d54
    EXTRA_SOURCES tests/runtime/stub_func_08027d54_deps.c)

add_lifted_function_test(test_func_08037c0c tests/runtime/test_func_08037c0c.c
    FUNCS 08037c0c
    EXTRA_SOURCES tests/runtime/stub_func_08037c0c_deps.c tests/runtime/stub_func_08044fc0.c)

add_lifted_function_test(test_func_08030338 tests/runtime/test_func_08030338.c
    FUNCS 08030338
    EXTRA_SOURCES tests/runtime/stub_func_08030338_deps.c)

add_lifted_function_test(test_func_080117d4 tests/runtime/test_func_080117d4.c
    FUNCS 080117d4
    EXTRA_SOURCES tests/runtime/stub_func_080117d4_deps.c)

add_lifted_function_test(test_func_080489c4 tests/runtime/test_func_080489c4.c
    FUNCS 080489c4
    EXTRA_SOURCES tests/runtime/stub_func_08048a58.c)

add_lifted_function_test(test_func_08001168 tests/runtime/test_func_08001168.c
    FUNCS 08001168
    EXTRA_SOURCES tests/runtime/stub_func_08000618.c)

add_lifted_function_test(test_func_08027e7c tests/runtime/test_func_08027e7c.c
    FUNCS 08027e7c
    EXTRA_SOURCES tests/runtime/stub_func_0804ccf0_record.c)

add_lifted_function_test(test_func_0802d054 tests/runtime/test_func_0802d054.c
    FUNCS 0802d054)

add_lifted_function_test(test_func_0801f168 tests/runtime/test_func_0801f168.c
    FUNCS 0801f168
    EXTRA_SOURCES tests/runtime/stub_func_0801f0e4.c)

add_lifted_function_test(test_func_0800d17c tests/runtime/test_func_0800d17c.c
    FUNCS 0800d17c
    EXTRA_SOURCES tests/runtime/stub_func_0804cd2c.c tests/runtime/stub_func_0800d17c_unused_deps.c)

add_lifted_function_test(test_func_08027e20 tests/runtime/test_func_08027e20.c
    FUNCS 08027e20)

add_lifted_function_test(test_func_08027e44 tests/runtime/test_func_08027e44.c
    FUNCS 08027e44 0804ccf4
    RECORD_DISPATCH)

add_lifted_function_test(test_func_08027ea4 tests/runtime/test_func_08027ea4.c
    FUNCS 08027ea4 0804ccf8
    RECORD_DISPATCH)

add_lifted_function_test(test_func_0803d6c0 tests/runtime/test_func_0803d6c0.c
    FUNCS 0803d6c0
    EXTRA_SOURCES tests/runtime/stub_func_0803d6c0_deps.c)

add_lifted_function_test(test_func_0803a41c tests/runtime/test_func_0803a41c.c
    FUNCS 0803a41c
    RECORD_DISPATCH
    EXTRA_SOURCES tests/runtime/stub_func_0803a41c_deps.c)

add_lifted_function_test(test_func_08027ab4 tests/runtime/test_func_08027ab4.c
    FUNCS 08027ab4)

add_lifted_function_test(test_func_08027a48 tests/runtime/test_func_08027a48.c
    FUNCS 08027a48)

add_lifted_function_test(test_func_0801f0e4 tests/runtime/test_func_0801f0e4.c
    FUNCS 0801f0e4)

add_lifted_function_test(test_func_0804cd2c tests/runtime/test_func_0804cd2c.c
    FUNCS 0804cd2c 0804cdc0)

add_lifted_function_test(test_func_0800d4f0 tests/runtime/test_func_0800d4f0.c
    FUNCS 0800d4f0
    EXTRA_SOURCES tests/runtime/stub_func_0800d4f0_deps.c)

add_lifted_function_test(test_func_08027218 tests/runtime/test_func_08027218.c
    FUNCS 08027218)

add_lifted_function_test(test_func_0802725c tests/runtime/test_func_0802725c.c
    FUNCS 0802725c)

add_lifted_function_test(test_func_080272a8 tests/runtime/test_func_080272a8.c
    FUNCS 080272a8 08027218)

add_lifted_function_test(test_func_080272bc tests/runtime/test_func_080272bc.c
    FUNCS 080272bc 0802725c)

add_lifted_function_test(test_func_080272d0 tests/runtime/test_func_080272d0.c
    FUNCS 080272d0)

add_lifted_function_test(test_func_080273a0 tests/runtime/test_func_080273a0.c
    FUNCS 080273a0)

add_lifted_function_test(test_func_0800d17c_bit1_bit3 tests/runtime/test_func_0800d17c_bit1_bit3.c
    FUNCS 0800d17c 080272a8 080272bc 080272d0 08027218 0802725c
    EXTRA_SOURCES tests/runtime/stub_func_0800d4f0_only.c)

add_lifted_function_test(test_func_0800d17c_bit2 tests/runtime/test_func_0800d17c_bit2.c
    FUNCS 0800d17c 080272a8 080272bc 080272d0 08027218 0802725c
    EXTRA_SOURCES tests/runtime/stub_func_0800d4f0_only.c)

add_lifted_function_test(test_func_0801f168_multipad tests/runtime/test_func_0801f168_multipad.c
    FUNCS 0801f168 0801f0e4)

add_lifted_function_test(test_func_0803d850 tests/runtime/test_func_0803d850.c
    FUNCS 0803d850
    EXTRA_SOURCES tests/runtime/stub_func_0803a1a4.c)

add_lifted_function_test(test_func_0803c58c tests/runtime/test_func_0803c58c.c
    FUNCS 0803c58c)

add_lifted_function_test(test_func_08027dd0 tests/runtime/test_func_08027dd0.c
    FUNCS 08027dd0)

add_lifted_function_test(test_func_08027dc0 tests/runtime/test_func_08027dc0.c
    FUNCS 08027dc0 08027dd0)

add_lifted_function_test(test_func_0801178c tests/runtime/test_func_0801178c.c
    FUNCS 0801178c 08027a48)

add_lifted_function_test(test_func_08011bf8 tests/runtime/test_func_08011bf8.c
    FUNCS 08011bf8 08027a48)

add_lifted_function_test(test_func_08011a20 tests/runtime/test_func_08011a20.c
    FUNCS 08011a20 0801178c 08027a48)

add_lifted_function_test(test_func_08011bd0 tests/runtime/test_func_08011bd0.c
    FUNCS 08011bd0 08011bf8 08027a48)

add_lifted_function_test(test_func_080117bc tests/runtime/test_func_080117bc.c
    FUNCS 080117bc 08011a20 08011bd0 0801178c 08011bf8 08027a48)

add_lifted_function_test(test_func_0801f314 tests/runtime/test_func_0801f314.c
    FUNCS 0801f314)

add_lifted_function_test(test_func_08037c74 tests/runtime/test_func_08037c74.c
    FUNCS 08037c74 08027a48)

add_lifted_function_test(test_func_0801f998 tests/runtime/test_func_0801f998.c
    FUNCS 0801f998)

add_lifted_function_test(test_func_08046fb0 tests/runtime/test_func_08046fb0.c
    FUNCS 08046fb0 0801f998)

add_lifted_function_test(test_func_0801f944 tests/runtime/test_func_0801f944.c
    FUNCS 0801f944)

add_lifted_function_test(test_func_0802d130 tests/runtime/test_func_0802d130.c
    FUNCS 0802d130)

add_lifted_function_test(test_func_0803513c tests/runtime/test_func_0803513c.c
    FUNCS 0803513c)

add_lifted_function_test(test_func_08035164 tests/runtime/test_func_08035164.c
    FUNCS 08035164)

add_lifted_function_test(test_func_08035188 tests/runtime/test_func_08035188.c
    FUNCS 08035188)

add_lifted_function_test(test_func_08035128 tests/runtime/test_func_08035128.c
    FUNCS 08035128 0803513c 08035164 08035188)

add_lifted_function_test(test_func_0801f004 tests/runtime/test_func_0801f004.c
    FUNCS 0801f004)

add_lifted_function_test(test_func_0803807c tests/runtime/test_func_0803807c.c
    FUNCS 0803807c)

add_lifted_function_test(test_func_080458d0 tests/runtime/test_func_080458d0.c
    FUNCS 080458d0)

add_lifted_function_test(test_func_0804ccf0 tests/runtime/test_func_0804ccf0.c
    FUNCS 0804ccf0
    RECORD_DISPATCH)

add_lifted_function_test(test_func_0800dda4 tests/runtime/test_func_0800dda4.c
    FUNCS 0800dda4
    EXTRA_SOURCES tests/runtime/stub_func_0800ddcc.c)

add_lifted_function_test(test_func_0800d600 tests/runtime/test_func_0800d600.c
    FUNCS 0800d600 0800dda4
    EXTRA_SOURCES tests/runtime/stub_func_0800ddcc.c)

add_lifted_function_test(test_func_08011a48 tests/runtime/test_func_08011a48.c
    FUNCS 08011a48
    EXTRA_SOURCES tests/runtime/stub_func_08011a74.c)

add_lifted_function_test(test_func_08044fc0 tests/runtime/test_func_08044fc0.c
    FUNCS 08044fc0 0801f004)

add_lifted_function_test(test_func_0802ead8 tests/runtime/test_func_0802ead8.c
    FUNCS 0802ead8
    EXTRA_SOURCES tests/runtime/stub_func_080278e4.c tests/runtime/stub_func_08024d18.c)

add_lifted_function_test(test_func_08046ef0 tests/runtime/test_func_08046ef0.c
    FUNCS 08046ef0 08027ab4
    EXTRA_SOURCES tests/runtime/stub_func_08047084.c)

add_lifted_function_test(test_func_0803801c tests/runtime/test_func_0803801c.c
    FUNCS 0803801c 0803807c
    EXTRA_SOURCES tests/runtime/stub_func_0803804c.c tests/runtime/stub_func_0804ccb0.c)

add_lifted_function_test(test_func_0801ad2c tests/runtime/test_func_0801ad2c.c
    FUNCS 0801ad2c)

add_lifted_function_test(test_func_08027b20 tests/runtime/test_func_08027b20.c
    FUNCS 08027b20)

add_lifted_function_test(test_func_08041258 tests/runtime/test_func_08041258.c
    FUNCS 08041258
    EXTRA_SOURCES tests/runtime/stub_func_08041258_deps.c)

add_lifted_function_test(test_func_0802d0b8 tests/runtime/test_func_0802d0b8.c
    FUNCS 0802d0b8)

add_lifted_function_test(test_func_08037f54 tests/runtime/test_func_08037f54.c
    FUNCS 08037f54 08027ab4 0803801c 0803807c
    EXTRA_SOURCES tests/runtime/stub_func_0803804c.c tests/runtime/stub_func_0804ccb0.c)

add_lifted_function_test(test_func_08037f94 tests/runtime/test_func_08037f94.c
    FUNCS 08037f94 08037f54 08027ab4 0803801c 0803807c
    EXTRA_SOURCES tests/runtime/stub_func_08037fec.c tests/runtime/stub_func_0803804c.c tests/runtime/stub_func_0804ccb0.c)

add_lifted_function_test(test_func_0803bfc4 tests/runtime/test_func_0803bfc4.c
    FUNCS 0803bfc4
    EXTRA_SOURCES tests/runtime/stub_func_080278e4.c tests/runtime/stub_func_08024d18.c)

add_lifted_function_test(test_func_08037b90 tests/runtime/test_func_08037b90.c
    FUNCS 08037b90 08027a48
    EXTRA_SOURCES tests/runtime/stub_func_08037b90_deps.c)

add_lifted_function_test(test_func_08048a58 tests/runtime/test_func_08048a58.c
    FUNCS 08048a58 0804cd2c 0804cdc0)

add_lifted_function_test(test_func_080272ec tests/runtime/test_func_080272ec.c
    FUNCS 080272ec 0804cd2c 0804cdc0)

add_lifted_function_test(test_func_0801155c tests/runtime/test_func_0801155c.c
    FUNCS 0801155c 080272d0 080272ec 0804cd2c 0804cdc0)

add_lifted_function_test(test_func_08000618 tests/runtime/test_func_08000618.c
    FUNCS 08000618 0804cd14 0804cd18
    RECORD_DISPATCH
    EXTRA_SOURCES tests/runtime/stub_func_08000618_deps.c)

add_lifted_function_test(test_func_08027864 tests/runtime/test_func_08027864.c
    FUNCS 08027864
    EXTRA_SOURCES tests/runtime/stub_func_08027864_deps.c)

add_lifted_function_test(test_func_080278e4 tests/runtime/test_func_080278e4.c
    FUNCS 080278e4 08027a48
    EXTRA_SOURCES tests/runtime/stub_func_08027864_deps.c)

add_lifted_function_test(test_func_080119b0 tests/runtime/test_func_080119b0.c
    FUNCS 080119b0 080278e4 08027a48
    EXTRA_SOURCES tests/runtime/stub_func_08027864_deps.c)

add_lifted_function_test(test_func_08026908 tests/runtime/test_func_08026908.c
    FUNCS 08026908 080278e4 08027a48
    EXTRA_SOURCES tests/runtime/stub_func_08027864_deps.c)

add_lifted_function_test(test_func_0802c6b0 tests/runtime/test_func_0802c6b0.c
    FUNCS 0802c6b0 08027864
    EXTRA_SOURCES tests/runtime/stub_func_08027864_deps.c)

# Las 6 funciones mal delimitadas (lector de bitstream Elias-gamma con
# multiples entradas y cola compartida, ver docs/DECISIONS.md
# 2026-10-19): se generan con
# "python tools/lifter/lift.py --function <dir> --range-end <dir_fin>"
# en vez del flujo normal (requieren ExportPcodeRange.java, no
# Function de Ghidra -- ver tools/lifter/lift.py --help).
add_lifted_function_test(test_func_08000334 tests/runtime/test_func_08000334.c
    FUNCS 08000334)

add_lifted_function_test(test_func_080003ac tests/runtime/test_func_080003ac.c
    FUNCS 080003ac)

add_lifted_function_test(test_func_080003c8 tests/runtime/test_func_080003c8.c
    FUNCS 080003c8)

add_lifted_function_test(test_func_030033b8 tests/runtime/test_func_030033b8.c
    FUNCS 030033b8)

add_lifted_function_test(test_func_03003430 tests/runtime/test_func_03003430.c
    FUNCS 03003430)

add_lifted_function_test(test_func_0300344c tests/runtime/test_func_0300344c.c
    FUNCS 0300344c)
