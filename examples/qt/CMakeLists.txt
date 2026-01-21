# Qt6 Examples CMakeLists.txt

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# GLAD GL loader (generated for OpenGL 3.3 Core)
add_library(glad STATIC
    ${CMAKE_SOURCE_DIR}/external/glad/src/glad.c
)
target_include_directories(glad PUBLIC
    ${CMAKE_SOURCE_DIR}/external/glad/include
)

# Qt6 Widget with embedded Splot rendering
add_executable(qt_splot_widget
    main.cpp
    splot_widget.h
    splot_widget.cpp
    qt_adapter.cpp
)

target_link_libraries(qt_splot_widget PRIVATE
    splot
    glad
    Qt6::Widgets
    Qt6::OpenGLWidgets
    ${SOKOL_PLATFORM_LIBS}
)

target_compile_definitions(qt_splot_widget PRIVATE
    ${SOKOL_BACKEND_DEFINE}
    SOKOL_EXTERNAL_GL_LOADER
)
