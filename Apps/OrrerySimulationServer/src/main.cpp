// Orrery VR -- simulation server.
// Copyright (c) 2026 Rene Jensen. MIT licence; see /LICENSE.

// TEMPORARY -- scaffolding only.
//
// Not a server yet: it exists to prove that OrreryLibrary builds, links against
// CSPICE and produces a real ephemeris answer. Replace the body of main() with an
// actual service once the scene model exists.

#include <iostream>
#include <string>

#include <orrery/MoonSpike.hpp>

int main(int argc, char** argv) {
    const std::string utc = (argc > 1) ? argv[1] : "2026-06-12T20:00:00";

    const auto kernels = orrery::defaultKernelDirectory();
    std::cout << "Orrery simulation server (scaffolding)\n"
              << "Kernels: " << kernels << "\n\n";

    if (const auto loaded = orrery::loadKernels(kernels); !loaded) {
        std::cerr << "Failed to load kernels: " << loaded.error().describe() << '\n';
        return 1;
    }

    const auto state = orrery::moonStateRelativeToEarth(utc);
    if (!state) {
        std::cerr << "Failed to compute Moon state: " << state.error().describe() << '\n';
        return 1;
    }

    std::cout << "Moon relative to Earth at " << utc << " UTC, frame J2000:\n";
    std::cout << "  position (km)    "
              << state->positionKm[0] << ", "
              << state->positionKm[1] << ", "
              << state->positionKm[2] << '\n';
    std::cout << "  velocity (km/s)  "
              << state->velocityKmPerS[0] << ", "
              << state->velocityKmPerS[1] << ", "
              << state->velocityKmPerS[2] << '\n';
    std::cout << "  light time (s)   " << state->lightTimeSeconds << '\n';

    return 0;
}
