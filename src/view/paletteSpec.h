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

#include <optional>
#include <vector>

#include "model/appearance.h"

/**
 * @brief A palette as it is written, in a `.palette` file or the built-in data: a name and up to two sets of colours,
 * one for each appearance. Each set maps a colour's name to its text, in the form PaletteColor reads.
 *
 * ```xml
 * <Palette name="Ocean">
 *   <Dark windowBackground="#0b1426" midi2Value="#4EDE91" />
 *   <Light windowBackground="#f8fafc" midi2Value="#047857" />
 * </Palette>
 * ```
 */
struct PaletteSpec
{
    /// The name of the built-in Default palette, which no file may take.
    static const inline juce::String defaultName { "Default" };
    /// The name of the built-in High Contrast palette, which no file may take.
    static const inline juce::String highContrastName { "High Contrast" };

    juce::String name;
    std::optional<juce::NamedValueSet> dark;
    std::optional<juce::NamedValueSet> light;

    /**
     * @brief Whose set shows in this appearance (light or dark): its own, or the other when the palette defines only
     * that one. A palette that defines only Dark is a dark palette in both appearances.
     */
    Appearance setShownIn (Appearance shown) const;

    /// The set shown in this appearance (light or dark), as setShownIn () picks it; nullptr when it defines neither.
    const juce::NamedValueSet* setFor (Appearance shown) const;

    /// Read a `<Palette>` element; fails if it isn't one or has no name.
    static std::optional<PaletteSpec> fromXml (const juce::XmlElement& xml);
    /// Read a `.palette` file; fails if it isn't XML, isn't a `<Palette>` or has no name.
    static std::optional<PaletteSpec> fromFile (const juce::File& file);

    std::unique_ptr<juce::XmlElement> toXml () const;

    /// The built-in Default palette, from the app's binary data.
    static const PaletteSpec& builtInDefault ();
    /// The built-in High Contrast palette, from the app's binary data: every text colour at least 7:1 on what it is
    /// drawn on.
    static const PaletteSpec& builtInHighContrast ();

    /// Every built-in palette, in the order the palette menu lists them: Default first.
    static const std::vector<const PaletteSpec*>& builtIns ();
    /// The built-in palette with this name; nullptr if no built-in palette has it.
    static const PaletteSpec* builtIn (const juce::String& name);
};
