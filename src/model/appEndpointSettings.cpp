// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "appEndpointSettings.h"

namespace appEndpoint
{
juce::String cutToBytes (const juce::String& text, int maxBytes)
{
    const auto utf8 = text.toStdString ();
    if (static_cast<int> (utf8.size ()) <= maxBytes)
        return text;
    auto end = static_cast<size_t> (std::max (maxBytes, 0));
    // back up past the continuation bytes (10xxxxxx) of a character the cut would split
    while (end > 0 && (static_cast<uint8_t> (utf8[end]) & 0xC0) == 0x80)
        --end;
    return juce::String::fromUTF8 (utf8.data (), static_cast<int> (end));
}

juce::String blockName (const juce::String& endpointName)
{
    return cutToBytes (endpointName, maxBlockNameBytes);
}
} // namespace appEndpoint

#if RUN_UNIT_TESTS
#include "test/test_AppEndpointSettings.inl"
#endif
