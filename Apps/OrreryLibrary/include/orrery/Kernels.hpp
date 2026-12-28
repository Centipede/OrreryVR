// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#ifndef ORRERY_KERNELS_HPP
#define ORRERY_KERNELS_HPP

#include <expected>
#include <filesystem>

#include <orrery/Export.hpp>
#include <orrery/SpiceError.hpp>

namespace orrery {

/// Where kernels live: $ORRERY_KERNEL_DIR if set, else the directory configured at
/// build time (normally <repo>/Kernels).
[[nodiscard]] ORRERY_API std::filesystem::path defaultKernelDirectory();

/// Loads the minimum kernel set from `dir`: leap seconds, planetary ephemeris, and
/// the planetary constants giving body radii and IAU frame orientations.
/// Safe to call more than once.
ORRERY_API std::expected<void, SpiceError> loadKernels(const std::filesystem::path& dir);

}  // namespace orrery

#endif  // ORRERY_KERNELS_HPP
