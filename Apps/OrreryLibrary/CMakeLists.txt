# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

# Note: this directory is MPL-2.0, unlike the MIT remainder of the repository.
# MPL copyleft is per-file, so every source file added here needs the notice
# above. See /LICENSING.md.

set(ORRERY_LIBRARY_SOURCES
        src/SpiceError.cpp
        src/SpiceGuard.cpp
        src/Kernels.cpp
        src/Epoch.cpp
        src/Stars.cpp
        src/Sky.cpp
)

add_library(OrreryLibrary ${ORRERY_LIBRARY_SOURCES})
add_library(Orrery::OrreryLibrary ALIAS OrreryLibrary)

# Deliberately no STATIC/SHARED: the type follows BUILD_SHARED_LIBS, which the
# root defaults to OFF. Everything is built PIC regardless, so even the static
# build can be linked into a third party's shared object.
set_target_properties(OrreryLibrary PROPERTIES
        VERSION   ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
        OUTPUT_NAME orrery)

# Generates orrery/Export.hpp, defining ORRERY_API. With visibility hidden by
# default, a public declaration is only exported if it says so.
include(GenerateExportHeader)
generate_export_header(OrreryLibrary
        BASE_NAME ORRERY
        EXPORT_MACRO_NAME ORRERY_API
        EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/generated/orrery/Export.hpp")

target_include_directories(OrreryLibrary
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/generated>
            $<INSTALL_INTERFACE:include>)

# The fallback kernel directory, used when $ORRERY_KERNEL_DIR is unset. PRIVATE:
# a consumer of the library has no business depending on our build layout.
target_compile_definitions(OrreryLibrary
        PRIVATE ORRERY_KERNEL_DIR_DEFAULT="${ORRERY_KERNEL_DIR_DEFAULT}")

# PRIVATE, not PUBLIC: CSPICE is an implementation detail. No orrery/*.hpp may
# include SpiceUsr.h, so that engine clients never need the Toolkit's headers.
target_link_libraries(OrreryLibrary PRIVATE Orrery::CSPICE)

target_compile_options(OrreryLibrary PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

# CXX_VISIBILITY_PRESET only governs *our* compilations. CSPICE's cspice.a was
# built by NAIF with default visibility, so without this a shared build re-exports
# its whole API -- measured at 1057 dynamic symbols, 18 of them SPICE's own _c
# functions. That is a genuine interposition hazard for an engine plugin loaded
# beside anything else that uses SPICE. --exclude-libs hides symbols coming from
# static archives; it is GNU ld / lld only, hence the probe.
include(CheckLinkerFlag)
check_linker_flag(CXX "LINKER:--exclude-libs,ALL" ORRERY_HAVE_EXCLUDE_LIBS)
if(ORRERY_HAVE_EXCLUDE_LIBS)
    target_link_options(OrreryLibrary PRIVATE "LINKER:--exclude-libs,ALL")
endif()

install(TARGETS OrreryLibrary EXPORT OrreryTargets)
install(DIRECTORY include/ DESTINATION include)
install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated/" DESTINATION include)

if(ORRERY_BUILD_TESTS AND PROJECT_IS_TOP_LEVEL)
    # A static sibling, built from the same sources, used ONLY by the tests.
    #
    # This exists because of --exclude-libs,ALL above. That flag hides CSPICE's
    # symbols inside a shared liborrery.so, which is exactly what we want for
    # consumers -- but the tests also call CSPICE directly, to cross-check our own
    # frame maths against azlcpo_c. Against a shared library the test executable
    # would therefore link its OWN second copy of CSPICE, with a separate kernel
    # pool and separate error settings: kernels furnished by the library would be
    # invisible to the tests, and pxform_c would fail with SPICE(FRAMEDATANOTFOUND)
    # while printing and aborting, because that second copy never had RETURN mode
    # set. Linking the tests against a static build keeps everything in one unit
    # sharing one SPICE state, whatever BUILD_SHARED_LIBS says.
    add_library(OrreryLibraryForTests STATIC EXCLUDE_FROM_ALL ${ORRERY_LIBRARY_SOURCES})
    add_library(Orrery::OrreryLibraryForTests ALIAS OrreryLibraryForTests)

    target_include_directories(OrreryLibraryForTests PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_BINARY_DIR}/generated")

    target_compile_definitions(OrreryLibraryForTests
            PRIVATE ORRERY_KERNEL_DIR_DEFAULT="${ORRERY_KERNEL_DIR_DEFAULT}"
            PUBLIC ORRERY_STATIC_DEFINE)

    # PUBLIC, unlike the real library: the tests need SpiceUsr.h and, crucially,
    # the same CSPICE instance.
    target_link_libraries(OrreryLibraryForTests PUBLIC Orrery::CSPICE)

    target_compile_options(OrreryLibraryForTests PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

    add_subdirectory(tests)
endif()
