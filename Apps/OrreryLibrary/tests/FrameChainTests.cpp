// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// The frame chain: J2000 direction -> body-fixed -> local horizon.
//
// These are the tests that matter most, because they owe nothing to SPICE's
// ephemeris and almost nothing to SPICE at all. A star has no ephemeris, no light
// time, no parallax and no phase, so any error in its azimuth and elevation is
// purely an error of frame or of time. Each assertion below is a textbook
// identity that would hold if we had computed it with pencil and paper.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

#include <orrery/Sky.hpp>
#include <orrery/Stars.hpp>

#include "TestKernels.hpp"

extern "C" {
#include <SpiceUsr.h>
}

using namespace orrery;
using namespace orrery::testing;
using Catch::Approx;

namespace {

const FixedStar& star(std::string_view name) {
    const auto stars = brightStars();
    const auto found = std::ranges::find(stars, name, &FixedStar::name);
    REQUIRE(found != stars.end());
    return *found;
}

EquatorialCoordinates directionOf(const FixedStar& fixedStar) {
    return EquatorialCoordinates{
        .rightAscensionDegrees = fixedStar.rightAscensionDegrees,
        .declinationDegrees = fixedStar.declinationDegrees,
    };
}

}  // namespace

TEST_CASE("Polaris sits at an elevation equal to the observer's latitude", "[frame][star]") {
    requireKernels();

    // Polaris is 0.736 degrees from the true celestial pole, so its elevation
    // circles the latitude by that much over a day. The identity -- a pole star's
    // elevation IS your latitude -- is the oldest piece of celestial navigation
    // there is, and it depends on nothing but the frame chain being right.
    const auto& polaris = star("Polaris");
    const double offsetFromPole = 90.0 - polaris.declinationDegrees;
    REQUIRE(offsetFromPole == Approx(0.736).margin(0.01));

    const Observer observer = Observer::on(body::earth(), kCopenhagen);

    // Several epochs spread across a year: the result must not drift with time.
    for (const char* utc : {"2026-01-01T00:00:00", "2026-04-11T06:00:00",
                            "2026-07-23T12:00:00", "2026-11-02T18:00:00"}) {
        const auto epoch = Epoch::fromUtc(utc);
        REQUIRE(epoch.has_value());

        const auto horizon = horizonFromEquatorial(observer, *epoch, directionOf(polaris));
        REQUIRE(horizon.has_value());

        INFO("epoch " << utc << " gave elevation " << horizon->elevationDegrees);
        REQUIRE(horizon->elevationDegrees ==
                Approx(kCopenhagen.latitudeDegrees).margin(offsetFromPole + 0.02));
        // And it is always near due north or due south of it, never east or west.
        const double fromNorth = std::min(horizon->azimuthDegrees, 360.0 - horizon->azimuthDegrees);
        REQUIRE(fromNorth < 2.0);
    }
}

