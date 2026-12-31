// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "stagingFolder.h"

StagingFolder::StagingFolder (const juce::File& destination)
: made { makeSystemFolder (destination) }
, staging { made == juce::File {} ? destination.getParentDirectory () : made }
{
}

StagingFolder::~StagingFolder ()
{
    if (made != juce::File {})
        made.deleteRecursively ();
}

// macOS has one, in stagingFolder_mac.mm
#if !JUCE_MAC
juce::File StagingFolder::makeSystemFolder (const juce::File&)
{
    return {};
}
#endif

#if RUN_UNIT_TESTS
#include "test/test_StagingFolder.inl"
#endif
