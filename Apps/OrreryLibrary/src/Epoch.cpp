// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include <orrery/Epoch.hpp>

#include <array>
#include <chrono>
#include <cstdio>

#include "SpiceGuard.hpp"

extern "C" {
#include <SpiceUsr.h>
}

namespace orrery {

std::expected<Epoch, SpiceError> Epoch::fromUtc(std::string_view utc) {
    detail::ensureSpiceReturnsInsteadOfExiting();

    // str2et_c takes a C string; string_view is not guaranteed null-terminated.
    const std::string text{utc};

    SpiceDouble et = 0.0;
    str2et_c(text.c_str(), &et);
    if (detail::spiceFailed()) {
        return std::unexpected(detail::takeSpiceError("str2et_c(\"" + text + "\")"));
    }
    return Epoch{et};
}

std::expected<std::string, SpiceError> Epoch::toUtc(int decimals) const {
    detail::ensureSpiceReturnsInsteadOfExiting();

    std::array<SpiceChar, 64> buffer{};
    et2utc_c(tdbSeconds_, "ISOC", static_cast<SpiceInt>(decimals),
             static_cast<SpiceInt>(buffer.size()), buffer.data());
    if (detail::spiceFailed()) {
        return std::unexpected(detail::takeSpiceError("et2utc_c"));
    }
    return std::string{buffer.data()};
}

std::expected<std::vector<Epoch>, SpiceError> dailySeries(std::string_view firstUtc, int dayCount,
                                                          int dayStride) {
    if (dayStride < 1) {
        return std::unexpected(SpiceError{
            .shortMessage = "ORRERY(BADDAYSTRIDE)",
            .longMessage = "dayStride must be at least 1; got " + std::to_string(dayStride) +
                           ". Use a negative dayCount to step backwards.",
            .context = "dailySeries",
        });
    }

    const auto first = Epoch::fromUtc(firstUtc);
    if (!first) {
        return std::unexpected(first.error());
    }

    // Normalise through SPICE so that any format str2et_c accepts can be the input,
    // while the text we then parse is always ISO calendar.
    const auto normalised = first->toUtc(3);
    if (!normalised) {
        return std::unexpected(normalised.error());
    }

    int year = 0;
    unsigned month = 0;
    unsigned day = 0;
    if (std::sscanf(normalised->c_str(), "%4d-%2u-%2u", &year, &month, &day) != 3) {
        return std::unexpected(SpiceError{
            .shortMessage = "ORRERY(BADTIMESTRING)",
            .longMessage = "Could not read a calendar date from \"" + *normalised + "\".",
            .context = "dailySeries",
        });
    }
    const std::string timeOfDay = normalised->substr(11);  // past "YYYY-MM-DDT"

    const int step = (dayCount < 0) ? -dayStride : dayStride;
    const int steps = (dayCount < 0) ? -dayCount : dayCount;

    std::vector<Epoch> epochs;
    epochs.reserve(static_cast<std::size_t>(steps));

    const std::chrono::year_month_day startDate{
        std::chrono::year{year}, std::chrono::month{month}, std::chrono::day{day}};
    auto date = std::chrono::sys_days{startDate};

    for (int index = 0; index < steps; ++index) {
        const std::chrono::year_month_day current{date};
        std::array<char, 64> text{};
        std::snprintf(text.data(), text.size(), "%04d-%02u-%02uT%s",
                      static_cast<int>(current.year()),
                      static_cast<unsigned>(current.month()),
                      static_cast<unsigned>(current.day()),
                      timeOfDay.c_str());

        const auto epoch = Epoch::fromUtc(text.data());
        if (!epoch) {
            return std::unexpected(epoch.error());
        }
        epochs.push_back(*epoch);
        date += std::chrono::days{step};
    }
    return epochs;
}

std::vector<Epoch> uniformSeries(Epoch first, double stepSeconds, int count) {
    std::vector<Epoch> epochs;
    if (count <= 0) {
        return epochs;
    }
    epochs.reserve(static_cast<std::size_t>(count));
    for (int index = 0; index < count; ++index) {
        epochs.push_back(Epoch::fromTdbSecondsPastJ2000(
            first.tdbSecondsPastJ2000() + stepSeconds * index));
    }
    return epochs;
}

}  // namespace orrery
