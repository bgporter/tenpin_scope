// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <functional>

#include "model/midiEndpointProperties.h"

/**
 * @brief Forgets an endpoint's profile state when it disconnects, and again when it reconnects: whatever its device
 * had enabled may not be any more. One per endpoint; message thread only.
 *
 * It watches the endpoint's alive flags, not the endpoint list: a list change that leaves this endpoint as it was
 * forgets nothing.
 */
class ProfileForgetter
{
public:
    /// Forgets everything an endpoint's device reported.
    using Forget = std::function<void (int endpointIndex)>;

    ProfileForgetter (const MidiEndpointProperties& properties, Forget forget);

private:
    void aliveChanged ();

    /// Its own wrapper, so its handlers do not replace anyone else's.
    MidiEndpointProperties properties;
    Forget forget;
    bool wasAlive;

    JUCE_DECLARE_NON_COPYABLE (ProfileForgetter)
};
