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

#include "paletteContrast.h"

namespace
{
/// One sRGB channel, 0 to 255, as linear light.
double linear (juce::uint8 channel)
{
    const double c = channel / 255.0;
    return c <= 0.03928 ? c / 12.92 : std::pow ((c + 0.055) / 1.055, 2.4);
}

/// WCAG 2 relative luminance: 0 for black, 1 for white.
double luminance (juce::Colour colour)
{
    return 0.2126 * linear (colour.getRed ()) + 0.7152 * linear (colour.getGreen ())
           + 0.0722 * linear (colour.getBlue ());
}
} // namespace

namespace paletteContrast
{
double ratio (juce::Colour a, juce::Colour b)
{
    const auto la = luminance (a);
    const auto lb = luminance (b);
    return (std::max (la, lb) + 0.05) / (std::min (la, lb) + 0.05);
}

// a palette colour, as shown
#define COLOUR_OF(name) [] (const Palette& p) { return juce::Colour (p.name.get ()); }

const std::vector<DrawnPair>& drawnPairs ()
{
    // clang-format off
    static const std::vector<DrawnPair> pairs {
        // the window, the event list's header and the filter status
        { "defaultText", "windowBackground", COLOUR_OF (defaultText), COLOUR_OF (windowBackground) },

        // event list rows: each kind's label and value, on a packet row and on a message row raised from it
#define ROW_KIND(kind)                                                                                              \
        { #kind "Label", "deepBackground", COLOUR_OF (kind##Label), COLOUR_OF (deepBackground) },                   \
        { #kind "Value", "deepBackground", COLOUR_OF (kind##Value), COLOUR_OF (deepBackground) },                   \
        { #kind "Label", "raised deepBackground", COLOUR_OF (kind##Label),                                          \
          [] (const Palette& p) { return raised (p.deepBackground.get ()); } },                                     \
        { #kind "Value", "raised deepBackground", COLOUR_OF (kind##Value),                                          \
          [] (const Palette& p) { return raised (p.deepBackground.get ()); } },
        ROW_KIND (midi2)
        ROW_KIND (midi1)
        ROW_KIND (utility)
        ROW_KIND (systemCommon)
        ROW_KIND (sysex7)
        ROW_KIND (sysex8)
        ROW_KIND (flexData)
        ROW_KIND (stream)
        ROW_KIND (midiCi)
        ROW_KIND (pe)
        ROW_KIND (undefined)
#undef ROW_KIND

        // the record and property viewers
        { "defaultText", "deepBackground", COLOUR_OF (defaultText), COLOUR_OF (deepBackground) },

        // the detail panel: titles, values, column heads, status lines, and the properties list with its selected row
#define ON_PANEL(text)                                                                                              \
        { #text, "surfaceMid", COLOUR_OF (text), COLOUR_OF (surfaceMid) },                                         \
        { #text, "selected surfaceMid", COLOUR_OF (text),                                                           \
          [] (const Palette& p) { return selectedRow (p.surfaceMid.get (), p.highlightedFill.get ()); } },
        ON_PANEL (defaultText)
        ON_PANEL (secondaryText)
        ON_PANEL (warningText)
        ON_PANEL (errorText)
#undef ON_PANEL

        // selected text, tooltips and the highlighted menu item; a text button that is on
        { "highlightedText", "highlightedFill", COLOUR_OF (highlightedText), COLOUR_OF (highlightedFill) },
        { "menuText", "highlightedFill", COLOUR_OF (menuText), COLOUR_OF (highlightedFill) },

        // widgets: combo boxes, buttons and the resId editor, with its placeholder; menus; the settings panel
        { "menuText", "widgetBackground", COLOUR_OF (menuText), COLOUR_OF (widgetBackground) },
        { "secondaryText", "widgetBackground", COLOUR_OF (secondaryText), COLOUR_OF (widgetBackground) },
        { "menuText", "menuBackground", COLOUR_OF (menuText), COLOUR_OF (menuBackground) },
        { "menuText", "defaultFill", COLOUR_OF (menuText), COLOUR_OF (defaultFill) },

        // sidebar endpoints, while live: one that has shown no traffic yet, then each direction
        { "defaultText", "surfaceHigh", COLOUR_OF (defaultText), COLOUR_OF (surfaceHigh) },
        { "endpointRxData", "endpointRxBackground", COLOUR_OF (endpointRxData), COLOUR_OF (endpointRxBackground) },
        { "endpointTxData", "endpointTxBackground", COLOUR_OF (endpointTxData), COLOUR_OF (endpointTxBackground) },
        { "endpointBidirData", "endpointBidirBackground", COLOUR_OF (endpointBidirData),
          COLOUR_OF (endpointBidirBackground) },
    };
    // clang-format on
    return pairs;
}

#undef COLOUR_OF

std::vector<Shortfall> shortfalls (const Palette& shown, double minimum)
{
    std::vector<Shortfall> found;
    for (const auto& pair : drawnPairs ())
    {
        // see-through text is read as it lands on its background; a see-through background is taken as solid
        const auto background = pair.backgroundIn (shown);
        const auto text       = background.overlaidWith (pair.textIn (shown));
        if (const auto r = ratio (text, background); r < minimum)
            found.push_back ({ pair, r });
    }
    return found;
}

juce::StringArray warningsFor (const PaletteSpec& spec)
{
    juce::StringArray warnings;
    const std::pair<Appearance, const char*> sets[] { { Appearance::light, "light" }, { Appearance::dark, "dark" } };
    for (const auto& [set, setName] : sets)
    {
        if (!(set == Appearance::light ? spec.light : spec.dark))
            continue;
        Palette shown;
        shown.show (spec, set);
        for (const auto& shortfall : shortfalls (shown, minimumRatio))
            warnings.add ("Palette '" + spec.name + "', " + setName + " set: " + shortfall.pair.text + " on "
                          + shortfall.pair.background + " is " + juce::String (shortfall.ratio, 2) + ":1, below "
                          + juce::String (minimumRatio, 1) + ":1");
    }
    return warnings;
}
} // namespace paletteContrast

#if RUN_UNIT_TESTS
#include "test/test_PaletteContrast.inl"
#endif
