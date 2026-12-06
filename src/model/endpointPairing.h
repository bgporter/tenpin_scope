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
 * @brief MIDI 1.0 devices show up as two endpoints with the same name, one that only receives from the device
 * (a source) and one that only sends to it (a destination). This pairs them by name so the device panel can show
 * one device.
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

    /// One direction only: either half of a MIDI 1.0 device.
    bool isHalf () const { return hasSource != hasDestination; }
};

struct Result
{
    enum class Kind
    {
        /// Not one of the two halves of a device (a MIDI 2.0 endpoint, or a half with no partner).
        single,
        /// One of a pair: the partner is the other half.
        paired,
        /// More than one half shares the name, so the pairs cannot be told apart.
        ambiguous
    };
    Kind kind { Kind::single };
    /// The other half's endpoint index when paired, otherwise -1.
    int partner { -1 };
};

/// How the endpoint with this index pairs with the others in the list.
Result pair (const std::vector<Summary>& endpoints, int endpointIndex);

} // namespace endpointPairing
