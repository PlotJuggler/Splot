# Visual Regression Tests CMakeLists.txt

# On macOS, visual test files need Objective-C++ for Metal backend
if(APPLE)
    set(VISUAL_TEST_LANG OBJCXX)
else()
    set(VISUAL_TEST_LANG CXX)
endif()

# Image comparison library
add_library(splot_image_compare STATIC
    image_compare.cpp
    html_report.cpp
)
target_include_directories(splot_image_compare
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${PROJECT_SOURCE_DIR}/external/stb
)
target_link_libraries(splot_image_compare
    PUBLIC splot  # For stb_image_write implementation from screenshot.cpp
    PRIVATE splot_warnings
)
if(APPLE)
    set_source_files_properties(image_compare.cpp html_report.cpp
        PROPERTIES LANGUAGE ${VISUAL_TEST_LANG})
endif()

# Visual regression test runner
add_executable(visual_regression_tests
    visual_regression_runner.cpp
)
target_link_libraries(visual_regression_tests
    PRIVATE
        splot_image_compare
        nlohmann_json::nlohmann_json
        splot_warnings
)
if(APPLE)
    set_source_files_properties(visual_regression_runner.cpp
        PROPERTIES LANGUAGE ${VISUAL_TEST_LANG})
endif()

# Register with CTest
add_test(NAME visual_regression
    COMMAND visual_regression_tests
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

# Helper function to add a visual test executable
function(add_visual_test NAME)
    set(TARGET_NAME test_visual_${NAME})
    set(SOURCE_FILE test_visual_${NAME}.cpp)

    if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE_FILE})
        message(STATUS "Visual test source not found: ${SOURCE_FILE}")
        return()
    endif()

    add_executable(${TARGET_NAME} ${SOURCE_FILE})
    target_link_libraries(${TARGET_NAME}
        PRIVATE
            splot
            splot_image_compare
            nlohmann_json::nlohmann_json
            ${SOKOL_PLATFORM_LIBS}
            splot_warnings
    )
    target_include_directories(${TARGET_NAME}
        PRIVATE
            ${sokol_SOURCE_DIR}
            ${PROJECT_SOURCE_DIR}/external/stb
            ${PROJECT_SOURCE_DIR}/external/cli11
    )
    target_compile_definitions(${TARGET_NAME} PRIVATE ${SOKOL_BACKEND_DEFINE})
    if(MSVC)
        target_compile_definitions(${TARGET_NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()

    if(APPLE)
        set_source_files_properties(${SOURCE_FILE}
            PROPERTIES LANGUAGE ${VISUAL_TEST_LANG})
    endif()
endfunction()

# Add visual test executables
add_visual_test(lines)
add_visual_test(curves)
add_visual_test(axes)
add_visual_test(grid)
add_visual_test(markers)
add_visual_test(legend)
add_visual_test(text)
add_visual_test(decimation)
add_visual_test(decimation_identity)
add_visual_test(diagonal_line)
add_visual_test(large_batch)

# Analytical diagonal line tests (self-validating, no reference image needed)
add_test(NAME diagonal_line_raw
    COMMAND test_visual_diagonal_line
        --output ${CMAKE_BINARY_DIR}/tests/visual/visual_output/diagonal_line_raw.png
        --raw
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

add_test(NAME diagonal_line_decimated
    COMMAND test_visual_diagonal_line
        --output ${CMAKE_BINARY_DIR}/tests/visual/visual_output/diagonal_line_decimated.png
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
