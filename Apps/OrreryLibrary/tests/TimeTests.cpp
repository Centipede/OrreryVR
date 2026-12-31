// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Time handling and the Time Ribbon.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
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

TEST_CASE("A strided dailySeries is a subsample of the unstrided one", "[time][ribbon]") {
    requireKernels();

    // The Sun's ribbon is sampled weekly, and the only thing that makes a week
    // trustworthy is that it is seven of the days we already trust. Rather than
    // assert dates by hand, assert the relationship: sample n of stride 7 must be
    // sample 7n of stride 1, to the second.
    const auto daily = dailySeries("2026-01-04T20:00:00", 64);
    const auto weekly = dailySeries("2026-01-04T20:00:00", 10, 7);
    REQUIRE(daily.has_value());
    REQUIRE(weekly.has_value());
    REQUIRE(weekly->size() == 10);  // dayCount counts samples, not days

    for (std::size_t index = 0; index < weekly->size(); ++index) {
        REQUIRE((*weekly)[index].tdbSecondsPastJ2000() ==
                Approx((*daily)[index * 7].tdbSecondsPastJ2000()));
    }

    // Spanning a leap-year February, which is where naive day arithmetic shows up:
    // 2028-02-22 plus a week is 2028-02-29, a date that does not exist in most years.
    const auto acrossLeapDay = dailySeries("2028-02-22T20:00:00", 3, 7);
    REQUIRE(acrossLeapDay.has_value());
    REQUIRE((*acrossLeapDay)[1].toUtc(0).value() == "2028-02-29T20:00:00");
    REQUIRE((*acrossLeapDay)[2].toUtc(0).value() == "2028-03-07T20:00:00");

    // Backwards, the stride keeps its size and the count keeps its sign.
    const auto backward = dailySeries("2026-01-04T20:00:00", -3, 7);
    REQUIRE(backward.has_value());
    REQUIRE((*backward)[1].toUtc(0).value() == "2025-12-28T20:00:00");
    REQUIRE((*backward)[2].toUtc(0).value() == "2025-12-21T20:00:00");

    // A stride of zero would otherwise return the same epoch over and over, which
    // is a plausible-looking answer to a question nobody meant to ask.
    const auto degenerate = dailySeries("2026-01-04T20:00:00", 5, 0);
    REQUIRE_FALSE(degenerate.has_value());
    REQUIRE(degenerate.error().shortMessage == "ORRERY(BADDAYSTRIDE)");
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

TEST_CASE("A year of weekly Sun samples traces the analemma", "[time][ribbon][sun]") {
    requireKernels();

    // The Sun's ribbon is the counterweight to the Moon's staircase: at a fixed
    // clock time the Sun barely moves day to day, and over a year it traces a
    // figure-of-eight. Two numbers define that shape, and both come from physics
    // rather than from our own output.
    //
    //   Height: declination runs between -e and +e, e being the obliquity of the
    //   ecliptic, 23.44 degrees. Span 46.88, and nothing else enters.
    //
    //   Width: at a fixed UTC the Sun's hour angle varies ONLY by the equation of
    //   time, which runs about -14.2 to +16.4 minutes. 30.6 minutes of time is
    //   30.6/4 = 7.65 degrees of hour angle. That width is the whole reason the
    //   analemma is a figure-of-eight and not a line.
    //
    // Weekly sampling misses each extreme by up to 3.5 days, but all four extremes
    // are turning points, so the loss is hundredths of a degree.
    const Observer observer = Observer::on(body::earth(), kCopenhagen);

    const auto epochs = dailySeries("2026-01-01T20:00:00", 53, 7);
    REQUIRE(epochs.has_value());
    REQUIRE(epochs->size() == 53);

    const auto snapshots = observeSeries(observer, *epochs, SkyRequest{.bodies = {body::sun()}});
    REQUIRE(snapshots.has_value());

    double lowestDeclination = 90.0;
    double highestDeclination = -90.0;
    double lowestHourAngle = 360.0;
    double highestHourAngle = -360.0;

    for (const SkySnapshot& snapshot : *snapshots) {
        const Apparition& sun = snapshot.bodies.front();
        lowestDeclination = std::min(lowestDeclination, sun.equatorial.declinationDegrees);
        highestDeclination = std::max(highestDeclination, sun.equatorial.declinationDegrees);

        // Hour angle taken independently of our own horizon chain: rotate the Sun's
        // direction into the body-fixed frame of date, whose prime meridian is
        // Greenwich, and subtract its longitude from the observer's. Using the
        // J2000 declination here instead would drag in the precession hole of
        // 0004 section 1.1.
        SpiceDouble j2000Direction[3] = {};
        radrec_c(1.0, sun.equatorial.rightAscensionDegrees * rpd_c(),
                 sun.equatorial.declinationDegrees * rpd_c(), j2000Direction);

        SpiceDouble rotation[3][3] = {};
        pxform_c("J2000", "IAU_EARTH", snapshot.epoch.tdbSecondsPastJ2000(), rotation);
        REQUIRE_FALSE(failed_c());

        SpiceDouble fixedDirection[3] = {};
        mxv_c(rotation, j2000Direction, fixedDirection);

        SpiceDouble range = 0.0;
        SpiceDouble longitude = 0.0;
        SpiceDouble latitude = 0.0;
        reclat_c(fixedDirection, &range, &longitude, &latitude);

        double hourAngle = kCopenhagen.longitudeDegrees - longitude * dpr_c();
        while (hourAngle > 180.0) {
            hourAngle -= 360.0;
        }
        while (hourAngle < -180.0) {
            hourAngle += 360.0;
        }
        lowestHourAngle = std::min(lowestHourAngle, hourAngle);
        highestHourAngle = std::max(highestHourAngle, hourAngle);
    }

    const double declinationSpan = highestDeclination - lowestDeclination;
    const double hourAngleSpan = highestHourAngle - lowestHourAngle;
    INFO("declination " << lowestDeclination << " to " << highestDeclination << ", span "
                        << declinationSpan);
    INFO("hour angle " << lowestHourAngle << " to " << highestHourAngle << ", span "
                       << hourAngleSpan);

    // Twice the obliquity, give or take the weekly sampling.
    REQUIRE(declinationSpan > 46.5);
    REQUIRE(declinationSpan < 47.2);
    REQUIRE(highestDeclination > 23.0);
    REQUIRE(lowestDeclination < -23.0);

    // The equation of time. The lower bound is the valuable assertion: a ribbon
    // that collapsed the Sun's hour angle to a constant -- by adding 86400 seconds
    // instead of a civil day, say -- would draw a vertical line and pass every
    // other check here.
    REQUIRE(hourAngleSpan > 7.0);
    REQUIRE(hourAngleSpan < 8.3);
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
