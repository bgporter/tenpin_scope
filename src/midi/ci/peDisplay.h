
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

#include "peMessage.h"

namespace scope
{

/// The most characters of a property's data the app keeps to show, however large the property is.
constexpr size_t kPeViewMaxChars = 256 * 1024;

/// What to show of a PE message's property data.
struct PeDataView
{
    /// JSON pretty-printed; other text as it is; other media types as a hex dump.
    juce::String text;
    /// Why the data could not be decoded (Mcoded7/zlib), or empty.
    juce::String error;
    /// The size of the data after decoding, in bytes.
    size_t decodedSize { 0 };
    /// True when \c text stops short of the whole data.
    bool truncated { false };
    /// The whole data, decoded: what \c text shows (some of).
    std::vector<uint8_t> bytes;
};

/**
 * @brief The property data of a PE message decoded (Mcoded7, zlib) and laid out for reading.
 *
 * JSON that parses is pretty-printed; JSON that does not is shown as the text it is. Other text media types show
 * as text and the rest as a hex dump. Nothing past \c maxChars characters is kept.
 */
PeDataView peDataView (const PeMessage& message, size_t maxChars = kPeViewMaxChars);
/// The same for data already decoded, of this media type (empty means JSON, as in a PE header).
PeDataView peDataView (std::vector<uint8_t> bytes, const juce::String& mediaType, size_t maxChars = kPeViewMaxChars);

} // namespace scope
