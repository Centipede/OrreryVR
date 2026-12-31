// Orrery VR -- visualizer.
// Copyright (c) 2026 Rene Jensen. MIT licence; see /LICENSE.

#ifndef ORRERY_VISUALIZER_RIBBON_HPP
#define ORRERY_VISUALIZER_RIBBON_HPP

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

// Book-keeping for the Time Ribbon, deliberately free of both raylib and SPICE.
//
// The ribbon reaches into the past as well as the future, and orrery::dailySeries
// only walks one way from its start. So a two-sided ribbon is two calls that have
// to be laid end to end, and the present instant -- which both of them contain --
// has to be reconciled. None of that is drawing, all of it is easy to get subtly
// wrong, and so it lives here where the tests can reach it.

namespace orreryvis {

/// How far apart consecutive samples sit.
///
/// Both are whole numbers of **civil** days, which is the only spacing that keeps
/// a fixed clock time. A week is seven civil days, not 604 800 seconds.
enum class RibbonUnit {
    /// The Moon's staircase: it moves about 13 degrees between samples.
    Days,
    /// The Sun's knot: a day of Sun ghosts is a single dot, so the Sun is sampled
    /// weekly, and a year of weekly samples draws the analemma.
    Weeks,
};

[[nodiscard]] inline int daysPerSample(RibbonUnit unit) {
    return (unit == RibbonUnit::Weeks) ? 7 : 1;
}

[[nodiscard]] inline const char* unitSuffix(RibbonUnit unit) {
    return (unit == RibbonUnit::Weeks) ? "w" : "d";
}

/// Where one ribbon sample comes from, once the two halves are laid end to end.
struct RibbonSlot {
    /// Signed distance from now, in units. **Zero is the present instant**, and it
    /// sits in the middle of the ribbon rather than at its start.
    int offset{};
    /// True when the sample comes from the backward series rather than the forward
    /// one. The two are separate vectors; this says which to index.
    bool fromPast{};
    /// Index within that series. Both series start at the present instant, so this
    /// is the magnitude of the offset either way.
    std::size_t index{};
};

/// The whole ribbon, ascending from `-before` to `+after`.
///
/// Both halves contain the present, so one copy of it is dropped here: the ribbon
/// has exactly one slot at offset 0, taken from the forward series by convention.
///
/// Negative arguments are treated as zero rather than as an error. A ribbon with
/// no past is a legitimate thing to ask for -- it is what the Moon-only ribbon used
/// to be -- and the spinners cannot produce anything worse.
[[nodiscard]] inline std::vector<RibbonSlot> ribbonSlots(int before, int after) {
    const int pastCount = std::max(before, 0);
    const int futureCount = std::max(after, 0);

    std::vector<RibbonSlot> slots;
    slots.reserve(static_cast<std::size_t>(pastCount + futureCount + 1));

    for (int offset = -pastCount; offset < 0; ++offset) {
        slots.push_back(RibbonSlot{offset, true, static_cast<std::size_t>(-offset)});
    }
    for (int offset = 0; offset <= futureCount; ++offset) {
        slots.push_back(RibbonSlot{offset, false, static_cast<std::size_t>(offset)});
    }
    return slots;
}

/// How many samples one half of the ribbon must ask `dailySeries` for.
///
/// One more than the half-span, because `dailySeries` counts samples and its first
/// sample is the present instant itself.
[[nodiscard]] inline int halfSeriesCount(int halfSpan) {
    return std::max(halfSpan, 0) + 1;
}

/// Opacity for a ghost `offset` units from now, with `farthest` the ribbon's
/// half-span.
///
/// Dims in BOTH directions, which is the whole difference from the one-sided
/// ribbon: fading by index alone would leave the deep past at full strength and the
/// near future faint.
[[nodiscard]] inline double ghostOpacity(int offset, int farthest) {
    const int distance = (offset < 0) ? -offset : offset;
    const int span = std::max(farthest, 1);
    const double fraction = static_cast<double>(std::min(distance, span)) /
                            static_cast<double>(span);
    return 1.0 - 0.6 * fraction;  // never below 0.4: the far end must stay readable
}

/// True when this sample should carry a label.
///
/// A hundred dated labels is noise, and noise on an instrument is a defect. Thin
/// the middle to roughly `maxLabels`, but always keep both ends, so the span the
/// ribbon covers can still be read off the screen.
[[nodiscard]] inline bool shouldLabel(int offset, int before, int after, int maxLabels) {
    if (offset == 0) {
        return false;  // the real body is drawn there, with its own label
    }
    if (offset == -before || offset == after) {
        return true;
    }
    const int total = std::max(before, 0) + std::max(after, 0);
    const int wanted = std::max(maxLabels, 1);
    if (total <= wanted) {
        return true;
    }
    const int stride = (total + wanted - 1) / wanted;  // ceiling division
    return offset % stride == 0;
}

/// A ghost's offset, written the way a reader needs it: signed, with its unit.
///
/// The sign is the point. On a two-sided ribbon "3 d" is ambiguous and therefore
/// useless, and the date alone makes the reader do arithmetic to see which side of
/// now they are looking at.
[[nodiscard]] inline std::string formatOffset(int offset, RibbonUnit unit) {
    if (offset == 0) {
        return "now";
    }
    char text[24] = {};
    std::snprintf(text, sizeof(text), "%+d %s", offset, unitSuffix(unit));
    return std::string{text};
}

}  // namespace orreryvis

#endif  // ORRERY_VISUALIZER_RIBBON_HPP
