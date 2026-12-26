cmake_minimum_required(VERSION 3.20)
project(splot VERSION 0.1.0 LANGUAGES C CXX)

# Enable Objective-C++ on macOS for Sokol Metal backend
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    enable_language(OBJCXX)
endif()

# C++ Standard (C++20 required for designated initializers used by Sokol)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile_commands.json for tooling
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(SPLOT_BUILD_EXAMPLES "Build examples" ON)
option(SPLOT_BUILD_TUTORIALS "Build tutorials" ON)
option(SPLOT_BUILD_BENCHMARKS "Build benchmarks" ON)
option(SPLOT_BUILD_TESTS "Build tests" ON)
option(SPLOT_BUILD_AXIS "Build the axis scale engines (needs Qt6 Core)" ON)
option(SPLOT_REQUIRE_AXIS "Fail when Qt6 is missing instead of skipping the axis code or its tests" OFF)
# Qt6 option moved after dependencies section (auto-detected)
option(SPLOT_WARNINGS_AS_ERRORS "Treat warnings as errors" ON)

# Compiler warnings - using modern CMake interface library
# This allows targets to opt-in to strict warnings without affecting dependencies
add_library(splot_warnings INTERFACE)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(splot_warnings INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wsign-conversion
        -Wshadow
        -Wnon-virtual-dtor
        -Wold-style-cast
        -Wcast-align
        -Wunused
        -Woverloaded-virtual
        -Wformat=2
        -Wnull-dereference
        -Wdouble-promotion
    )
    # GCC-specific warnings
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(splot_warnings INTERFACE
            -Wduplicated-cond
            -Wduplicated-branches
            -Wlogical-op
            -Wuseless-cast
        )
    endif()
    # Clang-specific warnings
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        target_compile_options(splot_warnings INTERFACE
            -Wshadow-all
        )
    endif()
    if(SPLOT_WARNINGS_AS_ERRORS)
        target_compile_options(splot_warnings INTERFACE -Werror)
    endif()
elseif(MSVC)
    target_compile_options(splot_warnings INTERFACE
        /W4
        /permissive-
        /w14640  # thread-unsafe static member initialization
        /w14826  # conversion is sign-extended
        /w14905  # wide string literal cast
        /w14906  # string literal cast
        /w14928  # illegal copy-initialization
    )
    if(SPLOT_WARNINGS_AS_ERRORS)
        target_compile_options(splot_warnings INTERFACE /WX)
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

# nlohmann/json - header-only JSON library (for visual regression tests)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

# Platform-specific libraries for Sokol
if(EMSCRIPTEN)
    # No platform libraries needed for WASM - WebGL is implicit
    set(SOKOL_PLATFORM_LIBS "")
    # Emscripten-specific link flags (only for linking, not compilation)
    set(EMSCRIPTEN_FLAGS
        "-sUSE_WEBGL2=1"
        "-sWASM=1"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sNO_EXIT_RUNTIME=1"
    )
    # Only add to link options, not compile options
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

# GLAD library (OpenGL loader) - external dependency, exclude from warnings
add_library(glad STATIC external/glad/src/glad.c)
target_include_directories(glad SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include)
# Don't apply strict warnings to external glad library

# Splot library
set(SPLOT_SOURCES
    src/renderer.cpp
    src/line_renderer.cpp
    src/marker_renderer.cpp
    src/m4_decimation.cpp
    src/scale_map.cpp
    src/scale_engine.cpp
    src/plot_area.cpp
    src/plot_series_data.cpp
    src/plot_curve_base.cpp
    src/curve_styles.cpp
    src/screenshot.cpp
    src/plot_magnifier.cpp
    src/plot_panner.cpp
    src/tick_label_formatter.cpp
    src/text_renderer.cpp
    src/plot_axis.cpp
    src/plot_grid.cpp
    src/plot_zoomer.cpp
    src/curve_tracker.cpp
    src/sokol_adapter.cpp
    src/fonts/roboto_regular.cpp
    src/legend_item.cpp
    src/plot_legend.cpp
    src/plot_marker.cpp
    src/plot_text.cpp
    src/plot_exporter.cpp
    src/plot.cpp
    src/streaming_buffer.cpp
)

# macOS with Metal requires Objective-C++ compilation for files that include Sokol
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set_source_files_properties(${SPLOT_SOURCES} PROPERTIES LANGUAGE OBJCXX)
endif()

add_library(splot STATIC ${SPLOT_SOURCES})
target_include_directories(splot PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/external/stb
    ${CMAKE_CURRENT_SOURCE_DIR}/external/cli11
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
    ${sokol_SOURCE_DIR}/util
    ${sokol_SOURCE_DIR}/tests/ext
)
target_link_libraries(splot PUBLIC sokol cglm glad PRIVATE splot_warnings)
target_compile_definitions(splot PUBLIC ${SOKOL_BACKEND_DEFINE})

# Subdirectories
if(SPLOT_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(SPLOT_BUILD_TUTORIALS)
    add_subdirectory(tutorials)
endif()

if(SPLOT_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

# Tests are disabled for WASM builds
if(SPLOT_BUILD_TESTS AND NOT EMSCRIPTEN)
    enable_testing()
    add_subdirectory(tests)
endif()

# Axis scale engines. After tests/, which provides GoogleTest, and before the Qt5 lookup below,
# whose imported targets this directory would inherit.
if(SPLOT_BUILD_AXIS)
    add_subdirectory(axis)
    add_subdirectory(scene)
    add_subdirectory(interaction)
    add_subdirectory(painter)
    add_subdirectory(plot)
endif()

# Qt5 support (optional, uses system Qt5)
# Qt is auto-detected unless explicitly disabled
option(SPLOT_WITH_QT "Build Qt5 integration (auto-detected if not specified)" ON)

if(SPLOT_WITH_QT AND NOT EMSCRIPTEN)
    find_package(Qt5 QUIET COMPONENTS Widgets)
    if(Qt5_FOUND)
        message(STATUS "Qt5 found (version ${Qt5_VERSION}) - Qt integration enabled")
        set(SPLOT_QT_AVAILABLE TRUE)
    else()
        message(STATUS "Qt5 not found - Qt integration disabled")
        set(SPLOT_QT_AVAILABLE FALSE)
    endif()
else()
    set(SPLOT_QT_AVAILABLE FALSE)
    if(EMSCRIPTEN)
        message(STATUS "Qt integration disabled for WASM builds")
    elseif(NOT SPLOT_WITH_QT)
        message(STATUS "Qt integration disabled by user")
    endif()
endif()

# splot_qt library (optional Qt integration)
# All Qt-specific code is in the qt/ subdirectory
if(SPLOT_QT_AVAILABLE)
    add_subdirectory(qt)
endif()

# Build Qt examples only if Qt is available
if(SPLOT_QT_AVAILABLE AND SPLOT_BUILD_EXAMPLES)
    add_subdirectory(examples/qt)
endif()
