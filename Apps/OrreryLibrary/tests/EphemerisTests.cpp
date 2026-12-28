// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// The ephemeris layer, on top of a frame chain the star tests have already proven.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include <orrery/Sky.hpp>

#include "TestKernels.hpp"

extern "C" {
#include <SpiceUsr.h>
}

using namespace orrery;
using namespace orrery::testing;
using Catch::Approx;

TEST_CASE("Topocentric and geocentric Moon differ by about a degree", "[ephemeris][parallax]") {
    requireKernels();

    // The measurement this whole design rests on. Lunar horizontal parallax is
    // about 57 arcminutes, so a geocentric observer misplaces the Moon by roughly
    // two of its own diameters -- visible, and exactly the error that would stop
    // the app agreeing with the sky outside. Pinned so that a regression to a
    // geocentric observer fails loudly.
    const auto epoch = Epoch::fromUtc("2026-06-12T20:00:00");
    REQUIRE(epoch.has_value());

    const SkyRequest request{.bodies = {body::moon()}};

    const auto fromGround = observeSky(Observer::on(body::earth(), kCopenhagen), *epoch, request);
    const auto fromCentre = observeSky(Observer::atCentreOf(body::earth()), *epoch, request);
    REQUIRE(fromGround.has_value());
    REQUIRE(fromCentre.has_value());

    const EquatorialCoordinates ground = fromGround->bodies.front().equatorial;
    const EquatorialCoordinates centre = fromCentre->bodies.front().equatorial;

    SpiceDouble groundVector[3] = {};
    SpiceDouble centreVector[3] = {};
    radrec_c(1.0, ground.rightAscensionDegrees * rpd_c(), ground.declinationDegrees * rpd_c(),
             groundVector);
    radrec_c(1.0, centre.rightAscensionDegrees * rpd_c(), centre.declinationDegrees * rpd_c(),
             centreVector);

    const double separation = vsep_c(groundVector, centreVector) * dpr_c();
    INFO("separation " << separation << " degrees");
    REQUIRE(separation == Approx(0.9845).margin(0.002));

    // And the Sun, being 400 times further away, barely moves.
    const SkyRequest sunRequest{.bodies = {body::sun()}};
    const auto sunGround = observeSky(Observer::on(body::earth(), kCopenhagen), *epoch, sunRequest);
    const auto sunCentre = observeSky(Observer::atCentreOf(body::earth()), *epoch, sunRequest);
    REQUIRE(sunGround.has_value());
    REQUIRE(sunCentre.has_value());

    SpiceDouble sunGroundVector[3] = {};
    SpiceDouble sunCentreVector[3] = {};
    radrec_c(1.0, sunGround->bodies.front().equatorial.rightAscensionDegrees * rpd_c(),
             sunGround->bodies.front().equatorial.declinationDegrees * rpd_c(), sunGroundVector);
    radrec_c(1.0, sunCentre->bodies.front().equatorial.rightAscensionDegrees * rpd_c(),
             sunCentre->bodies.front().equatorial.declinationDegrees * rpd_c(), sunCentreVector);
    REQUIRE(vsep_c(sunGroundVector, sunCentreVector) * dpr_c() < 0.01);
}

TEST_CASE("Angular diameters match the familiar half-degree", "[ephemeris]") {
    requireKernels();

    // Sun and Moon both subtend close to half a degree -- the coincidence that
    // makes total eclipses possible. A unit slip would be obvious here.
    const auto epoch = Epoch::fromUtc("2026-06-12T20:00:00");
    REQUIRE(epoch.has_value());

    const auto snapshot = observeSky(Observer::on(body::earth(), kCopenhagen), *epoch,
                                     SkyRequest{.bodies = {body::sun(), body::moon()}});
    REQUIRE(snapshot.has_value());
    REQUIRE(snapshot->bodies.size() == 2);

    for (const Apparition& apparition : snapshot->bodies) {
        INFO(apparition.body.naifName() << " subtends "
             << apparition.angularDiameterDegrees << " degrees at "
             << apparition.rangeKm << " km");
        REQUIRE(apparition.angularDiameterDegrees > 0.4);
        REQUIRE(apparition.angularDiameterDegrees < 0.6);
    }
}

