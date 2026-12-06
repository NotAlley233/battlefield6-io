cmake_minimum_required(VERSION 3.20)
project(bf6io_rebuild LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

add_subdirectory(core)
add_subdirectory(third_party/imgui)
add_subdirectory(driver)
add_subdirectory(inject)
add_subdirectory(app)
