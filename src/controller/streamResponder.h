// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <vector>

#include <JuceHeader.h>

#include "midi/ci/discovery.h"
#include "midi/packet.h"

/// What the app's own endpoint says about itself in UMP Stream messages: the values it was published with.
struct StreamDescription
{
    /// The endpoint name, at most appEndpoint::maxNameBytes; the Function Block is named after it.
    juce::String name;
    scope::CiDeviceIdentity identity;
    juce::String productInstanceId;
};

/**
 * @brief The app's answers to the UMP Stream messages that reach its own endpoint (M2-104-UM §7.1): Endpoint
 * Discovery, Function Block Discovery and Stream Configuration Request, each answered per its filter bits from the
 * values the endpoint was published with. Its one Function Block, block 0, spans groups 1 to 16, sends and
 * receives, and speaks MIDI-CI 1.2; the endpoint speaks only the MIDI 2.0 protocol, without JR Timestamps, and
 * refuses a switch by restating that. It holds no state.
 */
class StreamResponder
{
public:
    explicit StreamResponder (StreamDescription self);

    /// The packets that answer this one, in order; none for anything it does not answer.
    std::vector<scope::Packet> answer (const scope::Packet& received) const;

    const StreamDescription& description () const { return self; }

private:
    StreamDescription self;
};
