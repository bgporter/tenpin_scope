/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */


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
