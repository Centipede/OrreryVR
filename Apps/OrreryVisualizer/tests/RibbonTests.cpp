// Orrery VR -- visualizer.
// Copyright (c) 2026 Rene Jensen. MIT licence; see /LICENSE.

// The Time Ribbon's book-keeping. Not geometry, but the same reason for being
// testable: a two-sided ribbon is two one-way series laid end to end, and every
// mistake available here -- a duplicated present, an off-by-one at the join, a
// fade that only dims one way -- produces a picture that looks like a ribbon.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <vector>

#include <visualizer/Ribbon.hpp>

using Catch::Approx;
using namespace orreryvis;

TEST_CASE("A two-sided ribbon runs from -before to +after exactly once", "[ribbon]") {
    const std::vector<RibbonSlot> slots = ribbonSlots(10, 10);
    REQUIRE(slots.size() == 21);  // 10 + 10 + the present

    // Ascending, contiguous, no gaps and -- the point -- no repeats. Both halves
    // contain the present instant, so a merge that forgets to drop one copy draws
    // two ghosts on the same spot and reports a sample the ribbon does not have.
    for (std::size_t index = 0; index < slots.size(); ++index) {
        REQUIRE(slots[index].offset == static_cast<int>(index) - 10);
    }

    const auto zeros = std::count_if(slots.begin(), slots.end(),
                                     [](const RibbonSlot& slot) { return slot.offset == 0; });
    REQUIRE(zeros == 1);
}

TEST_CASE("The present is in the middle of the ribbon, not at its start", "[ribbon]") {
    // This is the trap the one-sided ribbon left behind. It skipped index 0 because
    // that was the present instant, where the real body is already drawn. After the
    // merge, index 0 is the far PAST, and skipping it would silently drop a real
    // ghost while leaving a duplicate on top of the real body.
    const std::vector<RibbonSlot> slots = ribbonSlots(5, 5);

    REQUIRE(slots.front().offset == -5);
    REQUIRE(slots.back().offset == 5);
    REQUIRE(slots[5].offset == 0);
    REQUIRE_FALSE(slots.front().offset == 0);
}

TEST_CASE("Each slot indexes the half it came from", "[ribbon]") {
    const std::vector<RibbonSlot> slots = ribbonSlots(3, 2);
    REQUIRE(slots.size() == 6);

    // Both series start at the present and walk away from it, so the index into
    // either one is the magnitude of the offset.
    for (const RibbonSlot& slot : slots) {
        REQUIRE(slot.fromPast == (slot.offset < 0));
        REQUIRE(slot.index == static_cast<std::size_t>(std::abs(slot.offset)));
    }

    // The forward series owns the present by convention; the backward one's copy of
    // it is the discarded duplicate.
    const RibbonSlot& present = slots[3];
    REQUIRE(present.offset == 0);
    REQUIRE_FALSE(present.fromPast);
}

TEST_CASE("An asymmetric or one-sided ribbon is still well formed", "[ribbon]") {
    const std::vector<RibbonSlot> forwardOnly = ribbonSlots(0, 4);
    REQUIRE(forwardOnly.size() == 5);
    REQUIRE(forwardOnly.front().offset == 0);

    const std::vector<RibbonSlot> backwardOnly = ribbonSlots(4, 0);
    REQUIRE(backwardOnly.size() == 5);
    REQUIRE(backwardOnly.back().offset == 0);

    // A negative span is clamped rather than rejected: the present alone is a
    // degenerate but meaningful ribbon, and no spinner can produce worse.
    const std::vector<RibbonSlot> degenerate = ribbonSlots(-3, -3);
    REQUIRE(degenerate.size() == 1);
    REQUIRE(degenerate.front().offset == 0);
}

TEST_CASE("Each half asks for one sample more than its span", "[ribbon]") {
    // Because dailySeries counts samples and its first sample is the present.
    // Asking for the span alone loses the far end of the ribbon.
    REQUIRE(halfSeriesCount(10) == 11);
    REQUIRE(halfSeriesCount(0) == 1);
    REQUIRE(halfSeriesCount(-5) == 1);
}

TEST_CASE("Units are whole civil days, weeks included", "[ribbon]") {
    REQUIRE(daysPerSample(RibbonUnit::Days) == 1);
    REQUIRE(daysPerSample(RibbonUnit::Weeks) == 7);
}

TEST_CASE("Ghosts fade away from now in both directions", "[ribbon]") {
    // The one-sided ribbon faded by index, which after the merge would mean the
    // deepest past drawn at full strength and the present's neighbours faintest --
    // exactly backwards.
    REQUIRE(ghostOpacity(0, 10) == Approx(1.0));
    REQUIRE(ghostOpacity(3, 10) == Approx(ghostOpacity(-3, 10)));
    REQUIRE(ghostOpacity(10, 10) < ghostOpacity(3, 10));
    REQUIRE(ghostOpacity(-10, 10) < ghostOpacity(-3, 10));

    // Still legible at the far end, and never past the ends of the range.
    REQUIRE(ghostOpacity(10, 10) >= 0.4);
    REQUIRE(ghostOpacity(99, 10) >= 0.4);
    REQUIRE(ghostOpacity(0, 0) == Approx(1.0));  // no division by a zero span
}

TEST_CASE("Labels thin out but keep both ends", "[ribbon]") {
    // Twenty Moon ghosts: every one is a night somebody could go outside and check,
    // so every one is labelled.
    for (int offset = -10; offset <= 10; ++offset) {
        if (offset == 0) {
            continue;
        }
        INFO("moon ghost at offset " << offset);
        REQUIRE(shouldLabel(offset, 10, 10, 20));
    }

    // A year of weekly Sun samples is 104 ghosts, and labelling them all would bury
    // the analemma under its own dates.
    int labelled = 0;
    for (int offset = -52; offset <= 52; ++offset) {
        if (shouldLabel(offset, 52, 52, 20)) {
            ++labelled;
        }
    }
    REQUIRE(labelled > 8);
    REQUIRE(labelled < 30);

    // The ends always survive the thinning: they are what tells the reader how far
    // the ribbon reaches.
    REQUIRE(shouldLabel(-52, 52, 52, 20));
    REQUIRE(shouldLabel(52, 52, 52, 20));

    // The present is never labelled as a ghost -- the real body is drawn there.
    REQUIRE_FALSE(shouldLabel(0, 10, 10, 20));
}

TEST_CASE("An offset reads with its sign and its unit", "[ribbon]") {
    // "3 d" on a two-sided ribbon is ambiguous, and an ambiguous label on an
    // instrument is a defect -- the same objection as a bare "S" for south.
    REQUIRE(formatOffset(3, RibbonUnit::Days) == "+3 d");
    REQUIRE(formatOffset(-3, RibbonUnit::Days) == "-3 d");
    REQUIRE(formatOffset(7, RibbonUnit::Weeks) == "+7 w");
    REQUIRE(formatOffset(-52, RibbonUnit::Weeks) == "-52 w");
    REQUIRE(formatOffset(0, RibbonUnit::Days) == "now");
}
