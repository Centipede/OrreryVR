// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "SpiceGuard.hpp"

#include <array>
#include <mutex>

extern "C" {
#include <SpiceUsr.h>
}

namespace orrery::detail {
namespace {

// CSPICE message length limits, from the Toolkit's error-handling documentation:
// a short message is at most 25 characters, a long message at most 1840.
constexpr std::size_t kShortMessageSize = 26;
constexpr std::size_t kLongMessageSize = 1841;

}  // namespace

void ensureSpiceReturnsInsteadOfExiting() {
    static std::once_flag once;
    std::call_once(once, [] {
        // erract_c and errprt_c take non-const SpiceChar* even when setting.
        char action[] = "RETURN";
        char devnull[] = "NONE";
        erract_c("SET", sizeof action, action);
        errprt_c("SET", sizeof devnull, devnull);
    });
}

bool spiceFailed() {
    return failed_c() == SPICETRUE;
}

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

}  // namespace orrery::detail
