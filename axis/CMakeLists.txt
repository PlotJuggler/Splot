# SPDX-License-Identifier: Apache-2.0
# splot_axis: tick positions and tick labels. Depends on Qt6 Core only, not on the splot target.
find_package(Qt6 QUIET COMPONENTS Core)
if(NOT Qt6_FOUND)
    message(STATUS "Qt6 Core not found - splot_axis disabled")
    return()
endif()

add_library(splot_axis STATIC
    src/linear_scale_engine.cpp
    src/scale_div.cpp
    src/tick_label.cpp
    src/time_scale_engine.cpp
)
target_include_directories(splot_axis PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(splot_axis PUBLIC Qt6::Core PRIVATE splot_warnings)
set_target_properties(splot_axis PROPERTIES CXX_STANDARD 17)

if(NOT SPLOT_BUILD_TESTS)
    return()
endif()

add_executable(test_axis tests/scale_engine_test.cpp tests/tick_label_test.cpp)
target_link_libraries(test_axis PRIVATE splot_axis GTest::gtest_main splot_warnings)
set_target_properties(test_axis PROPERTIES CXX_STANDARD 17)
gtest_discover_tests(test_axis TEST_PREFIX "axis.")
