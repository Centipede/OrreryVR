// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#ifndef ORRERY_STARS_HPP
#define ORRERY_STARS_HPP

#include <span>
#include <string_view>

#include <orrery/Export.hpp>

namespace orrery {

/// A star, treated as a fixed direction on the celestial sphere.
///
/// Stars carry no ephemeris, light time, parallax or phase, which is exactly why
/// they are the project's best test oracle: any error in a star's computed azimuth
/// and elevation is purely an error of frame or of time. Prove the stars and the
/// frame chain is proven; the Moon then exercises only the ephemeris on top.
///
/// Proper motion is ignored. Over the decades this application cares about it stays
/// far below naked-eye resolution -- the largest among these stars moves of the
/// order of an arcminute per century.
struct FixedStar {
    std::string_view name;
    double rightAscensionDegrees{};  ///< J2000
    double declinationDegrees{};     ///< J2000
    double visualMagnitude{};
};

/// The brightest stars, ordered by magnitude. Compiled in: a few kilobytes, so no
/// fetch script and no runtime dependency.
///
/// Positions are rounded J2000 values of the standard catalogue lineage (Yale
/// Bright Star / Hipparcos). **They were written from knowledge of those
/// catalogues, not transcribed from a file, and most of them are unverified.**
///
/// Seven -- Polaris, Arcturus, Vega, Aldebaran, Sirius, Capella and Canopus -- are
/// pinned by independent geometry in the tests. The other 93 are not, and no test
/// here can catch a wrong entry: the frame-chain tests validate the transform, and
/// a star with the wrong right ascension transforms exactly as correctly as a
/// right one. Treat an individual position as indicative until that is settled;
/// see Documentation/Planning/0004-Read-This-First.md.
[[nodiscard]] ORRERY_API std::span<const FixedStar> brightStars();

}  // namespace orrery

#endif  // ORRERY_STARS_HPP
