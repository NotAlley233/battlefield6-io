cmake_minimum_required(VERSION 3.20)
project(bf6io_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(bf6io_core STATIC
    src/types.cpp
    src/game_reader.cpp
    src/features.cpp
)
target_include_directories(bf6io_core PUBLIC include)

if(MSVC)
    target_compile_options(bf6io_core PRIVATE /W4 /permissive- /EHsc /utf-8)
else()
    target_compile_options(bf6io_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(bf6io_tests tests/test_core.cpp)
target_link_libraries(bf6io_tests PRIVATE bf6io_core)
if(MSVC)
    target_compile_options(bf6io_tests PRIVATE /utf-8)
endif()

add_test(NAME bf6io_core_tests COMMAND bf6io_tests)
