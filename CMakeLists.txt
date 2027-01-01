cmake_minimum_required(VERSION 3.21)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(HeliosDB VERSION 0.1.0 LANGUAGES C)

if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "HeliosDB requires GCC (found: ${CMAKE_C_COMPILER_ID})")
endif()

add_library(helios_warnings INTERFACE)
target_compile_options(helios_warnings INTERFACE
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Werror=array-bounds
    -Werror=array-parameter
    -Werror=stringop-overflow
    -Werror=shift-count-overflow
)

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/lib")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

enable_testing()
add_subdirectory(src)
add_subdirectory(tests)