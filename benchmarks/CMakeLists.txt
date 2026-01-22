# Benchmarks CMakeLists.txt

# Helper function to create benchmark executables
function(add_splot_benchmark name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE splot splot_warnings ${SOKOL_PLATFORM_LIBS})

    # macOS with Metal requires Objective-C++ compilation
    if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        set_source_files_properties(${name}.cpp PROPERTIES LANGUAGE OBJCXX)
    endif()

    # Sokol requires specific defines per platform
    if(EMSCRIPTEN)
        target_compile_definitions(${name} PRIVATE SOKOL_GLES3)
        set_target_properties(${name} PROPERTIES SUFFIX ".html")
        target_link_options(${name} PRIVATE
            "-sUSE_WEBGL2=1"
            "-sFULL_ES3=1"
            "--shell-file=${CMAKE_SOURCE_DIR}/examples/shell.html"
        )
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_compile_definitions(${name} PRIVATE SOKOL_GLCORE)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        target_compile_definitions(${name} PRIVATE SOKOL_METAL)
    elseif(WIN32)
        target_compile_definitions(${name} PRIVATE SOKOL_D3D11)
    endif()
endfunction()

# Benchmark: Draw calls performance
add_splot_benchmark(bench_draw_calls)

# Benchmark: Line rendering performance
add_splot_benchmark(bench_lines)

# Benchmark: MinMax tree and decimation (console-based, no Sokol)
add_executable(bench_minmax bench_minmax.cpp)
target_link_libraries(bench_minmax PRIVATE splot splot_warnings)

# Benchmark: Coordinate transform performance (console-based, no Sokol)
add_executable(bench_transform bench_transform.cpp)
target_link_libraries(bench_transform PRIVATE splot splot_warnings)

# Benchmark: Zoom responsiveness (console-based, no Sokol)
add_executable(bench_zoom bench_zoom.cpp)
target_link_libraries(bench_zoom PRIVATE splot splot_warnings)

# Benchmark: Curve rendering performance (M2.2)
# Uses CLI11 for command-line args and screenshot support
add_splot_benchmark(bench_curves)
target_include_directories(bench_curves PRIVATE ${CMAKE_SOURCE_DIR}/external/cli11)
