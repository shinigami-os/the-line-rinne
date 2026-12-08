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

# The engine: plain C++, no Qt in the hot loop. The runner, the QML module (P2), the tests and the bench build on it.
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

option(THELINERINNE_TESTS "Build the tests" OFF)
if(THELINERINNE_TESTS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    enable_testing()
    foreach(name world patterns layout runner)
        qt_add_executable(tst_${name} tests/tst_${name}.cpp)
        target_link_libraries(tst_${name} PRIVATE rinne_runner Qt6::Test)
        add_test(NAME ${name} COMMAND tst_${name})
    endforeach()
endif()

# The bench (step times, line lengths) and the probe (a window drawing a world: frames, render time, CPU).
option(THELINERINNE_BENCH "Build the bench and the probe window" OFF)
if(THELINERINNE_BENCH)
    add_executable(rinne-bench bench/bench.cpp)
    target_link_libraries(rinne-bench PRIVATE rinne_engine)

    find_package(Qt6 6.5 REQUIRED COMPONENTS Gui Quick)
    qt_add_executable(rinne-probe bench/probe.cpp)
    target_link_libraries(rinne-probe PRIVATE rinne_engine Qt6::Gui Qt6::Quick)
endif()
