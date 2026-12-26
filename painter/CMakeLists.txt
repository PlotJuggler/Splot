# SPDX-License-Identifier: Apache-2.0
# splot_painter: draws a splot::Scene with QPainter. Depends on Qt6 Gui and splot_scene, not on the
# splot target.
# Also built from another project with add_subdirectory(<splot>/painter), after <splot>/axis and
# <splot>/scene: the root's warning flags are optional.
if(NOT TARGET splot_warnings)
    add_library(splot_warnings INTERFACE)
endif()
find_package(Qt6 QUIET COMPONENTS Gui)  # imported targets are visible in one directory only
if(NOT TARGET splot_scene OR NOT Qt6Gui_FOUND)
    message(STATUS "splot_scene or Qt6 Gui not found - splot_painter disabled")
    return()
endif()

add_library(splot_painter STATIC
    include/splot/painter/scene_painter.h
    src/pixel_path.h
    src/scene_painter.cpp
    src/symbol_stamp.cpp
    src/symbol_stamp.h
)
# splot_scene names Qt6::Gui, which scene/ does not look up, so CMake refuses to link it from here:
# take its headers and link what it stands for.
target_include_directories(splot_painter PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    $<TARGET_PROPERTY:splot_scene,INTERFACE_INCLUDE_DIRECTORIES>
)
target_link_libraries(splot_painter PUBLIC splot_layout Qt6::Gui PRIVATE splot_warnings)
set_target_properties(splot_painter PROPERTIES CXX_STANDARD 17)

if(NOT SPLOT_BUILD_TESTS OR NOT TARGET qwt_reference_plot)
    return()
endif()

add_executable(test_painter tests/pixel_path_test.cpp tests/scene_painter_test.cpp)
target_include_directories(test_painter PRIVATE src)
target_link_libraries(test_painter PRIVATE splot_painter GTest::gtest splot_warnings)
set_target_properties(test_painter PROPERTIES CXX_STANDARD 17)
gtest_discover_tests(test_painter TEST_PREFIX "painter.")

# Qwt's plot items, the reference of the differential test. TEST ONLY: Qwt's licence (LGPL-based)
# must not reach a library target. axis/ fetches Qwt and builds QwtPlot.
find_package(Qt6 REQUIRED COMPONENTS Concurrent)
FetchContent_GetProperties(qwt_reference SOURCE_DIR QWT_REFERENCE_DIR)
set(QWT_ITEM_SOURCES
    qwt_bezier
    qwt_curve_fitter
    qwt_plot_curve
    qwt_plot_grid
    qwt_plot_marker
    qwt_plot_seriesitem
    qwt_point_mapper
    qwt_series_data
    qwt_spline
    qwt_spline_basis
    qwt_spline_cubic
    qwt_spline_curve_fitter
    qwt_spline_local
    qwt_spline_parametrization
    qwt_spline_pleasing
    qwt_symbol
)
list(TRANSFORM QWT_ITEM_SOURCES PREPEND ${QWT_REFERENCE_DIR}/src/)
list(TRANSFORM QWT_ITEM_SOURCES APPEND .cpp)
add_library(qwt_reference_items STATIC EXCLUDE_FROM_ALL ${QWT_ITEM_SOURCES})
target_compile_definitions(qwt_reference_items PRIVATE QWT_NO_SVG)
target_compile_options(qwt_reference_items PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>)
target_link_libraries(qwt_reference_items PUBLIC qwt_reference_plot Qt6::Concurrent)

add_executable(test_painter_qwt_differential tests/qwt_painter_differential_test.cpp)
target_include_directories(test_painter_qwt_differential PRIVATE ../axis/tests)
target_compile_definitions(test_painter_qwt_differential
    PRIVATE FAILED_IMAGE_DIR="${CMAKE_CURRENT_BINARY_DIR}/failed_images")
target_link_libraries(test_painter_qwt_differential
    PRIVATE splot_painter qwt_reference_items GTest::gtest splot_warnings)
set_target_properties(test_painter_qwt_differential PROPERTIES CXX_STANDARD 17)
gtest_discover_tests(test_painter_qwt_differential TEST_PREFIX "painter.")

# Prints paint times; run by hand, not by ctest.
add_executable(bench_painter tests/paint_benchmark.cpp)
target_link_libraries(bench_painter PRIVATE splot_painter qwt_reference_items splot_warnings)
set_target_properties(bench_painter PROPERTIES CXX_STANDARD 17)
