# raylib and raygui, for OrreryVisualizer.
#
# Unlike Catch2 in OrreryTesting.cmake, this is a *shipped* dependency: it ends up
# inside a binary somebody could be handed. That is acceptable because raylib and
# raygui are both zlib/libpng licensed -- permissive, no attribution-in-binary
# requirement beyond keeping the notice, and clean against the MIT remainder of
# this repository and the MPL core alike.
#
# Pinned by release-archive URL and SHA-256, same reasoning as Catch2: a git tag
# can be moved, a content hash cannot.
#
# Prerequisite on Linux: raylib builds a bundled GLFW, which needs the X11
# extension development headers. On Debian/Ubuntu:
#
#   sudo apt install libxrandr-dev libxinerama-dev libxi-dev libxcursor-dev
#
# A Wayland-only machine wants -DGLFW_BUILD_WAYLAND=ON and the Wayland headers
# instead; we do not force either, so the choice stays with whoever configures.

include_guard(GLOBAL)

set(ORRERY_RAYLIB_VERSION 6.0)
set(ORRERY_RAYLIB_SHA256 2b3ee1e2120c7a0796b33062c7e9a694dd8a8caa56a96319ac8c8ecf54a90d0b)

# raygui 5.0's header says it targets "raylib 6.1-dev", which looks like a version
# mismatch and is not one: it compiles, links and runs against 6.0 with no missing
# symbols. That was verified before this file was written, because raygui releases
# habitually lag raylib and the pairing cannot be assumed. See 0005.
set(ORRERY_RAYGUI_VERSION 5.0)
set(ORRERY_RAYGUI_SHA256 0f194c4a5e837c0930aca0b6315db45d00f76fa0052d841eea94598d390c39d6)

include(FetchContent)

# raylib reads these through option(); CMP0077 is NEW for it (its own
# cmake_minimum_required is 3.25), so plain variables are honoured and we are not
# stamping on anybody's cache.
set(BUILD_EXAMPLES OFF)
set(WITH_PIC ON)          # matches CMAKE_POSITION_INDEPENDENT_CODE in the root
set(CUSTOMIZE_BUILD OFF)

FetchContent_Declare(raylib
        URL "https://github.com/raysan5/raylib/archive/refs/tags/${ORRERY_RAYLIB_VERSION}.tar.gz"
        URL_HASH "SHA256=${ORRERY_RAYLIB_SHA256}"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SYSTEM)

# raygui is a single stb-style header with no build system of its own. Naming a
# SOURCE_SUBDIR that holds no CMakeLists.txt is the documented way to say "fetch
# this, do not try to build it".
FetchContent_Declare(raygui
        URL "https://github.com/raysan5/raygui/archive/refs/tags/${ORRERY_RAYGUI_VERSION}.tar.gz"
        URL_HASH "SHA256=${ORRERY_RAYGUI_SHA256}"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SOURCE_SUBDIR header-only-no-cmakelists-here)

FetchContent_MakeAvailable(raylib raygui)

add_library(orrery_raygui INTERFACE)
add_library(Orrery::raygui ALIAS orrery_raygui)
target_include_directories(orrery_raygui SYSTEM INTERFACE "${raygui_SOURCE_DIR}/src")
