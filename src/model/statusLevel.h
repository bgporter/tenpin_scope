// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

/// How much a status line says something went wrong, which decides its colour. Declared least to most, so the
/// greater of two levels is the worse.
enum class StatusLevel
{
    /// Nothing wrong: an ordinary status.
    none,
    /// The device did not answer: drawn in the palette's warningText.
    warning,
    /// The device answered with a failure, or was asked for something PE does not allow: drawn in errorText.
    error
};

/// One status line: what it says, and how much it says went wrong. Worded and levelled in one place, so the two agree.
struct StatusLine
{
    juce::String text;
    StatusLevel level { StatusLevel::none };
    bool operator== (const StatusLine&) const = default;
};

/// One thing about a device that can go wrong, as its status line says it now (see DeviceInfo::statuses).
struct StatusItem
{
    /// Which status this is, the same from one look to the next: "block 0/properties".
    juce::String key;
    StatusLevel level { StatusLevel::none };
    /// What it says: "Property Exchange, no reply".
    juce::String text;
};
