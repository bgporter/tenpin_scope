// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "peDisplay.h"

namespace scope
{
namespace
{
juce::String hexDump (const std::vector<uint8_t>& bytes, size_t maxChars, bool& truncated)
{
    constexpr size_t perLine = 16;
    juce::String out;
    for (size_t i = 0; i < bytes.size (); i += perLine)
    {
        if (static_cast<size_t> (out.length ()) >= maxChars)
        {
            truncated = true;
            break;
        }
        juce::String hex, ascii;
        for (size_t j = i; j < std::min (bytes.size (), i + perLine); ++j)
        {
            hex += juce::String::formatted ("%02X ", bytes[j]);
            ascii += (bytes[j] >= 0x20 && bytes[j] < 0x7F) ? juce::String::charToString (static_cast<juce::juce_wchar> (bytes[j]))
                                                          : juce::String (".");
        }
        out += juce::String::formatted ("%08zX  ", i) + hex.paddedRight (' ', perLine * 3) + " " + ascii + "\n";
    }
    return out;
}
} // namespace

PeDataView peDataView (const PeMessage& message, size_t maxChars)
{
    auto decoded = message.decodedData ();
    auto view    = peDataView (std::move (decoded.bytes), message.mediaType (), maxChars);
    view.error   = decoded.error;
    return view;
}

PeDataView peDataView (std::vector<uint8_t> bytes, const juce::String& mediaType, size_t maxChars)
{
    PeDataView view;
    view.decodedSize = bytes.size ();
    if (bytes.empty ())
        return view;

    const bool isJson = mediaType.isEmpty () || mediaType == "application/json";
    if (mediaType.startsWithIgnoreCase ("text/") || isJson)
    {
        const auto raw = juce::String::fromUTF8 (reinterpret_cast<const char*> (bytes.data ()), static_cast<int> (bytes.size ()));
        view.text = raw;
        // a property too large to show is not worth parsing and printing whole
        if (isJson && bytes.size () <= maxChars)
        {
            juce::var parsed;
            if (juce::JSON::parse (raw, parsed).wasOk ())
                view.text = juce::JSON::toString (parsed, false);
        }
    }
    else
        view.text = hexDump (bytes, maxChars, view.truncated);

    if (static_cast<size_t> (view.text.length ()) > maxChars)
    {
        view.text      = view.text.substring (0, static_cast<int> (maxChars));
        view.truncated = true;
    }
    view.bytes = std::move (bytes);
    return view;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_PeDisplay.inl"
#endif
