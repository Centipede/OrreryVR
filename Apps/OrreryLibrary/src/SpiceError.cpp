// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include <orrery/SpiceError.hpp>

namespace orrery {

std::string SpiceError::describe() const {
    std::string out = context.empty() ? std::string{} : context + ": ";
    out += shortMessage.empty() ? "unknown SPICE error" : shortMessage;
    if (!longMessage.empty()) {
        out += " -- ";
        out += longMessage;
    }
    return out;
}

}  // namespace orrery
