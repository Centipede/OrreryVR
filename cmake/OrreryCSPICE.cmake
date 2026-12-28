# Locates the NASA NAIF CSPICE Toolkit fetched by Scripts/fetch-cspice.sh and
# exposes it as the imported target Orrery::CSPICE.
#
# CSPICE is never vendored into this repository (NAIF prohibits mirroring the
# unmodified Toolkit), so this module does not build it and does not look for a
# system copy. It expects ThirdParty/cspice, or an explicit ORRERY_CSPICE_ROOT.
#
# Note: NAIF ships the archive as lib/cspice.a, NOT lib/libcspice.a. We point the
# imported target at the real filename rather than renaming anything inside NAIF's
# tree.

include_guard(GLOBAL)

set(ORRERY_CSPICE_ROOT "${CMAKE_SOURCE_DIR}/ThirdParty/cspice"
    CACHE PATH "Root of a CSPICE Toolkit installation")

option(ORRERY_FETCH_DEPS
       "Run the fetch scripts automatically at configure time instead of failing"
       OFF)

set(_cspice_archive "${ORRERY_CSPICE_ROOT}/lib/cspice.a")
set(_cspice_include "${ORRERY_CSPICE_ROOT}/include")

if(NOT EXISTS "${_cspice_archive}")
    if(ORRERY_FETCH_DEPS)
        message(STATUS "CSPICE not found; fetching (ORRERY_FETCH_DEPS=ON)...")
        execute_process(
            COMMAND "${CMAKE_SOURCE_DIR}/Scripts/fetch-cspice.sh"
            RESULT_VARIABLE _fetch_result
            COMMAND_ECHO STDOUT)
        if(NOT _fetch_result EQUAL 0)
            message(FATAL_ERROR "Scripts/fetch-cspice.sh failed (exit ${_fetch_result}).")
        endif()
    else()
        message(FATAL_ERROR
            "CSPICE Toolkit not found at ${ORRERY_CSPICE_ROOT}.\n"
            "It is deliberately not stored in this repository -- NAIF prohibits "
            "mirroring the unmodified Toolkit, so each developer fetches their own "
            "copy. Run:\n"
            "    ./Scripts/fetch-cspice.sh\n"
            "then configure again. To have CMake do it for you, configure with "
            "-DORRERY_FETCH_DEPS=ON. See Documentation/Planning/0002-Build-And-Dependencies.md.")
    endif()
endif()

if(NOT EXISTS "${_cspice_include}/SpiceUsr.h")
    message(FATAL_ERROR
        "Found ${_cspice_archive} but no SpiceUsr.h in ${_cspice_include}. "
        "The CSPICE tree looks incomplete; try ./Scripts/fetch-cspice.sh --force")
endif()

add_library(Orrery::CSPICE STATIC IMPORTED GLOBAL)
set_target_properties(Orrery::CSPICE PROPERTIES
    IMPORTED_LOCATION "${_cspice_archive}")

# SpiceUsr.h and friends are C headers included from C++; SYSTEM keeps their
# warnings out of our build.
target_include_directories(Orrery::CSPICE SYSTEM INTERFACE "${_cspice_include}")

# CSPICE needs libm, and uses pthreads internally on Linux builds.
find_package(Threads REQUIRED)
target_link_libraries(Orrery::CSPICE INTERFACE m Threads::Threads)

message(STATUS "CSPICE: ${_cspice_archive}")

# --- Kernels ------------------------------------------------------------------
# Not needed to build, only to run, so a missing kernel is a warning not an error.
set(ORRERY_KERNEL_DIR_DEFAULT "${CMAKE_SOURCE_DIR}/Kernels"
    CACHE PATH "Kernel directory compiled in as the fallback when $ORRERY_KERNEL_DIR is unset")

if(NOT EXISTS "${ORRERY_KERNEL_DIR_DEFAULT}/de440s.bsp")
    message(WARNING
        "SPICE kernels not found in ${ORRERY_KERNEL_DIR_DEFAULT}. The build will "
        "succeed but the programs will not run. Fix with:\n"
        "    ./Scripts/fetch-kernels.sh")
endif()
