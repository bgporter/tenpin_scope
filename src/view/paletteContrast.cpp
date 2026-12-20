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
        // the window, the event list's header and the record count
        { "defaultText", "windowBackground", COLOUR_OF (defaultText), COLOUR_OF (windowBackground) },

        // the header's "Paused" chip
        { "pausedText", "pausedBackground", COLOUR_OF (pausedText), COLOUR_OF (pausedBackground) },

        // the header's "Clear filters" link
        { "linkText", "windowBackground", COLOUR_OF (linkText), COLOUR_OF (windowBackground) },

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

        // the note on an incomplete message's row
        { "errorText", "deepBackground", COLOUR_OF (errorText), COLOUR_OF (deepBackground) },
        { "errorText", "raised deepBackground", COLOUR_OF (errorText),
          [] (const Palette& p) { return raised (p.deepBackground.get ()); } },

        // a spec problem's label and words, on either row
        { "warningLabel", "deepBackground", COLOUR_OF (warningLabel), COLOUR_OF (deepBackground) },
        { "warningLabel", "raised deepBackground", COLOUR_OF (warningLabel),
          [] (const Palette& p) { return raised (p.deepBackground.get ()); } },
        { "warningText", "deepBackground", COLOUR_OF (warningText), COLOUR_OF (deepBackground) },
        { "warningText", "raised deepBackground", COLOUR_OF (warningText),
          [] (const Palette& p) { return raised (p.deepBackground.get ()); } },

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
#undef ON_PANEL
        // not on the selected row, where the properties list writes an error in defaultText
        { "errorText", "surfaceMid", COLOUR_OF (errorText), COLOUR_OF (surfaceMid) },

        // a segmented control's segments that are not chosen
        { "secondaryText", "widgetBackground", COLOUR_OF (secondaryText), COLOUR_OF (widgetBackground) },

        // selected text, tooltips and the highlighted menu item; a text button that is on
        { "highlightedText", "highlightedFill", COLOUR_OF (highlightedText), COLOUR_OF (highlightedFill) },

        // widgets: combo boxes, buttons and the resId editor, with its placeholder; menus; the settings panel
        { "menuText", "widgetBackground", COLOUR_OF (menuText), COLOUR_OF (widgetBackground) },
        { "placeholderText", "widgetBackground", COLOUR_OF (placeholderText), COLOUR_OF (widgetBackground) },
        { "menuText", "menuBackground", COLOUR_OF (menuText), COLOUR_OF (menuBackground) },
        { "menuText", "defaultFill", COLOUR_OF (menuText), COLOUR_OF (defaultFill) },

        // sidebar endpoints, while live: one that has shown no traffic yet, then each protocol
        { "defaultText", "surfaceHigh", COLOUR_OF (defaultText), COLOUR_OF (surfaceHigh) },
        { "endpointMidi1Data", "endpointMidi1Background", COLOUR_OF (endpointMidi1Data),
          COLOUR_OF (endpointMidi1Background) },
        { "endpointMidi2Data", "endpointMidi2Background", COLOUR_OF (endpointMidi2Data),
          COLOUR_OF (endpointMidi2Background) },

        // sidebar endpoints, muted: the neutral face, with dimmed text and the letter on a button engaged by a solo
#define MUTED(data)                                                                                                    \
        { #data " muted", "surfaceHigh",                                                                               \
          [] (const Palette& p) { return mutedText (p.data.get (), p.surfaceHigh.get ()); },                            \
          COLOUR_OF (surfaceHigh) },                                                                                   \
        { #data, "engaged muted surfaceHigh", COLOUR_OF (data),                                                        \
          [] (const Palette& p) { return engagedFill (p.data.get (), p.surfaceHigh.get ()); } },
        MUTED (defaultText)
        MUTED (endpointMidi1Data)
        MUTED (endpointMidi2Data)
#undef MUTED
#define ENGAGED(data, background)                                                                                      \
        { #data, "engaged " #background, COLOUR_OF (data),                                                             \
          [] (const Palette& p) { return engagedFill (p.data.get (), p.background.get ()); } },
        ENGAGED (defaultText, surfaceHigh)
        ENGAGED (endpointMidi1Data, endpointMidi1Background)
        ENGAGED (endpointMidi2Data, endpointMidi2Background)
#undef ENGAGED

        // sidebar endpoints, disconnected: faded over the window's background
#define DISCONNECTED(text, background)                                                                                 \
        { #text " faded", "disconnected " #background,                                                                 \
          [] (const Palette& p)                                                                                        \
          {                                                                                                            \
              const auto shown = disconnected (p.background.get (), p.windowBackground.get ());                        \
              return disconnectedText (p.text.get (), shown);                                                          \
          },                                                                                                           \
          [] (const Palette& p) { return disconnected (p.background.get (), p.windowBackground.get ()); } },
        DISCONNECTED (defaultText, surfaceHigh)
        DISCONNECTED (endpointMidi1Data, endpointMidi1Background)
        DISCONNECTED (endpointMidi2Data, endpointMidi2Background)
#undef DISCONNECTED
    };
    // clang-format on
    return pairs;
}

const std::vector<FocusBackground>& focusBackgrounds ()
{
    // the outline is drawn just inside the focused control, so on its face or on what shows through it
    static const std::vector<FocusBackground> backgrounds {
        { "windowBackground", COLOUR_OF (windowBackground) },
        { "widgetBackground", COLOUR_OF (widgetBackground) },
        { "highlightedFill", COLOUR_OF (highlightedFill) },
        { "surfaceMid", COLOUR_OF (surfaceMid) },
        { "surfaceHigh", COLOUR_OF (surfaceHigh) },
        { "deepBackground", COLOUR_OF (deepBackground) },
        { "raised deepBackground", [] (const Palette& p) { return raised (p.deepBackground.get ()); } },
        { "endpointMidi1Background", COLOUR_OF (endpointMidi1Background) },
        { "endpointMidi2Background", COLOUR_OF (endpointMidi2Background) },
    };
    return backgrounds;
}

#undef COLOUR_OF

juce::Colour focusHairline (juce::Colour outline)
{
    return ratio (outline, juce::Colours::black) >= ratio (outline, juce::Colours::white) ? juce::Colours::black
                                                                                          : juce::Colours::white;
}

juce::StringArray focusShortfalls (const Palette& shown)
{
    const juce::Colour outline = shown.focusOutline.get ();
    const auto hairline        = focusHairline (outline);
    juce::StringArray found;
    for (const auto& background : focusBackgrounds ())
    {
        const auto colour = background.in (shown);
        if (std::max (ratio (outline, colour), ratio (hairline, colour)) < nonTextRatio)
            found.add (background.name);
    }
    return found;
}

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
} // namespace paletteContrast

#if RUN_UNIT_TESTS
#include "test/test_PaletteContrast.inl"
#endif
