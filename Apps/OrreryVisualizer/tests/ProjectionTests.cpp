// Orrery VR -- visualizer.
// Copyright (c) 2026 Rene Jensen. MIT licence; see /LICENSE.

// Rendering cannot be unit-tested. The geometry underneath it can, and every
// mistake this file is written to catch -- a flipped axis, a swapped sine, a
// small-angle approximation -- would otherwise show up only as a sky that looks
// subtly plausible and is wrong.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <visualizer/Projection.hpp>

using Catch::Approx;
using namespace orreryvis;

namespace {

void requireClose(Vec3 actual, Vec3 expected, double margin = 1e-12) {
    REQUIRE(actual.x == Approx(expected.x).margin(margin));
    REQUIRE(actual.y == Approx(expected.y).margin(margin));
    REQUIRE(actual.z == Approx(expected.z).margin(margin));
}

}  // namespace

TEST_CASE("The cardinal directions land on the axes they are supposed to", "[projection]") {
    // If any of these is wrong the whole sky is mirrored or rotated, and nothing
    // else in the application will tell you so.
    requireClose(directionFromHorizon({0.0, 0.0}), Vec3{0.0, 0.0, -1.0});    // north
    requireClose(directionFromHorizon({90.0, 0.0}), Vec3{1.0, 0.0, 0.0});    // east
    requireClose(directionFromHorizon({180.0, 0.0}), Vec3{0.0, 0.0, 1.0});   // south
    requireClose(directionFromHorizon({270.0, 0.0}), Vec3{-1.0, 0.0, 0.0});  // west
    requireClose(directionFromHorizon({0.0, 90.0}), Vec3{0.0, 1.0, 0.0});    // zenith
    requireClose(directionFromHorizon({0.0, -90.0}), Vec3{0.0, -1.0, 0.0});  // nadir
}

TEST_CASE("The axis convention really is right-handed", "[projection]") {
    // x cross y == z. Stated as a test because the comment in the header claims
    // it, and a left-handed basis would still produce a picture -- just a mirrored
    // one, with the Moon rising in the west.
    const Vec3 east = directionFromHorizon({90.0, 0.0});
    const Vec3 up = directionFromHorizon({0.0, 90.0});
    const Vec3 south = directionFromHorizon({180.0, 0.0});
    requireClose(cross(east, up), south);
}

TEST_CASE("Direction and horizon coordinates round-trip", "[projection]") {
    for (double azimuth = 0.0; azimuth < 360.0; azimuth += 17.0) {
        for (double elevation = -85.0; elevation <= 85.0; elevation += 13.0) {
            const Horizon original{azimuth, elevation};
            const Horizon returned = horizonFromDirection(directionFromHorizon(original));
            REQUIRE(returned.azimuthDegrees == Approx(azimuth).margin(1e-10));
            REQUIRE(returned.elevationDegrees == Approx(elevation).margin(1e-10));
        }
    }
}

TEST_CASE("Azimuth normalisation folds into one turn", "[projection]") {
    REQUIRE(normaliseAzimuth(0.0) == Approx(0.0));
    REQUIRE(normaliseAzimuth(360.0) == Approx(0.0).margin(1e-12));
    REQUIRE(normaliseAzimuth(-90.0) == Approx(270.0));
    REQUIRE(normaliseAzimuth(450.0) == Approx(90.0));
    REQUIRE(normaliseAzimuth(-721.0) == Approx(359.0));
}

TEST_CASE("Angular separation agrees with the spherical law of cosines", "[projection]") {
    // An independent formula, not a rearrangement of the one under test: the
    // library's own frame tests take the same approach, and for the same reason.
    const auto bySphericalLaw = [](Horizon a, Horizon b) {
        const double elevationA = a.elevationDegrees * kDegreesToRadians;
        const double elevationB = b.elevationDegrees * kDegreesToRadians;
        const double azimuthGap = (a.azimuthDegrees - b.azimuthDegrees) * kDegreesToRadians;
        const double cosine = std::sin(elevationA) * std::sin(elevationB) +
                              std::cos(elevationA) * std::cos(elevationB) * std::cos(azimuthGap);
        return std::acos((cosine > 1.0) ? 1.0 : ((cosine < -1.0) ? -1.0 : cosine)) *
               kRadiansToDegrees;
    };

    for (double azimuth = 0.0; azimuth < 360.0; azimuth += 41.0) {
        for (double elevation = -80.0; elevation <= 80.0; elevation += 23.0) {
            const Horizon a{azimuth, elevation};
            const Horizon b{azimuth + 37.0, elevation - 29.0};
            REQUIRE(angularSeparationDegrees(a, b) == Approx(bySphericalLaw(a, b)).margin(1e-9));
        }
    }
}

