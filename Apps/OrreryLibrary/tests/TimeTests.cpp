// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Time handling and the Time Ribbon.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include <orrery/Epoch.hpp>
#include <orrery/Sky.hpp>

extern "C" {
#include <SpiceUsr.h>
}

#include "TestKernels.hpp"

using namespace orrery;
using namespace orrery::testing;
using Catch::Approx;

TEST_CASE("UTC round-trips through TDB", "[time]") {
    requireKernels();

    const auto epoch = Epoch::fromUtc("2026-06-12T20:00:00");
    REQUIRE(epoch.has_value());

    const auto text = epoch->toUtc(3);
    REQUIRE(text.has_value());
    REQUIRE(*text == "2026-06-12T20:00:00.000");
}

TEST_CASE("An unparsable date is an error, not a crash", "[time][error]") {
    requireKernels();

    // CSPICE would print and call exit() by default. The boundary must turn that
    // into a value.
    const auto epoch = Epoch::fromUtc("not-a-date");
    REQUIRE_FALSE(epoch.has_value());
    REQUIRE(epoch.error().shortMessage == "SPICE(UNPARSEDTIME)");
    REQUIRE_FALSE(epoch.error().longMessage.empty());
}

TEST_CASE("dailySeries keeps the clock time and advances the calendar", "[time][ribbon]") {
    requireKernels();

    const auto series = dailySeries("2026-06-12T20:00:00", 5);
    REQUIRE(series.has_value());
    REQUIRE(series->size() == 5);

    const char* expected[] = {"2026-06-12T20:00:00.000", "2026-06-13T20:00:00.000",
                              "2026-06-14T20:00:00.000", "2026-06-15T20:00:00.000",
                              "2026-06-16T20:00:00.000"};
    for (std::size_t index = 0; index < series->size(); ++index) {
        const auto text = (*series)[index].toUtc(3);
        REQUIRE(text.has_value());
        REQUIRE(*text == expected[index]);
    }
}

TEST_CASE("dailySeries crosses a month boundary and steps backwards", "[time][ribbon]") {
    requireKernels();

    const auto forward = dailySeries("2026-01-30T08:00:00", 4);
    REQUIRE(forward.has_value());
    REQUIRE((*forward)[2].toUtc(0).value() == "2026-02-01T08:00:00");

    // Negative counts give the "yesterday" ghosts.
    const auto backward = dailySeries("2026-03-02T08:00:00", -3);
    REQUIRE(backward.has_value());
    REQUIRE(backward->size() == 3);
    REQUIRE((*backward)[1].toUtc(0).value() == "2026-03-01T08:00:00");
    REQUIRE((*backward)[2].toUtc(0).value() == "2026-02-28T08:00:00");
}

TEST_CASE("The ghost moons step about 13 degrees a day", "[time][ribbon]") {
    requireKernels();

    // The staircase at the heart of pillar 5.
    //
    // The frame-independent statement of it is in right ascension: the Moon moves
    // about 13.2 degrees eastward against the stars each day, and a civil day gives
    // it very nearly a full day to do so. Azimuth also shifts by roughly 13 degrees,
    // but its SIGN depends on where in the sky the Moon happens to be and on the
    // season's ecliptic tilt, so asserting a direction would be asserting an
    // accident of this particular week.
    const Observer observer = Observer::on(body::earth(), kCopenhagen);

    const auto epochs = dailySeries("2026-06-12T20:00:00", 5);
    REQUIRE(epochs.has_value());

    const auto snapshots = observeSeries(observer, *epochs, SkyRequest{.bodies = {body::moon()}});
    REQUIRE(snapshots.has_value());
    REQUIRE(snapshots->size() == 5);

    double previousAzimuth = 0.0;
    for (std::size_t index = 0; index < snapshots->size(); ++index) {
        const Apparition& moon = (*snapshots)[index].bodies.front();
        REQUIRE(moon.horizon.has_value());

        if (index > 0) {
            // The visible staircase, magnitude only. Its SIGN depends on where in
            // the sky the Moon happens to be and on the season's ecliptic tilt, so
            // asserting a direction would be asserting an accident of this week.
            double azimuthStep = std::abs(moon.horizon->azimuthDegrees - previousAzimuth);
            if (azimuthStep > 180.0) {
                azimuthStep = 360.0 - azimuthStep;
            }
            INFO("day " << index << " azimuth step " << azimuthStep);
            REQUIRE(azimuthStep > 12.0);
            REQUIRE(azimuthStep < 13.5);
        }
        previousAzimuth = moon.horizon->azimuthDegrees;
    }

    // The ribbon crosses the horizon inside this window -- it starts underground and
    // ends above it -- so a UI that only draws elevation >= 0 would lose part of it.
    REQUIRE(snapshots->front().bodies.front().horizon->elevationDegrees < 0.0);
    REQUIRE(snapshots->back().bodies.front().horizon->elevationDegrees > 0.0);
}

