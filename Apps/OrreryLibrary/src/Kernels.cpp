// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include <orrery/Kernels.hpp>

#include <cstdlib>

#include "SpiceGuard.hpp"

extern "C" {
#include <SpiceUsr.h>
}

namespace orrery {

std::filesystem::path defaultKernelDirectory() {
    if (const char* fromEnvironment = std::getenv("ORRERY_KERNEL_DIR");
        fromEnvironment != nullptr && *fromEnvironment != '\0') {
        return std::filesystem::path{fromEnvironment};
    }
    return std::filesystem::path{ORRERY_KERNEL_DIR_DEFAULT};
}

std::expected<void, SpiceError> loadKernels(const std::filesystem::path& dir) {
    detail::ensureSpiceReturnsInsteadOfExiting();

    // Leap seconds first: str2et_c needs it before it can read any UTC string.
    for (const char* kernel : {"naif0012.tls", "de440s.bsp", "pck00011.tpc"}) {
        const std::filesystem::path path = dir / kernel;

        // CSPICE would report a missing file itself, but its message does not name
        // the fetch script, and this is overwhelmingly the first thing to go wrong.
        if (!std::filesystem::exists(path)) {
            return std::unexpected(SpiceError{
                .shortMessage = "SPICE(NOSUCHFILE)",
                .longMessage = "Kernel not found at " + path.string() +
                               ". Run ./Scripts/fetch-kernels.sh, or point "
                               "$ORRERY_KERNEL_DIR at an existing kernel directory.",
                .context = "loadKernels",
            });
        }

        furnsh_c(path.c_str());
        if (detail::spiceFailed()) {
            return std::unexpected(detail::takeSpiceError("furnsh_c(" + path.string() + ")"));
        }
    }
    return {};
}

}  // namespace orrery
