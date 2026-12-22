// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <compare>
#include <regex>

#include <JuceHeader.h>

#include "logger.h"

/**
 * @class PaletteColor
 *
 * @brief a helpful way to represent colors as text. Intended to be used
 * to create human-editable palette files.
 *
 * Understands these encodings:
 *
 * - #RRGGBB (implied alpha = max)
 * - #RGB (implied alpha = max)
 * - #RRGGBBAA
 * - named colors (e.g. "red", "green", "blue", etc.)
 *
 * Invalid colors are returned as 0xFFFF00FF (invalidColor) which is a bright magenta.

 * Instantiate by passing in a string that represents the color, and access it as a juce::Colour
 * which will perform the conversion lazily.
 */

class PaletteColor
{
public:
    static const inline juce::Colour invalidColor { 0xFFFF00FF };
    PaletteColor (juce::StringRef theRepresentation = "")
    : representation (theRepresentation)
    {
    }

    operator juce::Colour () const
    {
        if (representation.startsWith ("#"))
        {
            // one of the RGB formats we support. Convert into a standard 8-byte
            // ARGB format, then pass to our internal parse function.
            const auto colorString = representation.substring (1);
            switch (colorString.length ())
            {
                case 3:
                {
                    // 3-digit hex; set alpha to max
                    const wchar_t chars[] = { 'f',
                                              'f',
                                              colorString[0],
                                              colorString[0],
                                              colorString[1],
                                              colorString[1],
                                              colorString[2],
                                              colorString[2] };
                    juce::String representationExpanded { chars, 8 };
                    return parseArgb (representationExpanded);
                }
                case 6:
                {
                    // 6-digit hex; set alpha to max
                    return parseArgb (juce::String { "FF" } + colorString);
                }
                case 8:
                {
                    // 8-digit hex; convert from RGBA to ARGB
                    const auto rgb   = colorString.substring (0, 6);
                    const auto alpha = colorString.substring (6);
                    return parseArgb (alpha + rgb);
                }
                default:
                {
                    WARN_ONCE_ (juce::String ("Invalid color: ") + representation);
                    return invalidColor;
                }
            }
        }
        else
        {
            return parseNamed (representation);
        }
    }

    juce::String toString () const { return representation; }

    auto operator<=> (const PaletteColor&) const = default;

private:
    static const inline std::regex hexRegex { "^[0-9a-fA-F]+$" };

    static bool isValidHex (juce::String hex) { return std::regex_match (hex.toStdString (), hexRegex); }

    static juce::Colour parseArgb (juce::String argb)
    {
        if (!isValidHex (argb))
        {
            WARN_ONCE_ (juce::String ("Invalid color: ") + argb);
            return invalidColor;
        }
        return juce::Colour { static_cast<juce::uint32> (argb.getHexValue32 ()) };
    }

    static juce::Colour parseNamed (juce::String name) { return juce::Colours::findColourForName (name, invalidColor); }

    juce::String representation;
};

namespace juce
{
template <> struct VariantConverter<PaletteColor>
{
    static PaletteColor fromVar (const juce::var& v) { return PaletteColor { v.toString () }; }
    static juce::var toVar (const PaletteColor& c) { return c.toString (); }
};
} // namespace juce
