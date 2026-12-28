# Orrery VR -- simulation server. MIT licence; see /LICENSE.

add_executable(OrrerySimulationServer
        src/main.cpp               # TEMPORARY -- scaffolding
)

set_target_properties(OrrerySimulationServer PROPERTIES
        OUTPUT_NAME orrery-server)

target_link_libraries(OrrerySimulationServer PRIVATE Orrery::OrreryLibrary)

target_compile_options(OrrerySimulationServer PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

install(TARGETS OrrerySimulationServer)
