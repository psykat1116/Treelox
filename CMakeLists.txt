cmake_minimum_required(VERSION 3.20)

project(lox VERSION 0.1.0 DESCRIPTION "A tree-walk interpreter for Lox" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23) # Enable the C++23 standard
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Default to an optimised build with debug info when no type is given.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

# Write build/compile_commands.json so editors (VS Code, clangd) know the include paths.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Sources are grouped by stage, one folder per module (see README.md):
#   src/<module>/*.cpp  with headers in  include/<module>/*.hpp
# CONFIGURE_DEPENDS re-scans the folders on each build, so new files are picked up.
file(GLOB_RECURSE SOURCE_FILES CONFIGURE_DEPENDS src/*.cpp)

add_executable(lox ${SOURCE_FILES})

# Headers are included by module, e.g. #include "lexer/Token.hpp"
target_include_directories(lox PRIVATE ${CMAKE_SOURCE_DIR}/include)

# Strict warnings. Turn them into errors with -DLOX_WARNINGS_AS_ERRORS=ON.
option(LOX_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(lox PRIVATE
        -Wall -Wextra -Wpedantic
        -Wshadow -Wconversion -Wsign-conversion
        -Wold-style-cast -Wnon-virtual-dtor -Woverloaded-virtual
        -Wcast-align -Wnull-dereference -Wdouble-promotion
        -Wformat=2 -Wimplicit-fallthrough -Wextra-semi)
    if(LOX_WARNINGS_AS_ERRORS)
        target_compile_options(lox PRIVATE -Werror)
    endif()
elseif(MSVC)
    target_compile_options(lox PRIVATE /W4 /permissive-)
    if(LOX_WARNINGS_AS_ERRORS)
        target_compile_options(lox PRIVATE /WX)
    endif()
endif()

# `cmake --install build` puts the binary in <prefix>/bin.
install(TARGETS lox RUNTIME DESTINATION bin)

# Tests: every tests/**/*.lox file is run and checked (see tests/run_tests.py).
enable_testing()
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME lox-tests
             COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tests/run_tests.py $<TARGET_FILE:lox>
             WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()
