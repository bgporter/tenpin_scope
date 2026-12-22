// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "profileForgetter.h"

ProfileForgetter::ProfileForgetter (const MidiEndpointProperties& theProperties, Forget theForget)
: properties { theProperties }
, forget { std::move (theForget) }
, wasAlive { properties.isAlive.get () }
{
    // isAlive is computed, so it is the two sides it is made of that change
    const auto changed = [this] (const juce::Identifier&) { aliveChanged (); };
    properties.isInputAlive.onPropertyChange (changed);
    properties.isOutputAlive.onPropertyChange (changed);
}

void ProfileForgetter::aliveChanged ()
{
    const bool alive = properties.isAlive.get ();
    if (alive == wasAlive)
        return;
    wasAlive = alive;
    forget (properties.endpointIndex.get ());
}

#if RUN_UNIT_TESTS
#include "test/test_ProfileForgetter.inl"
#endif
