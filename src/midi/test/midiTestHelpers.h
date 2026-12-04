#pragma once

#include <juce_core/juce_core.h>

/// Formats a packet word for test comparisons, so failures print as hex.
inline juce::String hexWord (uint32_t word)
{
    return "0x" + juce::String::toHexString ((juce::int64) word).paddedLeft ('0', 8).toUpperCase ();
}