TEST_CASE("A star culminates due south at 90 - latitude + declination", "[frame][star]") {
    requireKernels();

    // The classic meridian-altitude formula. We find culmination by searching for
    // peak elevation across a day rather than being told when it happens, so the
    // test checks both the elevation and that azimuth really is due south there.
    const Observer observer = Observer::on(body::earth(), kCopenhagen);

    struct Case {
        std::string_view name;
        double declination;
    };
    const Case cases[] = {
        {"Arcturus", 19.182},
        {"Vega", 38.784},
        {"Aldebaran", 16.509},
        {"Sirius", -16.716},
    };

    for (const Case& testCase : cases) {
        const auto& subject = star(testCase.name);
        REQUIRE(subject.declinationDegrees == Approx(testCase.declination).margin(0.001));

        const auto start = Epoch::fromUtc("2026-06-12T00:00:00");
        REQUIRE(start.has_value());

        // One sidereal day in one-minute steps.
        double bestElevation = -1000.0;
        double azimuthAtBest = 0.0;
        for (int minute = 0; minute < 1436; ++minute) {
            const Epoch epoch =
                Epoch::fromTdbSecondsPastJ2000(start->tdbSecondsPastJ2000() + 60.0 * minute);
            const auto horizon = horizonFromEquatorial(observer, epoch, directionOf(subject));
            REQUIRE(horizon.has_value());
            if (horizon->elevationDegrees > bestElevation) {
                bestElevation = horizon->elevationDegrees;
                azimuthAtBest = horizon->azimuthDegrees;
            }
        }

        // The formula needs the declination OF DATE, not the J2000 catalogue
        // value. Precession moves Arcturus by about 0.12 degrees over the 26 years
        // since J2000 -- enough to fail a tight margin, and a welcome sign that the
        // frame chain really is applying precession rather than ignoring it.
        // IAU_EARTH's equator is the true equator of date, so a star's latitude in
        // that frame is its declination of date.
        SpiceDouble j2000Direction[3] = {};
        radrec_c(1.0, subject.rightAscensionDegrees * rpd_c(),
                 subject.declinationDegrees * rpd_c(), j2000Direction);
        SpiceDouble rotation[3][3] = {};
        pxform_c("J2000", "IAU_EARTH", start->tdbSecondsPastJ2000(), rotation);
        REQUIRE(failed_c() == SPICEFALSE);
        SpiceDouble ofDate[3] = {};
        mxv_c(rotation, j2000Direction, ofDate);
        SpiceDouble radius = 0.0;
        SpiceDouble longitudeOfDate = 0.0;
        SpiceDouble declinationOfDate = 0.0;
        reclat_c(ofDate, &radius, &longitudeOfDate, &declinationOfDate);

        const double predicted =
            90.0 - kCopenhagen.latitudeDegrees + declinationOfDate * dpr_c();

        INFO(testCase.name << ": peak " << bestElevation << " at azimuth " << azimuthAtBest
                           << ", predicted " << predicted << " from declination of date "
                           << declinationOfDate * dpr_c() << " (J2000 "
                           << subject.declinationDegrees << ")");
        REQUIRE(bestElevation == Approx(predicted).margin(0.02));
        // Due south, because every one of these culminates south of the zenith at
        // this latitude.
        REQUIRE(azimuthAtBest == Approx(180.0).margin(1.0));

        // Precession is real and must not be zero: over 26 years from J2000 it
        // shifts these declinations by of the order of a tenth of a degree. If a
        // future change started treating J2000 as the frame of date, this fails.
        const double precessionShift =
            std::abs(declinationOfDate * dpr_c() - subject.declinationDegrees);
        INFO(testCase.name << " precessed by " << precessionShift << " degrees");
        REQUIRE(precessionShift > 0.01);
        REQUIRE(precessionShift < 0.5);
    }
}

TEST_CASE("Circumpolar and never-rising stars behave as the latitude demands", "[frame][star]") {
    requireKernels();

    // From latitude L, a star never sets if dec > 90 - L, and never rises if
    // dec < -(90 - L). At Copenhagen that boundary is 34.32 degrees.
    const Observer observer = Observer::on(body::earth(), kCopenhagen);
    const double boundary = 90.0 - kCopenhagen.latitudeDegrees;

    const auto& capella = star("Capella");    // dec +46.0: circumpolar here
    const auto& canopus = star("Canopus");    // dec -52.7: never rises here
    REQUIRE(capella.declinationDegrees > boundary);
    REQUIRE(canopus.declinationDegrees < -boundary);

    const auto start = Epoch::fromUtc("2026-03-01T00:00:00");
    REQUIRE(start.has_value());

    double lowestCapella = 1000.0;
    double highestCanopus = -1000.0;
    for (int minute = 0; minute < 1436; minute += 4) {
        const Epoch epoch =
            Epoch::fromTdbSecondsPastJ2000(start->tdbSecondsPastJ2000() + 60.0 * minute);

        const auto capellaHorizon = horizonFromEquatorial(observer, epoch, directionOf(capella));
        const auto canopusHorizon = horizonFromEquatorial(observer, epoch, directionOf(canopus));
        REQUIRE(capellaHorizon.has_value());
        REQUIRE(canopusHorizon.has_value());

        lowestCapella = std::min(lowestCapella, capellaHorizon->elevationDegrees);
        highestCanopus = std::max(highestCanopus, canopusHorizon->elevationDegrees);
    }

    INFO("Capella never fell below " << lowestCapella);
    REQUIRE(lowestCapella > 0.0);
    INFO("Canopus never rose above " << highestCanopus);
    REQUIRE(highestCanopus < 0.0);
}

