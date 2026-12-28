// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include <orrery/Sky.hpp>

#include <array>
#include <cmath>
#include <string>

#include <orrery/Stars.hpp>

#include "SpiceGuard.hpp"

extern "C" {
#include <SpiceUsr.h>
}

namespace orrery {
namespace {

constexpr double kMetresPerKilometre = 1000.0;

const char* abcorrFor(Aberration aberration) {
    return aberration == Aberration::Apparent ? "LT+S" : "NONE";
}

/// The IAU body-fixed frame for a body, e.g. EARTH -> IAU_EARTH. This is the frame
/// a surface site is fixed in, and the one pck00011.tpc orients.
std::string bodyFixedFrame(const Body& body) {
    return "IAU_" + body.naifName();
}

/// An observer's site as a rectangular offset in the body-fixed frame.
struct SiteGeometry {
    std::array<SpiceDouble, 3> positionKm{};
    double latitudeRadians{};
    double longitudeRadians{};
};

std::expected<SiteGeometry, SpiceError> siteGeometry(const Body& centre, const SurfaceLocation& site) {
    SpiceDouble radii[3] = {};
    SpiceInt radiiCount = 0;
    bodvrd_c(centre.naifName().c_str(), "RADII", 3, &radiiCount, radii);
    if (detail::spiceFailed()) {
        return std::unexpected(
            detail::takeSpiceError("bodvrd_c(" + centre.naifName() + ", RADII)"));
    }

    const double equatorialRadius = radii[0];
    const double polarRadius = radii[2];
    const double flattening = (equatorialRadius - polarRadius) / equatorialRadius;

    SiteGeometry geometry{};
    geometry.latitudeRadians = site.latitudeDegrees * rpd_c();
    geometry.longitudeRadians = site.longitudeDegrees * rpd_c();

    georec_c(geometry.longitudeRadians, geometry.latitudeRadians,
             site.altitudeMetres / kMetresPerKilometre, equatorialRadius, flattening,
             geometry.positionKm.data());
    if (detail::spiceFailed()) {
        return std::unexpected(detail::takeSpiceError("georec_c"));
    }
    return geometry;
}

/// Local east / north / up basis at a planetodetic site, in the body-fixed frame.
///
/// "Up" is the ellipsoid normal, which is what planetodetic latitude denotes -- not
/// the direction to the body's centre. The two differ by up to about 0.19 degrees
/// on Earth, which is a third of a Moon width, so the distinction is not academic.
struct LocalFrame {
    std::array<SpiceDouble, 3> east{};
    std::array<SpiceDouble, 3> north{};
    std::array<SpiceDouble, 3> up{};
};

LocalFrame localFrameAt(double latitudeRadians, double longitudeRadians) {
    LocalFrame frame{};
    frame.up = {std::cos(latitudeRadians) * std::cos(longitudeRadians),
                std::cos(latitudeRadians) * std::sin(longitudeRadians),
                std::sin(latitudeRadians)};
    frame.east = {-std::sin(longitudeRadians), std::cos(longitudeRadians), 0.0};
    // east x north = up for a right-handed basis, hence north = up x east.
    vcrss_c(frame.up.data(), frame.east.data(), frame.north.data());
    return frame;
}

HorizonCoordinates horizonOf(const LocalFrame& frame, const SpiceDouble direction[3]) {
    const double east = vdot_c(direction, frame.east.data());
    const double north = vdot_c(direction, frame.north.data());
    const double up = vdot_c(direction, frame.up.data());

    double azimuth = std::atan2(east, north) * dpr_c();
    if (azimuth < 0.0) {
        azimuth += 360.0;
    }
    // asin of a dot product of unit vectors; clamp against rounding past +-1.
    const double sine = std::fmin(1.0, std::fmax(-1.0, up));
    return HorizonCoordinates{
        .azimuthDegrees = azimuth,
        .elevationDegrees = std::asin(sine) * dpr_c(),
    };
}

/// Rotates a J2000 direction into the centre body's body-fixed frame.
std::expected<std::array<SpiceDouble, 3>, SpiceError>
toBodyFixed(const Body& centre, Epoch epoch, const SpiceDouble j2000Direction[3]) {
    const std::string frame = bodyFixedFrame(centre);
    SpiceDouble rotation[3][3] = {};
    pxform_c("J2000", frame.c_str(), epoch.tdbSecondsPastJ2000(), rotation);
    if (detail::spiceFailed()) {
        return std::unexpected(detail::takeSpiceError("pxform_c(J2000 -> " + frame + ")"));
    }
    std::array<SpiceDouble, 3> fixed{};
    mxv_c(rotation, j2000Direction, fixed.data());
    return fixed;
}

EquatorialCoordinates equatorialOf(const SpiceDouble position[3], double* rangeKm) {
    SpiceDouble range = 0.0;
    SpiceDouble rightAscension = 0.0;
    SpiceDouble declination = 0.0;
    recrad_c(position, &range, &rightAscension, &declination);
    if (rangeKm != nullptr) {
        *rangeKm = range;
    }
    return EquatorialCoordinates{
        .rightAscensionDegrees = rightAscension * dpr_c(),
        .declinationDegrees = declination * dpr_c(),
    };
}

/// Mean radius of a body, for angular diameter.
std::expected<double, SpiceError> meanRadiusKm(const Body& body) {
    SpiceDouble radii[3] = {};
    SpiceInt radiiCount = 0;
    bodvrd_c(body.naifName().c_str(), "RADII", 3, &radiiCount, radii);
    if (detail::spiceFailed()) {
        return std::unexpected(detail::takeSpiceError("bodvrd_c(" + body.naifName() + ", RADII)"));
    }
    return (radii[0] + radii[1] + radii[2]) / 3.0;
}

}  // namespace

std::expected<HorizonCoordinates, SpiceError>
horizonFromEquatorial(const Observer& observer, Epoch epoch, EquatorialCoordinates direction) {
    detail::ensureSpiceReturnsInsteadOfExiting();

    if (!observer.site().has_value()) {
        return std::unexpected(SpiceError{
            .shortMessage = "ORRERY(NOHORIZON)",
            .longMessage = "This observer sits at a body's centre and so has no horizon. "
                           "Build it with Observer::on(body, site) to ask for azimuth "
                           "and elevation.",
            .context = "horizonFromEquatorial",
        });
    }

    SpiceDouble j2000Direction[3] = {};
    radrec_c(1.0, direction.rightAscensionDegrees * rpd_c(),
             direction.declinationDegrees * rpd_c(), j2000Direction);

    const auto fixed = toBodyFixed(observer.centre(), epoch, j2000Direction);
    if (!fixed) {
        return std::unexpected(fixed.error());
    }

    const SurfaceLocation& site = *observer.site();
    const LocalFrame frame = localFrameAt(site.latitudeDegrees * rpd_c(),
                                         site.longitudeDegrees * rpd_c());
    return horizonOf(frame, fixed->data());
}

std::expected<SkySnapshot, SpiceError>
observeSky(const Observer& observer, Epoch epoch, const SkyRequest& request) {
    detail::ensureSpiceReturnsInsteadOfExiting();

    const double et = epoch.tdbSecondsPastJ2000();
    const char* abcorr = abcorrFor(request.aberration);
    const std::string centreName = observer.centre().naifName();
    const std::string fixedFrame = bodyFixedFrame(observer.centre());

    // A site, if there is one, plus the local basis its azimuths are measured in.
    std::optional<SiteGeometry> site;
    std::optional<LocalFrame> frame;
    if (observer.site().has_value()) {
        auto geometry = siteGeometry(observer.centre(), *observer.site());
        if (!geometry) {
            return std::unexpected(geometry.error());
        }
        site = *geometry;
        frame = localFrameAt(site->latitudeRadians, site->longitudeRadians);
    }

    SkySnapshot snapshot{};
    snapshot.epoch = epoch;
    snapshot.bodies.reserve(request.bodies.size());

    for (const Body& target : request.bodies) {
        // Standing on a body, that body is the ground, not something in the sky.
        if (target == observer.centre()) {
            continue;
        }

        SpiceDouble state[6] = {};
        SpiceDouble lightTime = 0.0;

        if (site.has_value()) {
            // The observer is a fixed point in the body-fixed frame. This is the
            // whole reason the library exists: from Copenhagen the Moon sits about
            // 0.98 degrees -- two Moon widths -- from where a geocentric observer
            // would put it.
            spkcpo_c(target.naifName().c_str(), et, "J2000", "OBSERVER", abcorr,
                     site->positionKm.data(), centreName.c_str(), fixedFrame.c_str(),
                     state, &lightTime);
            if (detail::spiceFailed()) {
                return std::unexpected(
                    detail::takeSpiceError("spkcpo_c(" + target.naifName() + ")"));
            }
        } else {
            spkezr_c(target.naifName().c_str(), et, "J2000", abcorr, centreName.c_str(),
                     state, &lightTime);
            if (detail::spiceFailed()) {
                return std::unexpected(
                    detail::takeSpiceError("spkezr_c(" + target.naifName() + ")"));
            }
        }

        Apparition apparition{.body = target};
        apparition.equatorial = equatorialOf(state, &apparition.rangeKm);

        if (frame.has_value()) {
            const auto fixed = toBodyFixed(observer.centre(), epoch, state);
            if (!fixed) {
                return std::unexpected(fixed.error());
            }
            SpiceDouble unit[3] = {};
            vhat_c(fixed->data(), unit);
            apparition.horizon = horizonOf(*frame, unit);
        }

        const auto radius = meanRadiusKm(target);
        if (!radius) {
            return std::unexpected(radius.error());
        }
        if (apparition.rangeKm > *radius) {
            apparition.angularDiameterDegrees = 2.0 * std::asin(*radius / apparition.rangeKm) * dpr_c();
        }

        // Phase is taken from the centre body rather than the site: phaseq_c needs a
        // body known to the SPK, and the topocentric difference is far below what
        // any phase display resolves.
        if (target.naifName() == "SUN") {
            apparition.phaseAngleDegrees = 0.0;
            apparition.illuminatedFraction = 1.0;
        } else {
            const SpiceDouble phase =
                phaseq_c(et, target.naifName().c_str(), "SUN", centreName.c_str(), abcorr);
            if (detail::spiceFailed()) {
                return std::unexpected(
                    detail::takeSpiceError("phaseq_c(" + target.naifName() + ")"));
            }
            apparition.phaseAngleDegrees = phase * dpr_c();
            apparition.illuminatedFraction = (1.0 + std::cos(phase)) / 2.0;
        }

        snapshot.bodies.push_back(std::move(apparition));
    }

    if (request.includeStars) {
        for (const FixedStar& star : brightStars()) {
            if (star.visualMagnitude > request.starMagnitudeLimit) {
                continue;
            }
            StarSighting sighting{
                .name = star.name,
                .equatorial = {.rightAscensionDegrees = star.rightAscensionDegrees,
                               .declinationDegrees = star.declinationDegrees},
                .horizon = std::nullopt,
                .visualMagnitude = star.visualMagnitude,
            };
            if (frame.has_value()) {
                SpiceDouble j2000Direction[3] = {};
                radrec_c(1.0, star.rightAscensionDegrees * rpd_c(),
                         star.declinationDegrees * rpd_c(), j2000Direction);
                const auto fixed = toBodyFixed(observer.centre(), epoch, j2000Direction);
                if (!fixed) {
                    return std::unexpected(fixed.error());
                }
                sighting.horizon = horizonOf(*frame, fixed->data());
            }
            snapshot.stars.push_back(sighting);
        }
    }

    return snapshot;
}

std::expected<std::vector<SkySnapshot>, SpiceError>
observeSeries(const Observer& observer, std::span<const Epoch> epochs, const SkyRequest& request) {
    std::vector<SkySnapshot> snapshots;
    snapshots.reserve(epochs.size());
    for (const Epoch& epoch : epochs) {
        auto snapshot = observeSky(observer, epoch, request);
        if (!snapshot) {
            return std::unexpected(snapshot.error());
        }
        snapshots.push_back(std::move(*snapshot));
    }
    return snapshots;
}

}  // namespace orrery
