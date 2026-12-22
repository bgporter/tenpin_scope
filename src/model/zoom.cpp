// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "zoom.h"

#include <algorithm>

namespace zoom
{
int zoomedIn (int percent)
{
    const auto next = std::upper_bound (steps.begin (), steps.end (), percent);
    return next == steps.end () ? steps.back () : *next;
}

int zoomedOut (int percent)
{
    const auto atOrAbove = std::lower_bound (steps.begin (), steps.end (), percent);
    return atOrAbove == steps.begin () ? steps.front () : *std::prev (atOrAbove);
}

int nearestStep (int percent)
{
    const auto above = std::lower_bound (steps.begin (), steps.end (), percent);
    if (above == steps.begin ())
        return steps.front ();
    if (above == steps.end ())
        return steps.back ();
    const int below = *std::prev (above);
    return percent - below <= *above - percent ? below : *above;
}
} // namespace zoom

#if RUN_UNIT_TESTS
#include <JuceHeader.h>
#include "test/test_Zoom.inl"
#endif
