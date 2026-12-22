// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
