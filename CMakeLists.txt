# ---------------------------------------------------------------------------
# MiniSPICE - top level build script
#
# CMake is a build-system *generator*: it reads this file and emits real build
# files (Makefiles on Linux by default), which then invoke the compiler.
#
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # configure
#   cmake --build build -j                           # compile
#   ctest --test-dir build --output-on-failure       # run tests
# ---------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.16)

project(MiniSPICE
        VERSION 0.1.0
        DESCRIPTION "A SPICE-like circuit simulator built from scratch in C++"
        LANGUAGES CXX)

# --- Language level ---------------------------------------------------------
# CXX_STANDARD_REQUIRED makes this a hard requirement rather than a preference.
# CXX_EXTENSIONS OFF asks for -std=c++17 instead of -std=gnu++17, so we stay on
# portable standard C++ rather than GNU dialect extensions.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Default to a Release build if the user did not pick one. Without this, a bare
# `cmake -S . -B build` produces an unoptimised binary, which makes the Layer 3
# performance numbers meaningless.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Export compile_commands.json so clangd / clang-tidy understand the project.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Options ----------------------------------------------------------------
option(MINISPICE_BUILD_TESTS "Build the unit tests" ON)
option(MINISPICE_ENABLE_WERROR "Treat compiler warnings as errors" ON)
option(MINISPICE_ENABLE_ASAN "Build with AddressSanitizer + UBSan" OFF)

# --- Warning flags ----------------------------------------------------------
# An INTERFACE library carries no code; it is a named bundle of flags that other
# targets can "link" to in order to inherit them. This is the modern CMake way
# to share settings without global variables.
add_library(minispice_warnings INTERFACE)
target_compile_options(minispice_warnings INTERFACE
  -Wall                 # the standard warning set
  -Wextra               # more of them
  -Wpedantic            # complain about non-standard constructs
  -Wshadow              # a local variable hiding an outer one is almost always a bug
  -Wconversion          # silent narrowing conversions (int -> double etc.)
  -Wsign-conversion
  -Wnon-virtual-dtor    # base class with virtual functions but no virtual dtor
  -Wold-style-cast      # forces C++ casts, which are greppable and checked
)
if(MINISPICE_ENABLE_WERROR)
  target_compile_options(minispice_warnings INTERFACE -Werror)
endif()

if(MINISPICE_ENABLE_ASAN)
  # Sanitizer flags must be passed to *both* the compiler and the linker.
  target_compile_options(minispice_warnings INTERFACE
    -fsanitize=address,undefined -fno-omit-frame-pointer -g)
  target_link_options(minispice_warnings INTERFACE
    -fsanitize=address,undefined)
endif()

add_subdirectory(src)

if(MINISPICE_BUILD_TESTS)
  enable_testing()          # must be called in the top-level file, before tests
  add_subdirectory(tests)
endif()
