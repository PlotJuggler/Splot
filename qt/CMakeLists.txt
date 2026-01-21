# Qt Integration CMakeLists.txt
# This builds the splot_qt library for Qt5/Qt6 integration

set(CMAKE_AUTOMOC ON)

set(SPLOT_QT_SOURCES
    src/qt_adapter.cpp
    src/qsplot_widget.cpp
    include/splot/qsplot_widget.h  # For AUTOMOC to process Q_OBJECT
)

add_library(splot_qt STATIC ${SPLOT_QT_SOURCES})
target_include_directories(splot_qt PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(splot_qt
    PUBLIC splot Qt5::Widgets
    PRIVATE glad
)
target_compile_definitions(splot_qt PRIVATE
    ${SOKOL_BACKEND_DEFINE}
    SOKOL_EXTERNAL_GL_LOADER
)

# Apply relaxed warnings for Qt library (MOC-generated code has useless-cast warnings)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(splot_qt PRIVATE
        -Wall -Wextra -Wpedantic
        -Wno-useless-cast  # Qt MOC generates code with these
    )
endif()
