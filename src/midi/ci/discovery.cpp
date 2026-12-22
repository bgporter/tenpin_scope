// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <JuceHeader.h>

#include "discovery.h"

namespace scope
{
int randomMuid ()
{
    // 1 to the first reserved MUID, exclusive
    return 1 + juce::Random::getSystemRandom ().nextInt (kFirstReservedMuid - 1);
}
} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_CiDiscovery.inl"
#endif
