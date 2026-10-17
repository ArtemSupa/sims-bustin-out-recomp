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
