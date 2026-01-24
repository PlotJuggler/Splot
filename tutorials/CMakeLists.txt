# Tutorials CMakeLists.txt
# Reuses the same helper pattern from examples/CMakeLists.txt

function(add_splot_tutorial name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE splot splot_warnings ${SOKOL_PLATFORM_LIBS})
    target_include_directories(${name} PRIVATE ${CMAKE_SOURCE_DIR}/external)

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
        )
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_compile_definitions(${name} PRIVATE SOKOL_GLCORE)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        target_compile_definitions(${name} PRIVATE SOKOL_METAL)
    elseif(WIN32)
        target_compile_definitions(${name} PRIVATE SOKOL_D3D11)
    endif()
endfunction()

add_splot_tutorial(01_hello_plot)
add_splot_tutorial(02_multiple_curves)
add_splot_tutorial(03_curve_styles)
add_splot_tutorial(04_interaction)
add_splot_tutorial(05_axes_and_grid)
add_splot_tutorial(06_interactive_legends)
add_splot_tutorial(07_custom_ranges)
add_splot_tutorial(08_large_datasets)
add_splot_tutorial(09_streaming)
