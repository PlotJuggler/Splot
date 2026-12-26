# SPDX-License-Identifier: Apache-2.0
# splot_interaction: zoom, pan and wheel on a plot canvas. Depends on Qt6 Widgets and splot_layout, not
# on the splot target.
find_package(Qt6 QUIET COMPONENTS Widgets)
# Also built from another project with add_subdirectory(<splot>/interaction), after <splot>/axis: the
# root's warning flags are optional.
if(NOT TARGET splot_warnings)
    add_library(splot_warnings INTERFACE)
endif()
if(NOT TARGET splot_layout OR NOT Qt6Widgets_FOUND)
    message(STATUS "splot_layout or Qt6 Widgets not found - splot_interaction disabled")
    return()
endif()

add_library(splot_interaction STATIC
    include/splot/interaction/canvas_tool.h
    include/splot/interaction/magnifier.h
    include/splot/interaction/panner.h
    include/splot/interaction/zoomer.h
    src/canvas_tool.cpp
    src/magnifier.cpp
    src/panner.cpp
    src/zoomer.cpp
)
target_include_directories(splot_interaction PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(splot_interaction PUBLIC splot_layout Qt6::Widgets PRIVATE splot_warnings)
set_target_properties(splot_interaction PROPERTIES CXX_STANDARD 17 AUTOMOC ON)

if(NOT SPLOT_BUILD_TESTS)
    return()
endif()

add_executable(test_interaction tests/interaction_test.cpp)
target_link_libraries(test_interaction PRIVATE splot_interaction GTest::gtest splot_warnings)
set_target_properties(test_interaction PROPERTIES CXX_STANDARD 17)
gtest_discover_tests(test_interaction TEST_PREFIX "interaction.")
