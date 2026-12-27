// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

/**
 * @brief Whether this computer can do MIDI 2.0. On Windows that takes Windows MIDI Services: without it JUCE falls
 * back, saying nothing, to an API that shows every device as MIDI 1.0. Other platforms always can.
 */
namespace midiSupport
{
enum class Problem
{
    none,
    /// Before Windows 11 25H2, which is the first that Microsoft supports the API on.
    windowsTooOld,
    /// No Windows.Devices.Midi2.dll: neither the app's own nor, from 2027, the one in Windows.
    apiMissing,
    /// Windows is set to use its older MIDI system.
    legacyMode,
    /// The service is turned off, would not start, or has not reached this PC yet.
    serviceUnavailable
};

/// What was found out about Windows.
struct Facts
{
    int windowsBuild { 0 };
    /// Whether JUCE is using Windows MIDI Services.
    bool inUse { false };
    bool apiPresent { false };
    bool legacyMode { false };
};

/// The first thing that stands in the way, given these facts.
Problem problemIn (const Facts& facts);

/// What stands in the way on this computer. Message thread; this opens JUCE's MIDI system.
Problem check ();

/// What is wrong and what the user can do about it, for a dialog. Empty for no problem.
juce::String messageFor (Problem problem);

/// Words in a problem's message that lead to a web page.
struct Link
{
    juce::String text;
    juce::String address;
};

/// The link in the problem's message. Empty for a message without one.
Link linkFor (Problem problem);
} // namespace midiSupport
