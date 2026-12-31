# Orrery VR -- visualizer. MIT licence; see /LICENSE.
#
# raylib is fetched here rather than in the root, so that someone building only
# OrreryLibrary -- an engine plugin, say -- never downloads 50 MB of renderer.
# -DORRERY_BUILD_VISUALIZER=OFF skips it entirely.

include(OrreryRaylib)

# The testable part: pure geometry, no raylib, no SPICE. Kept as its own target so
# the tests can use it without dragging a window system in.
add_library(OrreryVisualizerGeometry INTERFACE)
add_library(Orrery::VisualizerGeometry ALIAS OrreryVisualizerGeometry)
target_include_directories(OrreryVisualizerGeometry
        INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")

add_executable(OrreryVisualizer
        src/main.cpp
        src/RayguiImplementation.c   # raygui's one and only implementation unit
)

set_target_properties(OrreryVisualizer PROPERTIES
        OUTPUT_NAME orrery-visualizer)

target_link_libraries(OrreryVisualizer PRIVATE
        Orrery::OrreryLibrary
        Orrery::VisualizerGeometry
        Orrery::raygui
        raylib)

# C-language sources here are somebody else's (raygui), so the warning set applies
# to our C++ only. Relaxing the flags for the whole target would be the easy way
# and would quietly cover our own code too.
target_compile_options(OrreryVisualizer PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Wshadow>)

install(TARGETS OrreryVisualizer)

if(ORRERY_BUILD_TESTS AND PROJECT_IS_TOP_LEVEL)
    add_subdirectory(tests)
endif()
