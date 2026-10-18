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
)

target_include_directories(sims_recomp PRIVATE src)

if(MSVC)
    target_compile_options(sims_recomp PRIVATE /W4)
else()
    target_compile_options(sims_recomp PRIVATE -Wall -Wextra)
endif()

# SDL2 se integra como dependencia (via CMake FetchContent) cuando empiece
# la Fase 4 (runtime / capa de plataforma). Ver docs/DECISIONS.md.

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

# Tests de funciones lifteadas: generated/ nunca se commitea (contiene
# codigo derivado de la ROM, ver CLAUDE.md principio 5), asi que cada uno
# tiene que regenerarse localmente con tools/lifter/lift.py antes de que
# el target exista. Si el .c generado no esta, se omite con un aviso en
# vez de fallar la configuracion entera.
set(LIFTED_FUNC_08000288 "${CMAKE_SOURCE_DIR}/generated/func_08000288.c")
if(EXISTS "${LIFTED_FUNC_08000288}")
    add_executable(test_func_08000288
        tests/runtime/test_func_08000288.c
        tests/runtime/mem_test_double.c
        tests/runtime/dispatch_stub.c
        "${LIFTED_FUNC_08000288}"
    )
    target_include_directories(test_func_08000288 PRIVATE src/runtime)
    if(MSVC)
        target_compile_options(test_func_08000288 PRIVATE /W4)
    else()
        target_compile_options(test_func_08000288 PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME func_08000288 COMMAND test_func_08000288)
else()
    message(STATUS "generated/func_08000288.c no existe -- correr "
        "'python tools/lifter/lift.py --function 08000288' para generarlo "
        "y habilitar el test func_08000288")
endif()
