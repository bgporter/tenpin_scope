// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

/**
 * @brief Which of a palette's sets the app shows: Light, Dark, or Match System, which follows the operating system's
 * own setting as it changes.
 */
enum class Appearance
{
    matchSystem,
    light,
    dark
};

/// The name an appearance is written as, in the prefs file and the View menu.
inline juce::String getAppearanceName (Appearance appearance)
{
    switch (appearance)
    {
        case Appearance::light: return "Light";
        case Appearance::dark: return "Dark";
        case Appearance::matchSystem: break;
    }
    return "Match System";
}

/// The set that shows for this setting: light or dark, never matchSystem.
inline Appearance shownAppearance (Appearance setting, bool systemIsDark)
{
    if (setting == Appearance::matchSystem)
        return systemIsDark ? Appearance::dark : Appearance::light;
    return setting;
}

namespace juce
{
template <> struct VariantConverter<Appearance>
{
    static Appearance fromVar (const var& v)
    {
        const juce::String name = v.toString ();
        for (auto a : { Appearance::light, Appearance::dark })
            if (name == getAppearanceName (a))
                return a;
        return Appearance::matchSystem;
    }
    static var toVar (const Appearance& appearance) { return var (getAppearanceName (appearance)); }
};
} // namespace juce
