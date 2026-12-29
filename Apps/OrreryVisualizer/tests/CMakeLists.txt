# Orrery VR -- visualizer tests. MIT licence; see /LICENSE.
#
# Deliberately linked against the geometry interface target alone: these tests
# need neither raylib nor CSPICE, so they build and run anywhere, including on a
# machine with no window system at all.

add_executable(OrreryVisualizerTests
        ProjectionTests.cpp
        RibbonTests.cpp
)

target_link_libraries(OrreryVisualizerTests PRIVATE
        Orrery::VisualizerGeometry
        Catch2::Catch2WithMain)

target_compile_options(OrreryVisualizerTests PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

catch_discover_tests(OrreryVisualizerTests)
