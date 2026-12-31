// Orrery VR -- visualizer.
// Copyright (c) 2026 Rene Jensen. MIT licence; see /LICENSE.

#ifndef ORRERY_VISUALIZER_PROJECTION_HPP
#define ORRERY_VISUALIZER_PROJECTION_HPP

#include <cmath>

// Deliberately free of both raylib and SPICE.
//
// This is the only part of the visualizer that can be unit-tested -- rendering
// cannot be -- so it is kept in a header that depends on nothing. Everything here
// is pure geometry on the unit sphere; see Apps/OrreryVisualizer/tests.

namespace orreryvis {

/// A direction in the observer's local sky, in the renderer's axis convention.
///
/// **x east, y up, z south.** Right-handed (x cross y = z), and y-up because that
/// is what OpenGL and therefore raylib's camera expect. South rather than north on
/// z is not a choice: with east on x and up on y, right-handedness fixes it.
///
/// Note this is NOT the ENU ordering the library uses internally. The conversion
/// happens here, once, in directionFromHorizon.
struct Vec3 {
    double x{};  ///< east
    double y{};  ///< up
    double z{};  ///< south
};

/// A direction as the sky API gives it: azimuth clockwise from true north,
/// elevation above the horizon. Mirrors orrery::HorizonCoordinates, but kept
/// separate so this header stays dependency-free.
struct Horizon {
    double azimuthDegrees{};
    double elevationDegrees{};
};

inline constexpr double kDegreesToRadians = 3.14159265358979323846 / 180.0;
inline constexpr double kRadiansToDegrees = 180.0 / 3.14159265358979323846;

[[nodiscard]] inline double dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] inline Vec3 cross(Vec3 a, Vec3 b) {
    return Vec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

[[nodiscard]] inline double length(Vec3 v) { return std::sqrt(dot(v, v)); }

[[nodiscard]] inline Vec3 scaled(Vec3 v, double factor) {
    return Vec3{v.x * factor, v.y * factor, v.z * factor};
}

[[nodiscard]] inline Vec3 normalised(Vec3 v) {
    const double len = length(v);
    return (len > 0.0) ? scaled(v, 1.0 / len) : Vec3{0.0, 1.0, 0.0};
}

/// Azimuth folded into [0, 360).
[[nodiscard]] inline double normaliseAzimuth(double degrees) {
    double folded = std::fmod(degrees, 360.0);
    if (folded < 0.0) {
        folded += 360.0;
    }
    return folded;
}

/// A unit direction for an azimuth and elevation.
///
/// Azimuth is clockwise from north, which is the navigator's convention and the
/// one the sky API uses: north 0, east 90, south 180, west 270.
[[nodiscard]] inline Vec3 directionFromHorizon(Horizon horizon) {
    const double azimuth = horizon.azimuthDegrees * kDegreesToRadians;
    const double elevation = horizon.elevationDegrees * kDegreesToRadians;
    const double horizontal = std::cos(elevation);
    return Vec3{
        horizontal * std::sin(azimuth),   // east
        std::sin(elevation),              // up
        -horizontal * std::cos(azimuth),  // south = -north
    };
}

/// The inverse. Needed for the crosshair read-out: the camera's own aim is held as
/// a direction, and has to be reported back in the same units the sky API speaks.
[[nodiscard]] inline Horizon horizonFromDirection(Vec3 direction) {
    const Vec3 unit = normalised(direction);
    // atan2(east, north) -- and north is -z.
    const double azimuth = std::atan2(unit.x, -unit.z) * kRadiansToDegrees;
    // Clamped because a round trip through normalise can leave |y| a hair over 1.
    const double sine = (unit.y > 1.0) ? 1.0 : ((unit.y < -1.0) ? -1.0 : unit.y);
    return Horizon{normaliseAzimuth(azimuth), std::asin(sine) * kRadiansToDegrees};
}

/// Angle between two directions.
///
/// atan2 of the cross and dot products rather than acos of the dot: acos loses
/// most of its precision for small angles, and small angles are exactly what this
/// is for -- picking the object nearest the crosshair, and measuring a Moon half a
/// degree wide.
[[nodiscard]] inline double angularSeparationDegrees(Vec3 a, Vec3 b) {
    return std::atan2(length(cross(a, b)), dot(a, b)) * kRadiansToDegrees;
}

[[nodiscard]] inline double angularSeparationDegrees(Horizon a, Horizon b) {
    return angularSeparationDegrees(directionFromHorizon(a), directionFromHorizon(b));
}

/// A direction exactly `angleDegrees` away from `direction`, in an unspecified but
/// well-defined direction.
///
/// Which way it tilts does not matter: this exists to measure how many pixels an
/// angle covers on screen, by projecting both this and the original and taking the
/// distance. That keeps the apparent size of the Sun and Moon honest under any
/// field of view, with no small-angle approximation anywhere, and it degrades
/// gracefully at the zenith, where "tilt towards the horizon" would not.
[[nodiscard]] inline Vec3 offsetByAngle(Vec3 direction, double angleDegrees) {
    const Vec3 unit = normalised(direction);
    // Any vector not parallel to `unit` will do; pick whichever axis it leans on
    // least, so the cross product never collapses.
    const Vec3 helper = (std::abs(unit.y) < 0.9) ? Vec3{0.0, 1.0, 0.0} : Vec3{1.0, 0.0, 0.0};
    const Vec3 axis = normalised(cross(unit, helper));
    const double angle = angleDegrees * kDegreesToRadians;
    // Rodrigues, simplified: the axis is perpendicular to the vector by
    // construction, so the (1 - cos) term drops out.
    const Vec3 perpendicular = cross(axis, unit);
    return Vec3{
        unit.x * std::cos(angle) + perpendicular.x * std::sin(angle),
        unit.y * std::cos(angle) + perpendicular.y * std::sin(angle),
        unit.z * std::cos(angle) + perpendicular.z * std::sin(angle),
    };
}

/// The radius a sphere needs, at `distance`, to subtend `angularDiameterDegrees`.
///
/// A sphere of radius r at distance d subtends 2*asin(r/d), so r = d*sin(theta/2).
/// That is the exact inverse of how the library computes angular diameter, which
/// means a disc drawn with this covers precisely the angle the ephemeris reports.
[[nodiscard]] inline double sphereRadiusForAngularDiameter(double distance,
                                                           double angularDiameterDegrees) {
    return distance * std::sin(0.5 * angularDiameterDegrees * kDegreesToRadians);
}

/// Keeps the camera's aim off the poles.
///
/// A camera looking exactly at the zenith has no well-defined "up", and raylib
/// will produce a degenerate view matrix rather than complain. Half a degree of
/// margin costs nothing and is invisible.
[[nodiscard]] inline double clampCameraElevation(double degrees) {
    constexpr double limit = 89.5;
    return (degrees > limit) ? limit : ((degrees < -limit) ? -limit : degrees);
}

}  // namespace orreryvis

#endif  // ORRERY_VISUALIZER_PROJECTION_HPP
