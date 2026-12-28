// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#ifndef ORRERY_TESTS_TESTKERNELS_HPP
#define ORRERY_TESTS_TESTKERNELS_HPP

#include <catch2/catch_test_macros.hpp>

#include <orrery/Kernels.hpp>
#include <orrery/Observer.hpp>

namespace orrery::testing {

/// Loads kernels once for the whole run. Fails loudly rather than letting every
/// test fail obscurely when the fetch script has not been run.
inline void requireKernels() {
    static const bool loaded = [] {
        const auto result = loadKernels(defaultKernelDirectory());
        if (!result) {
            FAIL("Could not load kernels: " << result.error().describe());
        }
        return true;
    }();
    (void)loaded;
}

/// Copenhagen, near enough. Used throughout because the latitude is far from both
/// the equator and the pole, so a sign error in either shows up.
inline constexpr SurfaceLocation kCopenhagen{
    .latitudeDegrees = 55.6761,
    .longitudeDegrees = 12.5683,
    .altitudeMetres = 0.0,
};

}  // namespace orrery::testing

#endif  // ORRERY_TESTS_TESTKERNELS_HPP