TEST_CASE("Moon phase tracks the synodic month", "[ephemeris][phase]") {
    requireKernels();

    // 2026-06-29 is close to a full moon; 2026-07-14 close to a new one. Rather
    // than pin exact instants, check that the illuminated fraction runs high then
    // low, and that phase angle and illumination stay consistent with each other.
    const Observer observer = Observer::on(body::earth(), kCopenhagen);
    const SkyRequest request{.bodies = {body::moon()}};

    const auto nearFull = Epoch::fromUtc("2026-06-29T12:00:00");
    const auto nearNew = Epoch::fromUtc("2026-07-14T12:00:00");
    REQUIRE(nearFull.has_value());
    REQUIRE(nearNew.has_value());

    const auto full = observeSky(observer, *nearFull, request);
    const auto newMoon = observeSky(observer, *nearNew, request);
    REQUIRE(full.has_value());
    REQUIRE(newMoon.has_value());

    const Apparition& bright = full->bodies.front();
    const Apparition& dark = newMoon->bodies.front();

    INFO("near full: " << bright.illuminatedFraction << " at phase angle "
                       << bright.phaseAngleDegrees);
    INFO("near new:  " << dark.illuminatedFraction << " at phase angle "
                       << dark.phaseAngleDegrees);

    REQUIRE(bright.illuminatedFraction > 0.9);
    REQUIRE(dark.illuminatedFraction < 0.1);

    // Illuminated fraction must be (1 + cos(phase)) / 2 by construction.
    for (const Apparition& apparition : {bright, dark}) {
        const double expected = (1.0 + std::cos(apparition.phaseAngleDegrees * rpd_c())) / 2.0;
        REQUIRE(apparition.illuminatedFraction == Approx(expected).margin(1.0e-12));
    }

    // The Sun is its own illuminator, so it is always fully lit.
    const auto sun = observeSky(observer, *nearFull, SkyRequest{.bodies = {body::sun()}});
    REQUIRE(sun.has_value());
    REQUIRE(sun->bodies.front().illuminatedFraction == Approx(1.0));
    REQUIRE(sun->bodies.front().phaseAngleDegrees == Approx(0.0));
}

TEST_CASE("The Sun is highest at local solar noon", "[ephemeris][frame]") {
    requireKernels();

    // An independent check on the whole chain: at Copenhagen, 12.5683 degrees east,
    // solar noon falls about 50 minutes before 12:00 UTC. If azimuth or longitude
    // had the wrong sign, the peak would land hours away.
    const Observer observer = Observer::on(body::earth(), kCopenhagen);
    const SkyRequest request{.bodies = {body::sun()}};

    const auto start = Epoch::fromUtc("2026-03-20T00:00:00");
    REQUIRE(start.has_value());

    double bestElevation = -1000.0;
    int bestMinute = -1;
    double azimuthAtBest = 0.0;
    for (int minute = 0; minute < 1440; ++minute) {
        const Epoch epoch =
            Epoch::fromTdbSecondsPastJ2000(start->tdbSecondsPastJ2000() + 60.0 * minute);
        const auto snapshot = observeSky(observer, epoch, request);
        REQUIRE(snapshot.has_value());
        const auto& horizon = snapshot->bodies.front().horizon;
        REQUIRE(horizon.has_value());
        if (horizon->elevationDegrees > bestElevation) {
            bestElevation = horizon->elevationDegrees;
            bestMinute = minute;
            azimuthAtBest = horizon->azimuthDegrees;
        }
    }

    const double expectedMinute = 12.0 * 60.0 - kCopenhagen.longitudeDegrees * 4.0;
    INFO("peak at minute " << bestMinute << " (expected near " << expectedMinute
         << "), elevation " << bestElevation << ", azimuth " << azimuthAtBest);

    // Within 20 minutes covers the equation of time comfortably.
    REQUIRE(std::abs(bestMinute - expectedMinute) < 20.0);
    REQUIRE(azimuthAtBest == Approx(180.0).margin(1.0));

    // At the equinox the noon Sun stands at 90 - latitude, give or take a day's
    // worth of declination drift.
    REQUIRE(bestElevation == Approx(90.0 - kCopenhagen.latitudeDegrees).margin(0.6));
}

TEST_CASE("Standing on the Moon, Earth is a target and the Moon is the ground",
          "[ephemeris][observer]") {
    requireKernels();

    // Nothing in the API special-cases Earth. Moving the vantage point to another
    // body should just work -- and the Earth seen from the Moon should be about
    // 3.7 times the angular size of the Moon seen from Earth.
    const auto epoch = Epoch::fromUtc("2026-06-12T20:00:00");
    REQUIRE(epoch.has_value());

    const SurfaceLocation tranquillity{
        .latitudeDegrees = 0.67, .longitudeDegrees = 23.47, .altitudeMetres = 0.0};
    const Observer observer = Observer::on(body::moon(), tranquillity);

    const auto snapshot = observeSky(observer, *epoch,
                                     SkyRequest{.bodies = {body::earth(), body::moon(), body::sun()}});
    REQUIRE(snapshot.has_value());

    // The Moon was asked for but is the observer's own centre, so it is skipped.
    REQUIRE(snapshot->bodies.size() == 2);
    for (const Apparition& apparition : snapshot->bodies) {
        REQUIRE(apparition.body.naifName() != "MOON");
        REQUIRE(apparition.horizon.has_value());
    }

    const Apparition& earth = snapshot->bodies.front();
    REQUIRE(earth.body.naifName() == "EARTH");
    INFO("Earth from the Moon subtends " << earth.angularDiameterDegrees << " degrees");
    REQUIRE(earth.angularDiameterDegrees == Approx(1.9).margin(0.3));
}
