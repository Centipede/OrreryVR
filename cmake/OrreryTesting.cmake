# Catch2, for tests only.
#
# This bends 0002's "scripts fetch, CMake only checks" rule, deliberately: Catch2
# is a build-time developer dependency, not a redistribution-encumbered one like
# CSPICE, and it never reaches a shipped artefact. Licence is BSL-1.0, clean
# against both the MPL core and the MIT remainder.
#
# Pinned by release-archive URL and SHA-256 rather than by git tag: a tag can be
# moved, a content hash cannot.

include_guard(GLOBAL)

set(ORRERY_CATCH2_VERSION 3.16.1)
set(ORRERY_CATCH2_SHA256 d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d)

include(FetchContent)
FetchContent_Declare(Catch2
        URL "https://github.com/catchorg/Catch2/archive/refs/tags/v${ORRERY_CATCH2_VERSION}.tar.gz"
        URL_HASH "SHA256=${ORRERY_CATCH2_SHA256}"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

FetchContent_MakeAvailable(Catch2)

list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
include(Catch)
