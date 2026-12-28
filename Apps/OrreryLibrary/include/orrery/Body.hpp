// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#ifndef ORRERY_BODY_HPP
#define ORRERY_BODY_HPP

#include <string>
#include <utility>

namespace orrery {

/// A solar-system body, identified the way SPICE identifies it.
///
/// Thin on purpose: a NAIF name is the lingua franca of every SPICE call, and
/// wrapping it stops a bare string being passed where a body is meant. Names SPICE
/// accepts include "MOON", "SUN", "EARTH" and barycentres like "MARS BARYCENTER".
class Body {
public:
    explicit Body(std::string naifName) : naifName_{std::move(naifName)} {}

    [[nodiscard]] const std::string& naifName() const noexcept { return naifName_; }

    friend bool operator==(const Body& left, const Body& right) noexcept {
        return left.naifName_ == right.naifName_;
    }

private:
    std::string naifName_;
};

/// The bodies in scope for now. Pillar §1 is about the Earth-Moon-Sun system; the
/// naked-eye planets are a later and purely additive step.
namespace body {

[[nodiscard]] inline Body sun() { return Body{"SUN"}; }
[[nodiscard]] inline Body moon() { return Body{"MOON"}; }
[[nodiscard]] inline Body earth() { return Body{"EARTH"}; }

}  // namespace body

}  // namespace orrery

#endif  // ORRERY_BODY_HPP
