# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

add_executable(OrreryLibraryTests
        FrameChainTests.cpp
        EphemerisTests.cpp
        TimeTests.cpp
)

# Deliberately the static test sibling, not Orrery::OrreryLibrary. The tests call
# CSPICE directly to cross-check our frame maths against azlcpo_c, and that only
# works if they share one CSPICE instance with the library code under test. See the
# comment on OrreryLibraryForTests in the parent CMakeLists.
target_link_libraries(OrreryLibraryTests PRIVATE
        Orrery::OrreryLibraryForTests
        Catch2::Catch2WithMain)

target_compile_options(OrreryLibraryTests PRIVATE -Wall -Wextra -Wpedantic)

catch_discover_tests(OrreryLibraryTests)
