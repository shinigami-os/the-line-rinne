cmake_minimum_required(VERSION 3.21)
project(the-line-rinne VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Address and undefined-behaviour checks for a test build (never for a release: they slow everything down).
option(THELINERINNE_SANITIZE "Build with -fsanitize=address,undefined" OFF)
if(THELINERINNE_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

# The engine: plain C++, no Qt in the hot loop. The runner, the QML module, the tests and the bench build on it.
add_library(rinne_engine STATIC
    src/World.h src/World.cpp
    src/Pattern.h src/Pattern.cpp
    src/Font.h src/Font.cpp
    src/Settle.h src/Settle.cpp
    src/Layout.h src/Layout.cpp
)
target_include_directories(rinne_engine PUBLIC src)
target_compile_options(rinne_engine PRIVATE -Wall -Wextra)
set_target_properties(rinne_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core)
qt_standard_project_setup(REQUIRES 6.5)

# A world on a worker thread, its clock and its snapshots.
add_library(rinne_runner STATIC src/Runner.h src/Runner.cpp)
target_link_libraries(rinne_runner PUBLIC rinne_engine Qt6::Core)
target_compile_options(rinne_runner PRIVATE -Wall -Wextra)
set_target_properties(rinne_runner PROPERTIES POSITION_INDEPENDENT_CODE ON)

# The QML module TheLine.Rinne: the worlds (Rinne) and the view of a screen (RinneView), drawn by one shader. The cell
# texture is a QRhi one (one byte a cell, written by rectangles): QRhi is Qt GUI's semi-public API, so the plugin is
# rebuilt with each Qt minor release, as the recipe does anyway.
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 6.6 REQUIRED COMPONENTS Gui GuiPrivate Qml Quick ShaderTools)
qt_add_qml_module(thelinerinne
    URI TheLine.Rinne
    VERSION 1.0
    PLUGIN_TARGET thelinerinne
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/TheLine/Rinne
    SOURCES
        src/Rinne.h src/Rinne.cpp
        src/RinneView.h src/RinneView.cpp
        src/Material.h src/Material.cpp
)
qt_add_shaders(thelinerinne "thelinerinne_shaders"
    PREFIX "/TheLine/Rinne"
    FILES shaders/rinne.vert shaders/rinne.frag
)
target_link_libraries(thelinerinne PRIVATE rinne_runner Qt6::Qml Qt6::Quick Qt6::GuiPrivate)
target_compile_options(thelinerinne PRIVATE -Wall -Wextra)

# Installed where Qt looks for QML modules, as the-line-core does (and with no run path of its own, for the same reason).
set(QML_DIR ${QT6_INSTALL_QML}/TheLine/Rinne)
set_target_properties(thelinerinne PROPERTIES INSTALL_RPATH "")
install(TARGETS thelinerinne LIBRARY DESTINATION ${QML_DIR})
install(FILES ${CMAKE_BINARY_DIR}/TheLine/Rinne/qmldir
              ${CMAKE_BINARY_DIR}/TheLine/Rinne/thelinerinne.qmltypes
        DESTINATION ${QML_DIR})

option(THELINERINNE_TESTS "Build the tests" OFF)
if(THELINERINNE_TESTS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    enable_testing()
    foreach(name world patterns layout runner)
        qt_add_executable(tst_${name} tests/tst_${name}.cpp)
        target_link_libraries(tst_${name} PRIVATE rinne_runner Qt6::Test)
        add_test(NAME ${name} COMMAND tst_${name})
    endforeach()
    # the singleton without a QML engine: its sources are built into the test, as the-line-core does
    qt_add_executable(tst_rinne tests/tst_rinne.cpp src/Rinne.h src/Rinne.cpp)
    target_link_libraries(tst_rinne PRIVATE rinne_runner Qt6::Qml Qt6::Test)
    add_test(NAME rinne COMMAND tst_rinne)
endif()

# The bench (step times, line lengths) and the probe (a window showing the module's view: frames, render time, CPU, and
# the looks to compare).
option(THELINERINNE_BENCH "Build the bench and the probe window" OFF)
if(THELINERINNE_BENCH)
    add_executable(rinne-bench bench/bench.cpp)
    target_link_libraries(rinne-bench PRIVATE rinne_engine)

    qt_policy(SET QTP0004 NEW)
    qt_add_executable(rinne-probe bench/probe.cpp)
    qt_add_qml_module(rinne-probe
        URI RinneProbe
        VERSION 1.0
        QML_FILES bench/Probe.qml
        IMPORT_PATH ${CMAKE_BINARY_DIR}
    )
    target_link_libraries(rinne-probe PRIVATE Qt6::Gui Qt6::Qml Qt6::Quick)
    add_dependencies(rinne-probe thelinerinne)
endif()
