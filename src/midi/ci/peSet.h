// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include <vector>

#include "peMessage.h"

namespace scope
{

/// The property data of a Set, made from the text the user typed.
struct PeSetBody
{
    /// The data to send, before its encoding (PeMessage::make does that); empty if \c error is not.
    std::vector<uint8_t> bytes;
    /// Why the text cannot be sent (it is not JSON), or empty.
    juce::String error;
};

/**
 * @brief The data for a Set Property Data from the text the user typed. The text goes out as typed, spacing and
 * all, so a device can be tried with exactly the bytes wanted; it must be one JSON value (RFC 8259) and nothing
 * else. Under ASCII each character past 7 bits is written as a \\u escape (a surrogate pair past U+FFFF), which
 * keeps the data 7-bit and the JSON meaning the same; under Mcoded7 and zlib+Mcoded7 it is the UTF-8 as typed.
 */
PeSetBody peSetBody (const juce::String& text, PeEncoding encoding);


/// Why \c text is not exactly one JSON value, or empty if it is.
juce::String jsonError (const juce::String& text);

} // namespace scope
