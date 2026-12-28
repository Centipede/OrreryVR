// Orrery VR -- simulation server.
// Copyright (c) 2026 Rene Jensen. MIT licence; see /LICENSE.

// Still not a server: a command-line read-out of the sky API, which is what the
// WebGL verification frontend will eventually ask for over HTTP. Information-rich
// on purpose -- this is the instrument we check the maths with.
//
// Usage: orrery-server [latitude] [longitude] [utc]

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

#include <orrery/Epoch.hpp>
#include <orrery/Kernels.hpp>
#include <orrery/Observer.hpp>
#include <orrery/Sky.hpp>

namespace {

void printSnapshot(const orrery::SkySnapshot& snapshot) {
    std::cout << std::fixed;
    std::cout << "  " << std::setw(8) << "body" << std::setw(11) << "azimuth"
              << std::setw(11) << "elev" << std::setw(16) << "range (km)"
              << std::setw(10) << "diam" << std::setw(9) << "illum" << '\n';
    for (const orrery::Apparition& apparition : snapshot.bodies) {
        std::cout << "  " << std::setw(8) << apparition.body.naifName();
        if (apparition.horizon) {
            std::cout << std::setprecision(3) << std::setw(11) << apparition.horizon->azimuthDegrees
                      << std::setw(11) << apparition.horizon->elevationDegrees;
        } else {
            std::cout << std::setw(11) << "-" << std::setw(11) << "-";
        }
        std::cout << std::setprecision(1) << std::setw(16) << apparition.rangeKm
                  << std::setprecision(4) << std::setw(10) << apparition.angularDiameterDegrees
                  << std::setprecision(3) << std::setw(9) << apparition.illuminatedFraction
                  << '\n';
    }
}

}  // namespace

int main(int argc, char** argv) {
    // Copenhagen by default, because that is where the question was first asked.
    const double latitude = (argc > 1) ? std::strtod(argv[1], nullptr) : 55.6761;
    const double longitude = (argc > 2) ? std::strtod(argv[2], nullptr) : 12.5683;
    const std::string utc = (argc > 3) ? argv[3] : "2026-06-12T20:00:00";

    const auto kernels = orrery::defaultKernelDirectory();
    if (const auto loaded = orrery::loadKernels(kernels); !loaded) {
        std::cerr << "Failed to load kernels: " << loaded.error().describe() << '\n';
        return 1;
    }

    const auto epoch = orrery::Epoch::fromUtc(utc);
    if (!epoch) {
        std::cerr << "Failed to read the time: " << epoch.error().describe() << '\n';
        return 1;
    }

    const orrery::Observer observer = orrery::Observer::on(
        orrery::body::earth(),
        orrery::SurfaceLocation{.latitudeDegrees = latitude,
                                .longitudeDegrees = longitude,
                                .altitudeMetres = 0.0});

    const orrery::SkyRequest request{
        .bodies = {orrery::body::sun(), orrery::body::moon()},
        .includeStars = true,
        .starMagnitudeLimit = 1.0,
    };

    const auto snapshot = observeSky(observer, *epoch, request);
    if (!snapshot) {
        std::cerr << "Failed to observe the sky: " << snapshot.error().describe() << '\n';
        return 1;
    }

    std::cout << std::fixed << std::setprecision(4);
    std::cout << "Orrery simulation server\n"
              << "  site    " << latitude << ", " << longitude << " (east-positive)\n"
              << "  epoch   " << epoch->toUtc(0).value_or(utc) << " UTC\n"
              << "  kernels " << kernels << "\n\n";

    printSnapshot(*snapshot);

    std::cout << "\n  brightest stars above the horizon:\n";
    for (const orrery::StarSighting& sighting : snapshot->stars) {
        if (!sighting.horizon || sighting.horizon->elevationDegrees <= 0.0) {
            continue;
        }
        std::cout << "  " << std::setw(18) << sighting.name << std::setprecision(2)
                  << "  mag " << std::setw(6) << sighting.visualMagnitude
                  << std::setprecision(3) << "  az " << std::setw(8)
                  << sighting.horizon->azimuthDegrees << "  el " << std::setw(8)
                  << sighting.horizon->elevationDegrees << '\n';
    }

    // The Time Ribbon: the same clock time on five successive days.
    const auto ribbon = orrery::dailySeries(utc, 5);
    if (!ribbon) {
        std::cerr << "Failed to build the ribbon: " << ribbon.error().describe() << '\n';
        return 1;
    }
    const auto ghosts = observeSeries(observer, *ribbon, orrery::SkyRequest{
                                                             .bodies = {orrery::body::moon()}});
    if (!ghosts) {
        std::cerr << "Failed to observe the ribbon: " << ghosts.error().describe() << '\n';
        return 1;
    }

    std::cout << "\n  Moon at this clock time over five days (the ghost ribbon):\n";
    for (const orrery::SkySnapshot& ghost : *ghosts) {
        const orrery::Apparition& moon = ghost.bodies.front();
        std::cout << "  " << ghost.epoch.toUtc(0).value_or("?") << std::setprecision(3)
                  << "   az " << std::setw(8) << moon.horizon->azimuthDegrees
                  << "   el " << std::setw(8) << moon.horizon->elevationDegrees
                  << "   illum " << std::setw(6) << moon.illuminatedFraction << '\n';
    }

    return 0;
}
