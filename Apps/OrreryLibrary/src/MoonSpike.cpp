// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// TEMPORARY -- scaffolding only. See include/orrery/MoonSpike.hpp.

#include <orrery/MoonSpike.hpp>

#include <cstdlib>
#include <mutex>

extern "C" {
#include <SpiceUsr.h>
}

namespace orrery {
namespace {

// CSPICE message length limits, from the Toolkit's error-handling documentation:
// a short message is at most 25 characters, a long message at most 1840.
constexpr std::size_t kShortMessageSize = 26;
constexpr std::size_t kLongMessageSize = 1841;

// CSPICE's default error action is to print a diagnostic and call exit(), which
// would take the whole process down because a kernel file was missing. Switch it
// to RETURN once, and silence its printing, so failures come back through
// failed_c() and we can turn them into values.
//
// erract_c and errprt_c take non-const SpiceChar* even when setting, hence the
// writable buffers.
void ensureSpiceReturnsInsteadOfExiting() {
    static std::once_flag once;
    std::call_once(once, [] {
        char action[] = "RETURN";
        char devnull[] = "NONE";
        erract_c("SET", sizeof action, action);
        errprt_c("SET", sizeof devnull, devnull);
    });
}

/// Drains CSPICE's error state into a SpiceError and resets it, so the next call
/// starts clean. Only meaningful when failed_c() is true.
SpiceError takeSpiceError(std::string context) {
    std::array<SpiceChar, kShortMessageSize> shortMessage{};
    std::array<SpiceChar, kLongMessageSize> longMessage{};

    getmsg_c("SHORT", static_cast<SpiceInt>(shortMessage.size()), shortMessage.data());
    getmsg_c("LONG", static_cast<SpiceInt>(longMessage.size()), longMessage.data());
    reset_c();

    return SpiceError{
        .shortMessage = shortMessage.data(),
        .longMessage = longMessage.data(),
        .context = std::move(context),
    };
}

}  // namespace

std::string SpiceError::describe() const {
    std::string out = context.empty() ? std::string{} : context + ": ";
    out += shortMessage.empty() ? "unknown SPICE error" : shortMessage;
    if (!longMessage.empty()) {
        out += " -- ";
        out += longMessage;
    }
    return out;
}

std::filesystem::path defaultKernelDirectory() {
    if (const char* fromEnvironment = std::getenv("ORRERY_KERNEL_DIR");
        fromEnvironment != nullptr && *fromEnvironment != '\0') {
        return std::filesystem::path{fromEnvironment};
    }
    return std::filesystem::path{ORRERY_KERNEL_DIR_DEFAULT};
}

std::expected<void, SpiceError> loadKernels(const std::filesystem::path& dir) {
    ensureSpiceReturnsInsteadOfExiting();

    // Leap seconds first: str2et_c needs it before it can read any UTC string.
    for (const char* kernel : {"naif0012.tls", "de440s.bsp"}) {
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
        if (failed_c()) {
            return std::unexpected(takeSpiceError("furnsh_c(" + path.string() + ")"));
        }
    }
    return {};
}

std::expected<BodyState, SpiceError> moonStateRelativeToEarth(std::string_view utc) {
    ensureSpiceReturnsInsteadOfExiting();

    // str2et_c takes a C string; string_view is not guaranteed null-terminated.
    const std::string utcText{utc};

    SpiceDouble ephemerisTime = 0.0;
    str2et_c(utcText.c_str(), &ephemerisTime);
    if (failed_c()) {
        return std::unexpected(takeSpiceError("str2et_c(\"" + utcText + "\")"));
    }

    SpiceDouble state[6] = {};
    SpiceDouble lightTime = 0.0;
    spkezr_c("MOON", ephemerisTime, "J2000", "NONE", "EARTH", state, &lightTime);
    if (failed_c()) {
        return std::unexpected(takeSpiceError("spkezr_c(MOON relative to EARTH)"));
    }

    return BodyState{
        .positionKm = {state[0], state[1], state[2]},
        .velocityKmPerS = {state[3], state[4], state[5]},
        .lightTimeSeconds = lightTime,
    };
}

}  // namespace orrery
