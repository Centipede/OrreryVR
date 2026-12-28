// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#ifndef ORRERY_EPOCH_HPP
#define ORRERY_EPOCH_HPP

#include <compare>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include <orrery/Export.hpp>
#include <orrery/SpiceError.hpp>

namespace orrery {

/// An instant, held as SPICE holds it: TDB seconds past the J2000 epoch.
///
/// Construct from UTC and let SPICE do the conversion -- it needs the leapseconds
/// kernel, which is why fromUtc can fail.
class Epoch {
public:
    Epoch() = default;

    [[nodiscard]] static ORRERY_API std::expected<Epoch, SpiceError> fromUtc(std::string_view utc);

    [[nodiscard]] static constexpr Epoch fromTdbSecondsPastJ2000(double seconds) {
        return Epoch{seconds};
    }

    [[nodiscard]] constexpr double tdbSecondsPastJ2000() const noexcept { return tdbSeconds_; }

    /// ISO calendar UTC, e.g. "2026-06-12T20:00:00.000".
    [[nodiscard]] ORRERY_API std::expected<std::string, SpiceError> toUtc(int decimals = 3) const;

    friend auto operator<=>(const Epoch&, const Epoch&) = default;

private:
    constexpr explicit Epoch(double seconds) : tdbSeconds_{seconds} {}

    double tdbSeconds_{0.0};
};

/// Epochs at the same clock time on consecutive civil days -- the Time Ribbon's
/// ghost sampling.
///
/// Each epoch is built by incrementing the calendar date and converting through
/// UTC, NOT by adding 86 400 seconds to the previous one. Those differ across a
/// leap second, and "same clock time tomorrow" is a civil question, so it is
/// answered in civil time.
///
/// `dayCount` may be negative to step backwards, giving the "yesterday" ghosts.
[[nodiscard]] ORRERY_API std::expected<std::vector<Epoch>, SpiceError>
dailySeries(std::string_view firstUtc, int dayCount);

/// Epochs at even intervals of elapsed time. Use this for sweeping hours, where
/// Earth's rotation dominates; use dailySeries for the day-to-day staircase.
[[nodiscard]] ORRERY_API std::vector<Epoch>
uniformSeries(Epoch first, double stepSeconds, int count);

}  // namespace orrery

#endif  // ORRERY_EPOCH_HPP
