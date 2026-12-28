cmake_minimum_required(VERSION 3.21)
project(the-line-rinne VERSION 1.0.0 LANGUAGES CXX)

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
    src/Rule.h src/Rule.cpp
    src/World.h src/World.cpp
    src/Pattern.h src/Pattern.cpp
    src/Font.h src/Font.cpp
    src/Ship.h src/Ship.cpp
    src/Settle.h src/Settle.cpp
    src/Layout.h src/Layout.cpp
    src/Burn.h src/Burn.cpp
    src/Beat.h src/Beat.cpp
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
qt_policy(SET QTP0004 NEW)   # a qmldir in each folder of QML files (qml/, bench/)
qt_add_qml_module(thelinerinne
    URI TheLine.Rinne
    VERSION 1.0
    PLUGIN_TARGET thelinerinne
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/TheLine/Rinne
    SOURCES
        src/Rinne.h src/Rinne.cpp
        src/RinneView.h src/RinneView.cpp
        src/Material.h src/Material.cpp
        src/Catalogue.h src/Catalogue.cpp
        src/PatternImage.h src/PatternImage.cpp
        src/BurnView.h src/BurnView.cpp
)
qt_add_shaders(thelinerinne "thelinerinne_shaders"
    PREFIX "/TheLine/Rinne"
    FILES shaders/rinne.vert shaders/rinne.frag
)
target_link_libraries(thelinerinne PRIVATE rinne_runner Qt6::Qml Qt6::Quick Qt6::GuiPrivate)
target_compile_options(thelinerinne PRIVATE -Wall -Wextra)

# The add-on's hooks (addon/addon.json names this module): its settings file, the shell object and the wallpaper. QML
# over Quickshell, which only exists inside the shell, so apart from the engine's module: the probe and anything else
# load TheLine.Rinne without Quickshell.
set_source_files_properties(qml/RinneConfig.qml qml/RinneEditor.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(thelinerinneaddon
    URI TheLine.Rinne.Addon
    VERSION 1.0
    PLUGIN_TARGET thelinerinneaddon
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/TheLine/Rinne/Addon
    IMPORT_PATH ${CMAKE_BINARY_DIR}
    QML_FILES
        qml/RinneConfig.qml
        qml/RinneEditor.qml
        qml/RinneShell.qml
        qml/RinneWallpaper.qml
        qml/RinneOverlay.qml
        qml/Compass.qml
        qml/RinneSettings.qml
        qml/RinneScreens.qml
        qml/RinneWorlds.qml
        qml/RinneFavourites.qml
        qml/RinneFigures.qml
)
add_dependencies(thelinerinneaddon thelinerinne)

# Installed where Qt looks for QML modules, as the-line-core does (and with no run path of their own, for the same
# reason).
set(QML_DIR ${QT6_INSTALL_QML}/TheLine/Rinne)
set_target_properties(thelinerinne thelinerinneaddon PROPERTIES INSTALL_RPATH "")
install(TARGETS thelinerinne LIBRARY DESTINATION ${QML_DIR})
install(FILES ${CMAKE_BINARY_DIR}/TheLine/Rinne/qmldir
              ${CMAKE_BINARY_DIR}/TheLine/Rinne/thelinerinne.qmltypes
        DESTINATION ${QML_DIR})
install(TARGETS thelinerinneaddon LIBRARY DESTINATION ${QML_DIR}/Addon)
install(FILES ${CMAKE_BINARY_DIR}/TheLine/Rinne/Addon/qmldir
              ${CMAKE_BINARY_DIR}/TheLine/Rinne/Addon/thelinerinneaddon.qmltypes
        DESTINATION ${QML_DIR}/Addon)
# The add-on itself, where The Line looks for add-ons: its manifest, its keys and its picker thumbnail.
include(GNUInstallDirs)
install(FILES addon/addon.json addon/hypr.lua addon/thumbnail.png DESTINATION ${CMAKE_INSTALL_DATADIR}/the-line-addons/rinne)
install(DIRECTORY addon/patterns DESTINATION ${CMAKE_INSTALL_DATADIR}/the-line-addons/rinne)

option(THELINERINNE_TESTS "Build the tests" OFF)
if(THELINERINNE_TESTS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    enable_testing()
    foreach(name world patterns layout runner burn beat)
        qt_add_executable(tst_${name} tests/tst_${name}.cpp)
        target_link_libraries(tst_${name} PRIVATE rinne_runner Qt6::Test)
        add_test(NAME ${name} COMMAND tst_${name})
    endforeach()
    # the singletons without a QML engine: their sources are built into the tests, as the-line-core does
    qt_add_executable(tst_rinne tests/tst_rinne.cpp src/Rinne.h src/Rinne.cpp)
    target_link_libraries(tst_rinne PRIVATE rinne_runner Qt6::Qml Qt6::Test)
    add_test(NAME rinne COMMAND tst_rinne)
    qt_add_executable(tst_catalogue tests/tst_catalogue.cpp src/Catalogue.h src/Catalogue.cpp)
    target_link_libraries(tst_catalogue PRIVATE rinne_runner Qt6::Qml Qt6::Test)
    target_compile_definitions(tst_catalogue PRIVATE RINNE_PATTERNS="${CMAKE_SOURCE_DIR}/addon/patterns")
    add_test(NAME catalogue COMMAND tst_catalogue)
    # the add-on's QML over the module as built, in a window that never shows: the editor, and what the shell makes
    foreach(name editor shell)
        qt_add_executable(tst_${name} tests/tst_${name}.cpp)
        target_link_libraries(tst_${name} PRIVATE Qt6::Qml Qt6::Quick Qt6::Test)
        target_compile_definitions(tst_${name} PRIVATE RINNE_PATTERNS="${CMAKE_SOURCE_DIR}/addon/patterns"
            RINNE_STUBS="${CMAKE_SOURCE_DIR}/tests/stubs" RINNE_EDITOR="${CMAKE_SOURCE_DIR}/tests/Editor.qml"
            RINNE_SHELL="${CMAKE_SOURCE_DIR}/tests/Shell.qml")
        add_dependencies(tst_${name} thelinerinneaddon)
        add_test(NAME ${name} COMMAND tst_${name})
        # (fontconfig and OpenSSL keep what they allocated until the process ends: not leaks of ours)
        set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;ASAN_OPTIONS=detect_leaks=0")
    endforeach()
endif()

# The bench (step times, line lengths) and the probe (a window showing the module's view: frames, render time, CPU, and
# the looks to compare).
option(THELINERINNE_BENCH "Build the bench and the probe window" OFF)
if(THELINERINNE_BENCH)
    add_executable(rinne-bench bench/bench.cpp)
    target_link_libraries(rinne-bench PRIVATE rinne_engine)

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
