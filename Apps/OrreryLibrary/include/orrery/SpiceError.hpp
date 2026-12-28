// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#ifndef ORRERY_SPICEERROR_HPP
#define ORRERY_SPICEERROR_HPP

#include <string>

#include <orrery/Export.hpp>

namespace orrery {

/// A failure reported by CSPICE, captured as a value instead of printed.
///
/// CSPICE does not throw. Its default error action prints a diagnostic and calls
/// exit(), so a missing kernel would take the process down. The library sets SPICE
/// to RETURN mode and converts failures into this type.
struct SpiceError {
    std::string shortMessage;  ///< e.g. "SPICE(NOSUCHFILE)"
    std::string longMessage;   ///< CSPICE's explanatory text
    std::string context;       ///< what we were doing, added by us

    [[nodiscard]] ORRERY_API std::string describe() const;
};

}  // namespace orrery

#endif  // ORRERY_SPICEERROR_HPP