TEST_CASE("Our horizon transform agrees with SPICE's own azlcpo_c", "[frame][spice]") {
    requireKernels();

    // The frame maths in Sky.cpp is hand-written. This pins it against the
    // Toolkit's own azimuth/elevation routine, so a future change to our rotation
    // cannot quietly disagree with SPICE.
    const Observer observer = Observer::on(body::earth(), kCopenhagen);

    SpiceDouble radii[3] = {};
    SpiceInt radiiCount = 0;
    bodvrd_c("EARTH", "RADII", 3, &radiiCount, radii);
    const double flattening = (radii[0] - radii[2]) / radii[0];
    SpiceDouble sitePosition[3] = {};
    georec_c(kCopenhagen.longitudeDegrees * rpd_c(), kCopenhagen.latitudeDegrees * rpd_c(),
             0.0, radii[0], flattening, sitePosition);

    for (const char* utc : {"2026-06-12T20:00:00", "2026-12-21T04:30:00"}) {
        const auto epoch = Epoch::fromUtc(utc);
        REQUIRE(epoch.has_value());

        const SkyRequest request{.bodies = {body::moon(), body::sun()}};
        const auto snapshot = observeSky(observer, *epoch, request);
        REQUIRE(snapshot.has_value());

        for (const Apparition& apparition : snapshot->bodies) {
            REQUIRE(apparition.horizon.has_value());

            SpiceDouble azimuthElevation[6] = {};
            SpiceDouble lightTime = 0.0;
            // azccw false: azimuth measured clockwise from north, the compass
            // convention. elplsz true: elevation positive towards the zenith.
            azlcpo_c("ELLIPSOID", apparition.body.naifName().c_str(),
                     epoch->tdbSecondsPastJ2000(), "LT+S", SPICEFALSE, SPICETRUE,
                     sitePosition, "EARTH", "IAU_EARTH", azimuthElevation, &lightTime);
            REQUIRE(failed_c() == SPICEFALSE);

            const double spiceAzimuth = azimuthElevation[1] * dpr_c();
            const double spiceElevation = azimuthElevation[2] * dpr_c();

            INFO(apparition.body.naifName() << " at " << utc << ": ours "
                 << apparition.horizon->azimuthDegrees << "/"
                 << apparition.horizon->elevationDegrees << ", SPICE " << spiceAzimuth
                 << "/" << spiceElevation);
            REQUIRE(apparition.horizon->azimuthDegrees == Approx(spiceAzimuth).margin(1.0e-6));
            REQUIRE(apparition.horizon->elevationDegrees == Approx(spiceElevation).margin(1.0e-6));
        }
    }
}

TEST_CASE("An observer at a body's centre has no horizon", "[frame]") {
    requireKernels();

    const Observer centre = Observer::atCentreOf(body::earth());
    REQUIRE_FALSE(centre.hasHorizon());

    const auto epoch = Epoch::fromUtc("2026-06-12T20:00:00");
    REQUIRE(epoch.has_value());

    // Asking for azimuth where none exists is an error, not a plausible zero.
    const auto horizon = horizonFromEquatorial(centre, *epoch, EquatorialCoordinates{0.0, 0.0});
    REQUIRE_FALSE(horizon.has_value());
    REQUIRE(horizon.error().shortMessage == "ORRERY(NOHORIZON)");

    const auto snapshot = observeSky(centre, *epoch, SkyRequest{.bodies = {body::moon()}});
    REQUIRE(snapshot.has_value());
    REQUIRE(snapshot->bodies.size() == 1);
    REQUIRE_FALSE(snapshot->bodies.front().horizon.has_value());
}