TEST_CASE("Angular separation handles the obvious cases", "[projection]") {
    REQUIRE(angularSeparationDegrees(Horizon{0.0, 0.0}, Horizon{0.0, 0.0}) == Approx(0.0).margin(1e-12));
    REQUIRE(angularSeparationDegrees(Horizon{0.0, 0.0}, Horizon{90.0, 0.0}) == Approx(90.0));
    REQUIRE(angularSeparationDegrees(Horizon{0.0, 0.0}, Horizon{180.0, 0.0}) == Approx(180.0));
    REQUIRE(angularSeparationDegrees(Horizon{0.0, 0.0}, Horizon{0.0, 90.0}) == Approx(90.0));
    REQUIRE(angularSeparationDegrees(Horizon{0.0, 90.0}, Horizon{123.0, 90.0}) == Approx(0.0).margin(1e-12));
}

TEST_CASE("Azimuth difference is not angular separation near the zenith", "[projection]") {
    // Meridians converge. Anybody later "simplifying" the crosshair pick to a
    // subtraction of azimuths will pass every test above and fail this one -- at
    // 80 degrees up, 30 degrees of azimuth is barely 5 degrees of sky.
    const double separation =
        angularSeparationDegrees(Horizon{0.0, 80.0}, Horizon{30.0, 80.0});
    REQUIRE(separation < 6.0);
    REQUIRE(separation > 5.0);

    // At the horizon the two do coincide, which is why the mistake survives casual
    // testing.
    REQUIRE(angularSeparationDegrees(Horizon{0.0, 0.0}, Horizon{30.0, 0.0}) == Approx(30.0));
}

TEST_CASE("offsetByAngle moves by exactly the angle asked for", "[projection]") {
    // Including at the zenith and the nadir, where a naive "tilt towards the
    // horizon" would divide by zero.
    const Horizon places[] = {{0.0, 0.0},   {90.0, 45.0}, {217.0, -30.0},
                              {0.0, 90.0},  {0.0, -90.0}, {355.0, 89.9}};
    const double angles[] = {0.001, 0.25, 0.5, 5.0, 45.0, 120.0};

    for (const Horizon& place : places) {
        const Vec3 direction = directionFromHorizon(place);
        for (const double angle : angles) {
            const Vec3 moved = offsetByAngle(direction, angle);
            REQUIRE(length(moved) == Approx(1.0).margin(1e-12));
            REQUIRE(angularSeparationDegrees(direction, moved) == Approx(angle).margin(1e-9));
        }
    }
}

TEST_CASE("A drawn sphere subtends the angular diameter the ephemeris reported",
          "[projection]") {
    // The inverse of the library's own 2*asin(radius/range). If these two ever
    // disagree, the Moon on screen is not the size the numbers beside it claim,
    // which would quietly undermine the one thing this application is for.
    const double distances[] = {1.0, 10.0, 100.0, 1000.0};
    const double diameters[] = {0.4904, 0.5248, 0.5488, 2.0, 30.0};

    for (const double distance : distances) {
        for (const double diameter : diameters) {
            const double radius = sphereRadiusForAngularDiameter(distance, diameter);
            const double subtended = 2.0 * std::asin(radius / distance) * kRadiansToDegrees;
            REQUIRE(subtended == Approx(diameter).margin(1e-10));
        }
    }
}

TEST_CASE("Small angles do not collapse to zero", "[projection]") {
    // Half a degree at a sky radius of 100 is 0.44 units. If this ever returns
    // zero the Sun and Moon vanish, which is a plausible way to lose an afternoon.
    const double radius = sphereRadiusForAngularDiameter(100.0, 0.5248);
    REQUIRE(radius > 0.4);
    REQUIRE(radius < 0.5);
}

TEST_CASE("Camera elevation stays off the poles", "[projection]") {
    REQUIRE(clampCameraElevation(0.0) == Approx(0.0));
    REQUIRE(clampCameraElevation(89.4) == Approx(89.4));
    REQUIRE(clampCameraElevation(90.0) == Approx(89.5));
    REQUIRE(clampCameraElevation(1000.0) == Approx(89.5));
    REQUIRE(clampCameraElevation(-90.0) == Approx(-89.5));
}
