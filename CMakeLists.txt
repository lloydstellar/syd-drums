cmake_minimum_required(VERSION 3.25)

project(SydDrums VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(SYD_BUILD_TESTS "Build the unit tests and syd-render" ON)

# The engine: plain C++20, no JUCE. Runs at the original rate in integer arithmetic.
add_library(syd_core STATIC
    src/core/Click.cpp
    src/core/Echo.cpp
    src/core/Engine.cpp
    src/core/Noise.cpp
    src/core/Output.cpp
    src/core/Params.cpp
    src/core/Program.cpp
    src/core/Tables.cpp
    src/core/Tail.cpp)
target_include_directories(syd_core PUBLIC src/core)
if(MSVC)
    target_compile_options(syd_core PRIVATE /W3)
else()
    target_compile_options(syd_core PRIVATE -Wall -Wextra)
endif()

if(SYD_BUILD_TESTS)
    enable_testing()

    add_executable(syd-render
        src/tools/syd-render/main.cpp
        src/tools/syd-render/WavWriter.cpp)
    target_link_libraries(syd-render PRIVATE syd_core)

    add_executable(syd_tests
        tests/test_main.cpp
        tests/test_fixed.cpp
        tests/test_noise.cpp
        tests/test_program.cpp
        tests/test_tail.cpp
        tests/test_voice.cpp)
    target_link_libraries(syd_tests PRIVATE syd_core)
    add_test(NAME core COMMAND syd_tests)
endif()

# The JUCE plugin shell follows in phase 4 (JUCE 9.0.6 through FetchContent, as in Thrift Store FM).
