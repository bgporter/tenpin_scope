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
