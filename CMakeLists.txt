# Orrery VR -- root build.
#
# Minimum 3.28 matches the system CMake on the primary dev machine; staying off
# 4.x-only features keeps the tree configurable under both that and the newer
# CMake CLion brings along.
cmake_minimum_required(VERSION 3.28)

# C as well as C++: raylib is a C library, and raygui's single implementation
# unit is compiled as C so that its warnings are never ours to silence.
project(OrreryVR
        VERSION 0.1.0
        DESCRIPTION "Celestial mechanics you can take hold of"
        LANGUAGES CXX C)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# C++23. g++ 13.3 is the baseline: it has std::expected, which is the Result type
# the SPICE error boundary wants. It does NOT have std::print, deducing this or
# std::mdspan -- do not reach for those. C++26 is not viable here (see
# Documentation/Planning/0002-Build-And-Dependencies.md).
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Static by default, but every target is built position-independent so the static
# library can still be linked into someone else's shared object -- which is what a
# game-engine plugin is.
option(BUILD_SHARED_LIBS "Build OrreryLibrary as a shared library" OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Hidden by default, so the exported surface is deliberate from the first symbol
# rather than retrofitted once there is an API to break.
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
    endif()
endif()

option(ORRERY_BUILD_TESTS "Build the test suite (needs Catch2, fetched)" ON)
option(ORRERY_BUILD_VISUALIZER "Build OrreryVisualizer (needs raylib, fetched)" ON)

include(OrreryCSPICE)

if(ORRERY_BUILD_TESTS AND PROJECT_IS_TOP_LEVEL)
    enable_testing()
    include(OrreryTesting)
endif()

add_subdirectory(Apps/OrreryLibrary)
add_subdirectory(Apps/OrrerySimulationServer)

if(ORRERY_BUILD_VISUALIZER)
    add_subdirectory(Apps/OrreryVisualizer)
endif()

message(STATUS "Orrery VR ${PROJECT_VERSION} | C++${CMAKE_CXX_STANDARD} | "
               "shared=${BUILD_SHARED_LIBS} | tests=${ORRERY_BUILD_TESTS} | "
               "visualizer=${ORRERY_BUILD_VISUALIZER} | ${CMAKE_BUILD_TYPE}")
