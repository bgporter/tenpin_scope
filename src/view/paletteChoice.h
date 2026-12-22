// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

/**
 * @brief Which palette shows, given the one chosen and what the operating system asks for. While the chosen palette
 * is Default and the system asks for more contrast, High Contrast shows in its place (the contrast override), until
 * the user turns that off by choosing a palette from the menu while it is showing.
 */
namespace paletteChoice
{
/// The palette to show, and whether it is there because of the contrast override.
struct Shown
{
    juce::String name;
    bool overridden { false };
};

/**
 * @param systemWantsMoreContrast the operating system's increased-contrast setting
 * @param savedName the palette chosen from the menu, as saved
 * @param contrastOverrideOff the user has turned the contrast override off (PersistentContext::contrastOverrideOff)
 */
Shown shownPalette (bool systemWantsMoreContrast, const juce::String& savedName, bool contrastOverrideOff);
} // namespace paletteChoice
