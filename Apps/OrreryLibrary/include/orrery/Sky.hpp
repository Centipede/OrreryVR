// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#ifndef ORRERY_SKY_HPP
#define ORRERY_SKY_HPP

#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <orrery/Body.hpp>
#include <orrery/Epoch.hpp>
#include <orrery/Export.hpp>
#include <orrery/Observer.hpp>
#include <orrery/SpiceError.hpp>

namespace orrery {

/// Whether to report where a body *appears* or where it geometrically *is*.
enum class Aberration {
    /// True geometric direction. Honest, but not what anybody sees.
    Geometric,
    /// Corrected for light time and stellar aberration (SPICE "LT+S"): where the
    /// body appears in the sky. The default, because the whole point is to match
    /// what you see when you walk outside.
    Apparent,
};

/// Direction in the observer's local horizon frame.
struct HorizonCoordinates {
    /// Degrees clockwise from true north: north 0, east 90, south 180, west 270.
    double azimuthDegrees{};
    /// Degrees above the horizon; negative means below it, which the Time Ribbon
    /// relies on, since ghost moons spend much of their time underground.
    double elevationDegrees{};
};

/// Direction on the celestial sphere, J2000.
struct EquatorialCoordinates {
    double rightAscensionDegrees{};
    double declinationDegrees{};
};

/// One body as seen by one observer at one instant.
struct Apparition {
    Body body;
    EquatorialCoordinates equatorial{};
    /// Absent when the observer is at a body's centre and so has no horizon.
    /// Deliberately optional rather than zeroed: asking for azimuth where none
    /// exists should be a visible mistake, not a plausible wrong number.
    std::optional<HorizonCoordinates> horizon{};
    double rangeKm{};
    double angularDiameterDegrees{};
    /// Sun-body-observer angle. Zero for the Sun itself.
    double phaseAngleDegrees{};
    /// 0 at new, 1 at full.
    double illuminatedFraction{};
};

/// One star as seen by one observer at one instant.
struct StarSighting {
    std::string_view name;
    EquatorialCoordinates equatorial{};
    std::optional<HorizonCoordinates> horizon{};
    double visualMagnitude{};
};

/// What to ask the sky for.
struct SkyRequest {
    std::vector<Body> bodies{};
    bool includeStars{false};
    /// Stars fainter than this are left out. 6.0 is roughly the naked-eye limit.
    double starMagnitudeLimit{6.0};
    Aberration aberration{Aberration::Apparent};
};

/// The sky at one instant from one place.
struct SkySnapshot {
    Epoch epoch{};
    std::vector<Apparition> bodies{};
    std::vector<StarSighting> stars{};
};

/// The sky as seen by `observer` at `epoch`.
///
/// A body equal to the observer's own centre is skipped: standing on Earth, Earth
/// is the ground rather than a sky object. Standing somewhere else, it is simply a
/// target like any other, with no special case needed.
[[nodiscard]] ORRERY_API std::expected<SkySnapshot, SpiceError>
observeSky(const Observer& observer, Epoch epoch, const SkyRequest& request);

/// One snapshot per epoch -- the Time Ribbon.
///
/// Horizon coordinates are expressed in the site's local frame at each instant, so
/// the frame travels with the observer and successive samples overlay directly,
/// with no further transform. Pair with dailySeries() for the day-to-day staircase
/// at a fixed clock time, or uniformSeries() to sweep hours.
[[nodiscard]] ORRERY_API std::expected<std::vector<SkySnapshot>, SpiceError>
observeSeries(const Observer& observer, std::span<const Epoch> epochs, const SkyRequest& request);

/// Converts a J2000 celestial direction into the observer's local horizon frame.
///
/// Public because it is the frame chain that everything else rests on, and the
/// thing most worth testing directly: a star put through here must come out at its
/// textbook elevation.
[[nodiscard]] ORRERY_API std::expected<HorizonCoordinates, SpiceError>
horizonFromEquatorial(const Observer& observer, Epoch epoch, EquatorialCoordinates direction);

}  // namespace orrery

#endif  // ORRERY_SKY_HPP
