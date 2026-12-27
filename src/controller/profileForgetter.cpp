// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "profileForgetter.h"

ProfileForgetter::ProfileForgetter (const MidiEndpointProperties& theProperties, Forget theForget)
: properties { theProperties }
, forget { std::move (theForget) }
{
    properties.isInputAlive.onPropertyChange ([this] (const juce::Identifier&)
                                              { forget (properties.endpointIndex.get ()); });
}

#if RUN_UNIT_TESTS
#include "test/test_ProfileForgetter.inl"
#endif
