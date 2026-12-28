// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#ifndef ORRERY_OBSERVER_HPP
#define ORRERY_OBSERVER_HPP

#include <optional>
#include <utility>

#include <orrery/Body.hpp>

namespace orrery {

/// A point on (or above) a body's reference ellipsoid.
///
/// Deliberately not called "geodetic": the geometry is body-agnostic, since
/// georec_c takes equatorial radius and flattening as plain arguments and
/// bodvrd_c supplies them for any body with a PCK entry.
///
/// Longitude is **planetodetic and east-positive, always** -- on every body,
/// without exception. That is what georec_c consumes.
///
/// Beware when displaying: IAU *planetographic* longitude runs positive WEST on
/// prograde bodies and positive EAST on retrograde ones, with Earth, the Moon and
/// the Sun as explicit exceptions measured east. Convert at the edges with
/// recpgr_c / pgrrec_c, which read the body's spin sense from the kernel pool.
/// Never reuse Earth's convention on another body by assumption.
struct SurfaceLocation {
    double latitudeDegrees{};
    double longitudeDegrees{};  ///< east-positive, see above
    double altitudeMetres{};
};

/// Where the sky is being looked at from.
///
/// With no site, the observer sits at the body's centre -- useful for orbital
/// questions, but wrong for a sky: from Copenhagen the Moon is 0.98 degrees, about
/// two Moon diameters, away from where a geocentric observer puts it.
class Observer {
public:
    [[nodiscard]] static Observer atCentreOf(Body centre) {
        return Observer{std::move(centre), std::nullopt};
    }

    [[nodiscard]] static Observer on(Body centre, SurfaceLocation site) {
        return Observer{std::move(centre), site};
    }

    [[nodiscard]] const Body& centre() const noexcept { return centre_; }
    [[nodiscard]] const std::optional<SurfaceLocation>& site() const noexcept { return site_; }

    /// Azimuth and elevation only mean something when there is a site to measure
    /// them from.
    [[nodiscard]] bool hasHorizon() const noexcept { return site_.has_value(); }

private:
    Observer(Body centre, std::optional<SurfaceLocation> site)
        : centre_{std::move(centre)}, site_{site} {}

    Body centre_;
    std::optional<SurfaceLocation> site_;
};

}  // namespace orrery

#endif  // ORRERY_OBSERVER_HPP
