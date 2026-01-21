# Qt5 Examples CMakeLists.txt

# Qt5 Widget with embedded Splot rendering
# Uses splot_qt library for Qt integration
add_executable(qt_splot_example
    main.cpp
)

target_link_libraries(qt_splot_example PRIVATE
    splot_qt
    ${SOKOL_PLATFORM_LIBS}
)

target_compile_definitions(qt_splot_example PRIVATE
    ${SOKOL_BACKEND_DEFINE}
)
