// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "settling.h"

Settling::Settling (double now)
: lastChange { now }
{
}

void Settling::changed (double now)
{
    lastChange = now;
    pending    = true;
}

bool Settling::takeSettled (double now)
{
    if (!pending || now - lastChange < kQuietPeriod)
        return false;
    pending = false;
    return true;
}

#if RUN_UNIT_TESTS
#include <JuceHeader.h>
#include "test/test_Settling.inl"
#endif
