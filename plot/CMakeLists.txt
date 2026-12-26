# SPDX-License-Identifier: Apache-2.0
# splot_plot: the plot widget with its two axes and a raster canvas. Depends on Qt6 Widgets and the
# sibling folders, not on the splot target.
find_package(Qt6 QUIET COMPONENTS Widgets)
# Also built from another project with add_subdirectory(<splot>/plot), after <splot>/axis, scene,
# interaction and painter: the root's warning flags are optional.
if(NOT TARGET splot_warnings)
    add_library(splot_warnings INTERFACE)
endif()
if(NOT TARGET splot_interaction OR NOT TARGET splot_painter OR NOT Qt6Widgets_FOUND)
    message(STATUS "splot_interaction, splot_painter or Qt6 Widgets not found - splot_plot disabled")
    return()
endif()

add_library(splot_plot STATIC
    include/splot/plot/axis_widget.h
    include/splot/plot/plot.h
    include/splot/plot/raster_canvas.h
    src/axis_widget.cpp
    src/plot.cpp
    src/raster_canvas.cpp
)
target_include_directories(splot_plot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(splot_plot
    PUBLIC splot_interaction splot_layout splot_scene Qt6::Widgets PRIVATE splot_painter splot_warnings)
set_target_properties(splot_plot PROPERTIES CXX_STANDARD 17 AUTOMOC ON)

if(NOT SPLOT_BUILD_TESTS OR NOT TARGET qwt_reference_items)
    return()
endif()

find_package(Qt6 REQUIRED COMPONENTS Test)
add_executable(test_plot_widget tests/plot_test.cpp)
target_link_libraries(test_plot_widget PRIVATE splot_plot Qt6::Test GTest::gtest splot_warnings)
set_target_properties(test_plot_widget PROPERTIES CXX_STANDARD 17 AUTOMOC ON)
gtest_discover_tests(test_plot_widget TEST_PREFIX "plot.")

# QwtPlot is the reference. TEST ONLY: Qwt's licence (LGPL-based) must not reach a library target.
# axis/ and painter/ build it.
add_executable(test_plot_widget_qwt_differential tests/qwt_plot_differential_test.cpp)
target_include_directories(test_plot_widget_qwt_differential PRIVATE ../axis/tests ../painter/tests)
target_compile_definitions(test_plot_widget_qwt_differential
    PRIVATE FAILED_IMAGE_DIR="${CMAKE_CURRENT_BINARY_DIR}/failed_images")
target_link_libraries(test_plot_widget_qwt_differential
    PRIVATE splot_plot splot_painter qwt_reference_items GTest::gtest splot_warnings)
set_target_properties(test_plot_widget_qwt_differential PROPERTIES CXX_STANDARD 17 AUTOMOC ON)
gtest_discover_tests(test_plot_widget_qwt_differential TEST_PREFIX "plot.")
# Again on a screen with two device pixels per pixel.
gtest_discover_tests(test_plot_widget_qwt_differential TEST_PREFIX "plot.dpr2."
    TEST_LIST plot_dpr2_tests PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
