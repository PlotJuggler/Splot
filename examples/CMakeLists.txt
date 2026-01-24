# Examples CMakeLists.txt

# Helper function to create example executables
function(add_splot_example name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE splot splot_warnings ${SOKOL_PLATFORM_LIBS})
    target_include_directories(${name} PRIVATE ${CMAKE_SOURCE_DIR}/external)

    # macOS with Metal requires Objective-C++ compilation
    if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        set_source_files_properties(${name}.cpp PROPERTIES LANGUAGE OBJCXX)
    endif()

    # Sokol requires specific defines per platform
    if(EMSCRIPTEN)
        # WebGL2 uses GLES3 backend in Sokol
        target_compile_definitions(${name} PRIVATE SOKOL_GLES3)
        # Generate HTML file alongside WASM/JS
        set_target_properties(${name} PROPERTIES SUFFIX ".html")
        # Emscripten link flags for the example
        target_link_options(${name} PRIVATE
            "-sUSE_WEBGL2=1"
            "-sFULL_ES3=1"
            "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/shell.html"
        )
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_compile_definitions(${name} PRIVATE SOKOL_GLCORE)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        target_compile_definitions(${name} PRIVATE SOKOL_METAL)
    elseif(WIN32)
        target_compile_definitions(${name} PRIVATE SOKOL_D3D11)
    endif()
endfunction()

# Example 01: Basic window with Sokol
add_splot_example(01_window)

# Example 02: Colored triangle with Renderer class
add_splot_example(02_triangle)

# Example 03: Antialiased line rendering with LineRenderer class
add_splot_example(03_lines)

# Example 04: Min-Max decimation for large datasets
add_splot_example(04_decimation)

# Example 05: Coordinate system and transformation
add_splot_example(05_coordinates)

# Example 06: Curve rendering with all styles
add_splot_example(06_curves)

# Example 07: Marker rendering debug (all shapes and sizes)
add_splot_example(07_markers)

# Example 08: Single marker minimal test
add_splot_example(08_single_marker)

# Example 09: Interactive zoom with PlotMagnifier
add_splot_example(09_zoom)

# Example 10: Pan and zoom combined
add_splot_example(10_pan)

# Example 11: Axis rendering with ticks and labels
add_splot_example(11_axes)

# Example 12: Line width test
add_splot_example(12_line_width_test)

# Example 13: Grid rendering (M2.4)
add_splot_example(13_grid)

# Example 14: Full interaction demo (M3.3)
add_splot_example(14_tracker)

# Example 15: Legend demo (M4.1)
add_splot_example(15_legend)

# Example 16: Annotations demo (M4.2)
add_splot_example(16_annotations)

# Example 17: Curve tracker demo (mouse tracking with tooltip)
add_splot_example(17_curve_tracker)

# Example 18: Export demo (PNG/JPEG export at arbitrary resolutions)
add_splot_example(18_export)

# Example 19: Streaming performance demo (M5.3)
add_splot_example(19_streaming)

# Example 20: M4 vs Min-Max comparison (M5.5)
add_splot_example(20_m4_comparison)

# Example 21: Million Points Demo (M5.7)
add_splot_example(21_million_points)

# Example 22: Decimation pixel-perfect test
add_splot_example(22_decimation_test)

# Example 23: High-level Plot API demo
add_splot_example(23_plot_simple)
