// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <juce_core/juce_core.h>

/// Formats a packet word for test comparisons, so failures print as hex.
inline juce::String hexWord (uint32_t word)
{
    return "0x" + juce::String::toHexString ((juce::int64) word).paddedLeft ('0', 8).toUpperCase ();
}