TEST_CASE("The Moon's daily motion stays within its orbital bounds", "[time][ribbon]") {
    requireKernels();

    // The frame-independent statement of the Moon's eastward march.
    //
    // Measured as a great-circle step from Earth's centre, this quantity has clean
    // bounds that come from orbital mechanics alone: eccentricity takes the true
    // daily motion from about 11.8 degrees at apogee to 15.4 at perigee, and
    // nothing else enters.
    //
    // Right ascension would NOT do here. Its step reaches 17 degrees in this very
    // window, because ecliptic motion projects onto the equator amplified near
    // right ascension 90 -- which the Moon crosses -- and because the Moon is at
    // perigee (the range reads 362787 km). Both are real effects, not errors, but
    // they make right ascension a poor thing to bound.
    const Observer centre = Observer::atCentreOf(body::earth());

    const auto epochs = dailySeries("2026-06-12T20:00:00", 6);
    REQUIRE(epochs.has_value());

    const auto snapshots = observeSeries(centre, *epochs, SkyRequest{.bodies = {body::moon()}});
    REQUIRE(snapshots.has_value());

    SpiceDouble previous[3] = {};
    for (std::size_t index = 0; index < snapshots->size(); ++index) {
        const EquatorialCoordinates equatorial = (*snapshots)[index].bodies.front().equatorial;
        SpiceDouble current[3] = {};
        radrec_c(1.0, equatorial.rightAscensionDegrees * rpd_c(),
                 equatorial.declinationDegrees * rpd_c(), current);

        if (index > 0) {
            const double step = vsep_c(previous, current) * dpr_c();
            INFO("day " << index << " great-circle step " << step << " degrees");
            REQUIRE(step > 11.8);
            REQUIRE(step < 15.4);
        }
        previous[0] = current[0];
        previous[1] = current[1];
        previous[2] = current[2];
    }
}

TEST_CASE("The ribbon passes through new moon in this window", "[time][ribbon][phase]") {
    requireKernels();

    // An internal consistency check worth keeping: on 2026-06-14 the illuminated
    // fraction bottoms out near zero AND the Moon sits within a few degrees of the
    // Sun. Those two facts are computed by quite different paths -- phaseq_c versus
    // the ephemeris and frame chain -- so agreeing is meaningful.
    const Observer observer = Observer::on(body::earth(), kCopenhagen);

    const auto epochs = dailySeries("2026-06-12T20:00:00", 5);
    REQUIRE(epochs.has_value());

    const auto snapshots = observeSeries(
        observer, *epochs, SkyRequest{.bodies = {body::moon(), body::sun()}});
    REQUIRE(snapshots.has_value());

    std::size_t darkest = 0;
    for (std::size_t index = 1; index < snapshots->size(); ++index) {
        if ((*snapshots)[index].bodies.front().illuminatedFraction <
            (*snapshots)[darkest].bodies.front().illuminatedFraction) {
            darkest = index;
        }
    }
    REQUIRE(darkest == 2);  // 2026-06-14

    const SkySnapshot& atNewMoon = (*snapshots)[darkest];
    const Apparition& moon = atNewMoon.bodies[0];
    const Apparition& sun = atNewMoon.bodies[1];
    REQUIRE(moon.body.naifName() == "MOON");
    REQUIRE(sun.body.naifName() == "SUN");

    REQUIRE(moon.illuminatedFraction < 0.01);

    double azimuthGap = std::abs(moon.horizon->azimuthDegrees - sun.horizon->azimuthDegrees);
    if (azimuthGap > 180.0) {
        azimuthGap = 360.0 - azimuthGap;
    }
    INFO("new moon sits " << azimuthGap << " degrees in azimuth from the Sun");
    REQUIRE(azimuthGap < 10.0);
}

TEST_CASE("uniformSeries sweeps elapsed time, not calendar days", "[time]") {
    requireKernels();

    const auto start = Epoch::fromUtc("2026-06-12T20:00:00");
    REQUIRE(start.has_value());

    const auto hourly = uniformSeries(*start, 3600.0, 4);
    REQUIRE(hourly.size() == 4);
    REQUIRE(hourly[3].tdbSecondsPastJ2000() ==
            Approx(start->tdbSecondsPastJ2000() + 3.0 * 3600.0));

    REQUIRE(uniformSeries(*start, 3600.0, 0).empty());
}

TEST_CASE("Stars are returned and filtered by magnitude", "[time][star]") {
    requireKernels();

    const Observer observer = Observer::on(body::earth(), kCopenhagen);
    const auto epoch = Epoch::fromUtc("2026-06-12T20:00:00");
    REQUIRE(epoch.has_value());

    const auto bright = observeSky(observer, *epoch,
                                   SkyRequest{.includeStars = true, .starMagnitudeLimit = 1.0});
    REQUIRE(bright.has_value());
    REQUIRE_FALSE(bright->stars.empty());
    for (const StarSighting& sighting : bright->stars) {
        REQUIRE(sighting.visualMagnitude <= 1.0);
        REQUIRE(sighting.horizon.has_value());
    }

    const auto all = observeSky(observer, *epoch,
                                SkyRequest{.includeStars = true, .starMagnitudeLimit = 6.0});
    REQUIRE(all.has_value());
    REQUIRE(all->stars.size() > bright->stars.size());

    // Not asking for stars means not paying for them.
    const auto none = observeSky(observer, *epoch, SkyRequest{.bodies = {body::moon()}});
    REQUIRE(none.has_value());
    REQUIRE(none->stars.empty());
}
