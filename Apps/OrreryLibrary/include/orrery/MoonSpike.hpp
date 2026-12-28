// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// TEMPORARY -- scaffolding only.
//
// This is the CSPICE smoke test from the original spike (Work/Test/Spice/test1.cpp),
// moved in so that there is something real to build and link. It is NOT the shape
// of the eventual API: there will be no free function per body, and positions will
// not be handed out as raw arrays. Expect this whole file to be deleted once the
// real time/frame/body model lands.
//
// What it is worth keeping from here is the error-handling boundary: CSPICE does
// not throw, it prints and calls exit(). Everything below converts that into a
// std::expected before it reaches a caller.

#ifndef ORRERY_MOONSPIKE_HPP
#define ORRERY_MOONSPIKE_HPP

#include <array>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

#include <orrery/Export.hpp>

namespace orrery {

/// A failure reported by CSPICE, captured instead of printed.
struct SpiceError {
    std::string shortMessage;  ///< e.g. "SPICE(NOSUCHFILE)"
    std::string longMessage;   ///< CSPICE's explanatory text
    std::string context;       ///< what we were doing, added by us

    [[nodiscard]] ORRERY_API std::string describe() const;
};

/// Position and velocity of one body relative to another, in a stated frame.
struct BodyState {
    std::array<double, 3> positionKm{};
    std::array<double, 3> velocityKmPerS{};
    double lightTimeSeconds{};
};

/// Where kernels live: $ORRERY_KERNEL_DIR if set, else the directory configured
/// at build time (normally <repo>/Kernels).
[[nodiscard]] ORRERY_API std::filesystem::path defaultKernelDirectory();

/// Loads the minimum kernel set (leap seconds + planetary ephemeris) from `dir`.
/// Safe to call more than once; CSPICE tolerates reloading a kernel.
ORRERY_API std::expected<void, SpiceError> loadKernels(const std::filesystem::path& dir);

/// Moon state relative to Earth in the J2000 frame, with no aberration correction.
/// `utc` is anything str2et_c accepts, e.g. "2026-06-12T20:00:00".
/// Requires loadKernels() to have succeeded.
[[nodiscard]] ORRERY_API std::expected<BodyState, SpiceError>
moonStateRelativeToEarth(std::string_view utc);

}  // namespace orrery

#endif  // ORRERY_MOONSPIKE_HPP
