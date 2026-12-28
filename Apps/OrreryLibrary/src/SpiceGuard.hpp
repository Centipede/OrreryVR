// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Internal: the CSPICE error boundary. Not installed, not part of the public API.

#ifndef ORRERY_SRC_SPICEGUARD_HPP
#define ORRERY_SRC_SPICEGUARD_HPP

#include <string>

#include <orrery/SpiceError.hpp>

namespace orrery::detail {

/// Switches CSPICE to RETURN mode and silences its printing, once per process.
/// Every public entry point must call this before touching SPICE.
void ensureSpiceReturnsInsteadOfExiting();

/// True when CSPICE has a pending error.
[[nodiscard]] bool spiceFailed();

/// Drains CSPICE's error state into a SpiceError and resets it, so the next call
/// starts clean. Only meaningful when spiceFailed() is true.
[[nodiscard]] SpiceError takeSpiceError(std::string context);

}  // namespace orrery::detail

#endif  // ORRERY_SRC_SPICEGUARD_HPP
