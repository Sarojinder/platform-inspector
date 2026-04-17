cmake_minimum_required(VERSION 3.16)

project(platform_inspector VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(platform_inspector
    src/main.cpp
)

find_package(raylib CONFIG QUIET)
if(NOT raylib_FOUND)
    find_package(raylib QUIET)
endif()

if(raylib_FOUND)
    target_link_libraries(platform_inspector PRIVATE raylib)
else()
    message(FATAL_ERROR "raylib was not found. Install raylib first, then run CMake again.")
endif()

if(MSVC)
    target_compile_options(platform_inspector PRIVATE /W4)
else()
    target_compile_options(platform_inspector PRIVATE -Wall -Wextra -Wpedantic)
endif()
