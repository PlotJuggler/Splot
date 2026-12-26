# SPDX-License-Identifier: Apache-2.0
# splot_scene: what a painter needs to draw one plot canvas, as plain data. Headers only.
find_package(Qt6 QUIET COMPONENTS Gui)  # imported targets are visible in one directory only
if(NOT TARGET splot_layout OR NOT Qt6Gui_FOUND)
    message(STATUS "splot_layout or Qt6 Gui not found - splot_scene disabled")
    return()
endif()

add_library(splot_scene INTERFACE)
target_include_directories(splot_scene INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(splot_scene INTERFACE splot_layout Qt6::Gui)
