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
