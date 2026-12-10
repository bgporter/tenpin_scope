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

/**
 * @brief What sort of device (see the glossary) an endpoint is part of.
 */
enum class DeviceKind
{
    /// A UMP Endpoint: one endpoint that both sends and receives, and is a device on its own.
    ump,
    /// One port of a MIDI 1.0 In/Out Pair: the device is the two ports together.
    midi1Paired,
    /// A MIDI 1.0 port that shares its name with more than one other port, so the pairs cannot be told apart. It is
    /// a device of its own, which can't be asked.
    midi1Ambiguous,
    /// A MIDI 1.0 port with no partner: a device of its own, which can't be asked.
    midi1Unpaired
};

/**
 * @brief MIDI 1.0 devices show up as two endpoints with the same name, one that only receives from the device
 * (a source) and one that only sends to it (a destination). This pairs them by name, so the two can be one device.
 * Only MidiController calls it; everything else reads what it stored (see deviceFor).
 */
namespace endpointPairing
{

/// What the pairing needs to know about one endpoint.
struct Summary
{
    int endpointIndex { -1 };
    juce::String name;
    bool hasSource { false };
    bool hasDestination { false };

    /// One direction only: a MIDI 1.0 port.
    bool isHalf () const { return hasSource != hasDestination; }
};

struct Result
{
    DeviceKind kind { DeviceKind::ump };
    /// The other port's endpoint index when paired, otherwise -1.
    int partner { -1 };
};

/// How the endpoint with this index pairs with the others in the list. An unknown index is UMP.
Result pair (const std::vector<Summary>& endpoints, int endpointIndex);

} // namespace endpointPairing
