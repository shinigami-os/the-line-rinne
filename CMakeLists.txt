cmake_minimum_required(VERSION 3.21)
project(the-line-rinne VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The engine: plain C++, no Qt in the hot loop. The QML module (P2), the tests and the bench all build on it.
add_library(rinne_engine STATIC
    src/World.h src/World.cpp
    src/Pattern.h src/Pattern.cpp
    src/Font.h src/Font.cpp
    src/Settle.h src/Settle.cpp
)
target_include_directories(rinne_engine PUBLIC src)
target_compile_options(rinne_engine PRIVATE -Wall -Wextra)
set_target_properties(rinne_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)

# The bench (step times) and the probe (a window drawing a world: frames, render time, CPU).
option(THELINERINNE_BENCH "Build the bench and the probe window" OFF)
if(THELINERINNE_BENCH)
    add_executable(rinne-bench bench/bench.cpp)
    target_link_libraries(rinne-bench PRIVATE rinne_engine)

    find_package(Qt6 6.5 REQUIRED COMPONENTS Gui Quick)
    qt_standard_project_setup(REQUIRES 6.5)
    qt_add_executable(rinne-probe bench/probe.cpp)
    target_link_libraries(rinne-probe PRIVATE rinne_engine Qt6::Gui Qt6::Quick)
endif()
