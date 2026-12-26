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

# splot_layout: sizes of the axes from their labels, and the place of canvas and axes in a plot. Adds
# Qt6 Gui, for the fonts.
find_package(Qt6 QUIET COMPONENTS Gui)
if(NOT Qt6Gui_FOUND)
    message(STATUS "Qt6 Gui not found - splot_layout disabled")
else()
    add_library(splot_layout STATIC src/axis_metrics.cpp src/plot_layout.cpp)
    target_link_libraries(splot_layout PUBLIC splot_axis Qt6::Gui PRIVATE splot_warnings)
    set_target_properties(splot_layout PROPERTIES CXX_STANDARD 17)
endif()

if(NOT SPLOT_BUILD_TESTS)
    return()
endif()

add_executable(test_axis tests/scale_engine_test.cpp tests/tick_label_test.cpp)
target_link_libraries(test_axis PRIVATE splot_axis GTest::gtest_main splot_warnings)
set_target_properties(test_axis PROPERTIES CXX_STANDARD 17)
gtest_discover_tests(test_axis TEST_PREFIX "axis.")

# Qwt, the reference of the differential test. TEST ONLY: its licence (LGPL-based) must not reach a
# library target.
FetchContent_Declare(
    qwt_reference
    URL https://downloads.sourceforge.net/project/qwt/qwt/6.3.0/qwt-6.3.0.tar.bz2
    URL_HASH SHA256=dcb085896c28aaec5518cbc08c0ee2b4e60ada7ac929d82639f6189851a6129a
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR no-cmake-project  # Qwt builds with qmake: fetch the sources only
)
FetchContent_MakeAvailable(qwt_reference)

set(QWT_SRC ${qwt_reference_SOURCE_DIR}/src)
add_library(qwt_reference_scales STATIC EXCLUDE_FROM_ALL
    ${QWT_SRC}/qwt_date.cpp
    ${QWT_SRC}/qwt_date_scale_engine.cpp
    ${QWT_SRC}/qwt_interval.cpp
    ${QWT_SRC}/qwt_math.cpp
    ${QWT_SRC}/qwt_scale_div.cpp
    ${QWT_SRC}/qwt_scale_engine.cpp
    ${QWT_SRC}/qwt_transform.cpp
)
target_include_directories(qwt_reference_scales SYSTEM PUBLIC ${QWT_SRC})
target_compile_options(qwt_reference_scales PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>)
target_link_libraries(qwt_reference_scales PUBLIC Qt6::Core)

add_executable(test_axis_qwt_differential tests/qwt_differential_test.cpp)
target_link_libraries(test_axis_qwt_differential
    PRIVATE splot_axis qwt_reference_scales GTest::gtest_main splot_warnings)
set_target_properties(test_axis_qwt_differential PROPERTIES CXX_STANDARD 17)
gtest_discover_tests(test_axis_qwt_differential TEST_PREFIX "axis.")
