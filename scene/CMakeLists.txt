# SPDX-License-Identifier: Apache-2.0
# splot_scene: what a painter needs to draw one plot canvas, as plain data. Headers only.
if(NOT TARGET splot_layout)
    message(STATUS "splot_layout not available - splot_scene disabled")
    return()
endif()

add_library(splot_scene INTERFACE)
target_include_directories(splot_scene INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(splot_scene INTERFACE splot_layout Qt6::Gui)
