cmake_minimum_required(VERSION 3.20)
project(splot VERSION 0.1.0 LANGUAGES C CXX)

# C++ Standard (C++20 required for designated initializers used by Sokol)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile_commands.json for tooling
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(SPLOT_BUILD_EXAMPLES "Build examples" ON)
option(SPLOT_BUILD_BENCHMARKS "Build benchmarks" ON)
option(SPLOT_BUILD_TESTS "Build tests" ON)
option(SPLOT_BUILD_QT_EXAMPLES "Build Qt6 integration examples (requires Qt6)" OFF)
option(SPLOT_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)

# Compiler warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wsign-conversion
        -Wno-unused-parameter
    )
    if(SPLOT_WARNINGS_AS_ERRORS)
        add_compile_options(-Werror)
    endif()
elseif(MSVC)
    add_compile_options(/W4)
    if(SPLOT_WARNINGS_AS_ERRORS)
        add_compile_options(/WX)
    endif()
endif()

# Find dependencies via Conan (if available) or FetchContent
include(FetchContent)

# Sokol - header-only graphics library
FetchContent_Declare(
    sokol
    GIT_REPOSITORY https://github.com/floooh/sokol.git
    GIT_TAG master
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(sokol)

# Create interface library for Sokol headers
add_library(sokol INTERFACE)
target_include_directories(sokol SYSTEM INTERFACE ${sokol_SOURCE_DIR})

# cglm - header-only math library
FetchContent_Declare(
    cglm
    GIT_REPOSITORY https://github.com/recp/cglm.git
    GIT_TAG v0.9.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(cglm)

# Platform-specific libraries for Sokol
if(EMSCRIPTEN)
    # No platform libraries needed for WASM - WebGL is implicit
    set(SOKOL_PLATFORM_LIBS "")
    # Emscripten-specific compile/link flags
    set(EMSCRIPTEN_FLAGS
        "-sUSE_WEBGL2=1"
        "-sWASM=1"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sNO_EXIT_RUNTIME=1"
    )
    add_compile_options(${EMSCRIPTEN_FLAGS})
    add_link_options(${EMSCRIPTEN_FLAGS})
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(X11 REQUIRED)
    find_package(OpenGL REQUIRED)
    set(SOKOL_PLATFORM_LIBS
        X11::X11
        X11::Xi
        X11::Xcursor
        OpenGL::GL
        ${CMAKE_DL_LIBS}
        pthread
    )
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    find_library(COCOA_LIBRARY Cocoa REQUIRED)
    find_library(QUARTZCORE_LIBRARY QuartzCore REQUIRED)
    find_library(METAL_LIBRARY Metal REQUIRED)
    find_library(METALKIT_LIBRARY MetalKit REQUIRED)
    set(SOKOL_PLATFORM_LIBS
        ${COCOA_LIBRARY}
        ${QUARTZCORE_LIBRARY}
        ${METAL_LIBRARY}
        ${METALKIT_LIBRARY}
    )
elseif(WIN32)
    set(SOKOL_PLATFORM_LIBS
        kernel32
        user32
        gdi32
        dxgi
        d3d11
    )
endif()

# Determine Sokol backend define
if(EMSCRIPTEN)
    set(SOKOL_BACKEND_DEFINE "SOKOL_GLES3")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(SOKOL_BACKEND_DEFINE "SOKOL_GLCORE")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(SOKOL_BACKEND_DEFINE "SOKOL_METAL")
elseif(WIN32)
    set(SOKOL_BACKEND_DEFINE "SOKOL_D3D11")
endif()

# Splot library
add_library(splot STATIC
    src/renderer.cpp
)
target_include_directories(splot PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(splot PUBLIC sokol cglm)
target_compile_definitions(splot PUBLIC ${SOKOL_BACKEND_DEFINE})

# Subdirectories
if(SPLOT_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(SPLOT_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

# Tests are disabled for WASM builds
if(SPLOT_BUILD_TESTS AND NOT EMSCRIPTEN)
    enable_testing()
    add_subdirectory(tests)
endif()

# Qt6 examples (optional, uses system Qt6)
if(SPLOT_BUILD_QT_EXAMPLES AND NOT EMSCRIPTEN)
    find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGLWidgets)
    add_subdirectory(examples/qt)
endif()
