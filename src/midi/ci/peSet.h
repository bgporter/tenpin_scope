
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

/// The header of a Set Property Data: the resource, "setPartial" for a partial Set, and the encoding unless ASCII.
juce::String peSetHeader (const juce::String& resource, bool partial, const juce::String& encodingName,
                          const juce::String& resId = {});

/// Why \c text is not exactly one JSON value, or empty if it is.
juce::String jsonError (const juce::String& text);

} // namespace scope
