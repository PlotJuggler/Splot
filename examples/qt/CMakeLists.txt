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

# Qwt vs Splot comparison example (optional - requires Qwt)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(QWT QUIET Qt5Qwt6)
    if(QWT_FOUND)
        message(STATUS "Qwt found - building qwt_splot_comparison example")

        # Enable MOC for Q_OBJECT
        set(CMAKE_AUTOMOC ON)

        add_executable(qwt_splot_comparison
            qwt_splot_comparison.cpp
        )

        target_link_libraries(qwt_splot_comparison PRIVATE
            splot_qt
            ${SOKOL_PLATFORM_LIBS}
            ${QWT_LIBRARIES}
        )

        target_include_directories(qwt_splot_comparison PRIVATE
            ${QWT_INCLUDE_DIRS}
        )

        target_compile_definitions(qwt_splot_comparison PRIVATE
            ${SOKOL_BACKEND_DEFINE}
        )

        # Enable C++17
        set_target_properties(qwt_splot_comparison PROPERTIES
            CXX_STANDARD 17
            CXX_STANDARD_REQUIRED ON
        )

        # Benchmark with decimation toggle
        add_executable(qwt_splot_benchmark
            qwt_splot_benchmark.cpp
        )

        target_link_libraries(qwt_splot_benchmark PRIVATE
            splot_qt
            ${SOKOL_PLATFORM_LIBS}
            ${QWT_LIBRARIES}
        )

        target_include_directories(qwt_splot_benchmark PRIVATE
            ${QWT_INCLUDE_DIRS}
        )

        target_compile_definitions(qwt_splot_benchmark PRIVATE
            ${SOKOL_BACKEND_DEFINE}
        )

        set_target_properties(qwt_splot_benchmark PROPERTIES
            CXX_STANDARD 17
            CXX_STANDARD_REQUIRED ON
        )
    else()
        message(STATUS "Qwt not found - skipping qwt_splot_comparison example")
    endif()
endif()
