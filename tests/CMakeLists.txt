# Tests CMakeLists.txt

# Tests will be added as features are implemented
# For now, create a placeholder test

# Find or fetch Google Test
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
    GIT_SHALLOW TRUE
)
# Prevent GoogleTest from overriding compiler/linker options
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

# Placeholder test to verify test infrastructure works
add_executable(test_placeholder test_placeholder.cpp)
target_link_libraries(test_placeholder PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_placeholder)

# M4 decimation tests
add_executable(test_m4_decimation test_m4_decimation.cpp)
target_link_libraries(test_m4_decimation PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_m4_decimation)

# ScaleMap tests
add_executable(test_scale_map test_scale_map.cpp)
target_link_libraries(test_scale_map PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_scale_map)

# PlotArea tests
add_executable(test_plot_area test_plot_area.cpp)
target_link_libraries(test_plot_area PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_plot_area)

# PlotMagnifier tests
add_executable(test_plot_magnifier test_plot_magnifier.cpp)
target_link_libraries(test_plot_magnifier PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_plot_magnifier)

# PlotPanner tests
add_executable(test_plot_panner test_plot_panner.cpp)
target_link_libraries(test_plot_panner PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_plot_panner)

# ScaleEngine tests
add_executable(test_scale_engine test_scale_engine.cpp)
target_link_libraries(test_scale_engine PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_scale_engine)

# TickLabelFormatter tests
add_executable(test_tick_label_formatter test_tick_label_formatter.cpp)
target_link_libraries(test_tick_label_formatter PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_tick_label_formatter)

# Color tests
add_executable(test_color test_color.cpp)
target_link_libraries(test_color PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_color)

# Point tests
add_executable(test_point test_point.cpp)
target_link_libraries(test_point PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_point)

# DirtyRange tests
add_executable(test_dirty_range test_dirty_range.cpp)
target_link_libraries(test_dirty_range PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_dirty_range)

# On macOS, sokol_impl_stub.cpp needs to be compiled as Objective-C++ for Metal backend
if(APPLE)
    set_source_files_properties(sokol_impl_stub.cpp PROPERTIES LANGUAGE OBJCXX)
endif()

# PlotLegend tests (requires Sokol implementation stub for linking)
add_executable(test_plot_legend test_plot_legend.cpp sokol_impl_stub.cpp)
target_link_libraries(test_plot_legend PRIVATE GTest::gtest_main splot ${SOKOL_PLATFORM_LIBS})
target_include_directories(test_plot_legend PRIVATE ${sokol_SOURCE_DIR})
gtest_discover_tests(test_plot_legend)

# PlotMarker tests (requires Sokol implementation stub for linking)
add_executable(test_plot_marker test_plot_marker.cpp sokol_impl_stub.cpp)
target_link_libraries(test_plot_marker PRIVATE GTest::gtest_main splot ${SOKOL_PLATFORM_LIBS})
target_include_directories(test_plot_marker PRIVATE ${sokol_SOURCE_DIR})
gtest_discover_tests(test_plot_marker)

# PlotText tests (requires Sokol implementation stub for linking)
add_executable(test_plot_text test_plot_text.cpp sokol_impl_stub.cpp)
target_link_libraries(test_plot_text PRIVATE GTest::gtest_main splot ${SOKOL_PLATFORM_LIBS})
target_include_directories(test_plot_text PRIVATE ${sokol_SOURCE_DIR})
gtest_discover_tests(test_plot_text)

# PlotExporter tests (requires Sokol implementation stub for linking)
add_executable(test_plot_exporter test_plot_exporter.cpp sokol_impl_stub.cpp)
target_link_libraries(test_plot_exporter PRIVATE GTest::gtest_main splot ${SOKOL_PLATFORM_LIBS})
target_include_directories(test_plot_exporter PRIVATE ${sokol_SOURCE_DIR})
gtest_discover_tests(test_plot_exporter)

# Plot tests (requires Sokol implementation stub for linking)
add_executable(test_plot test_plot.cpp sokol_impl_stub.cpp)
target_link_libraries(test_plot PRIVATE GTest::gtest_main splot ${SOKOL_PLATFORM_LIBS})
target_include_directories(test_plot PRIVATE ${sokol_SOURCE_DIR})
gtest_discover_tests(test_plot)

# Streaming decimation tests (PlotCurve cache invalidation)
add_executable(test_streaming_decimation test_streaming_decimation.cpp sokol_impl_stub.cpp)
target_link_libraries(test_streaming_decimation PRIVATE GTest::gtest_main splot ${SOKOL_PLATFORM_LIBS})
target_include_directories(test_streaming_decimation PRIVATE ${sokol_SOURCE_DIR})
gtest_discover_tests(test_streaming_decimation)

# Visual regression tests (in separate subdirectory)
add_subdirectory(visual)
