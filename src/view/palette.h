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

#include "utility/paletteColor.h"
#include "utility/variantConverters.h"
#include "paletteSpec.h"
#include "model/statusLevel.h"

#ifdef COLOR_M
#undef COLOR_M
#endif

/**
 * @brief This class is going to define a bunch of PaletteColor
 *       members; this macro streamlines it.
 *
 * @param name The name of the property to define.
 */
// clang-format off
#define COLOR_M(name) \
    MAKE_VALUE_MEMBER_GET(PaletteColor, name, PaletteColor{}, checkReference)
// clang-format on

/**
 * @brief The colours the app is drawn in: one palette (a PaletteSpec) shown in one appearance, with the built-in
 * Default's colour for that appearance wherever the palette leaves one out. Plain app state, never saved: the prefs
 * file holds only the palette's name and the appearance.
 *
 * Uses the PaletteColor class to define colors as strings in any of these formats:
 * - #RGB (implied alpha = max)
 * - #RRGGBB (implied alpha = max)
 * - #RRGGBBAA
 * - named colors (e.g. "red", "green", "blue", etc.)
 *
 * Invalid colors are returned as 0xFFFF00FF (invalidColor) which is a bright magenta.
 *
 * This class also supports a single level of indirection, so that you can define
 * a color as a reference to another color by its name in the palette.
 *
 *
 */
class Palette : public cello::Object
{
    /**
     * @brief Validator function for color references. Checks if the color is valid,
     * and if not, look it up in the palette by name.
     *
     * @param value The color to validate.
     * @return The validated color, or the invalid color if the color is not valid.
     */
    cello::Value<PaletteColor>::ValidateGetFn checkReference = [this] (const PaletteColor& value)
    {
        if (static_cast<juce::Colour> (value) != PaletteColor::invalidColor)
            return value;

        return this->getattr (value.toString (), PaletteColor {});
    };

public:
    static const inline juce::Identifier type { "Palette" };

    /// The built-in Default palette's dark set.
    Palette ();

    /**
     * @brief Show one palette in one appearance (light or dark): every colour comes from the palette's set for it,
     * or from the built-in Default's set for it where the palette leaves the colour out. A palette that defines only
     * one set shows it, filled in from Default's set for the same appearance as it, in both.
     */
    void show (const PaletteSpec& spec, Appearance shown);

    /**
     * @brief How far a kind's label colour sits from its value colour toward deepBackground, when a palette gives
     * the value and leaves the label out.
     */
    static constexpr float labelBlend { 0.6f };

    /// Every kind of record the event list colours: each has a `<kind>Label` and a `<kind>Value` colour.
    static constexpr const char* rowKinds[] { "midi2",  "midi1",    "utility", "systemCommon", "sysex7",   "sysex8",
                                              "flexData", "stream", "midiCi",  "pe",           "undefined" };

    // Every colour a palette names. Their values come from the palette shown: see assets/palettes/Default.palette.

    // JUCE's ColourScheme, for its own widgets. `outline` is JUCE's widget outline only: lines the app draws itself
    // use `divider`.
    COLOR_M (windowBackground);
    COLOR_M (widgetBackground);
    COLOR_M (menuBackground);
    COLOR_M (outline);
    COLOR_M (defaultText);
    COLOR_M (secondaryText);
    COLOR_M (defaultFill);
    COLOR_M (highlightedText);
    COLOR_M (highlightedFill);
    COLOR_M (menuText);
    /// What a text field on widgetBackground shows while it is empty. A palette that leaves it out uses its
    /// secondaryText.
    COLOR_M (placeholderText);
    /// The thumb of every scrollbar. A palette that leaves it out uses its defaultFill.
    COLOR_M (scrollThumb);

    // surfaces, and every line the app draws itself (grid lines, rules, dividers, borders)
    COLOR_M (surfaceMid);
    COLOR_M (surfaceHigh);
    COLOR_M (divider);
    /// The event list's background, under every row; a message row is raised () from it.
    COLOR_M (deepBackground);

    /// The outline around whatever has the keyboard focus. A palette that leaves it out draws it in defaultText.
    COLOR_M (focusOutline);

    // status text: a device that did not answer, and one that answered with a failure
    COLOR_M (warningText);
    /// The quieter "spec problem" label beside an event row's warningText. A palette that leaves it out uses its
    /// warningText.
    COLOR_M (warningLabel);
    COLOR_M (errorText);

    // the header's recording state: the dot beside "Recording", and the "Paused" chip, whose background also edges
    // the header
    COLOR_M (recordingDot);
    COLOR_M (pausedBackground);
    COLOR_M (pausedText);

    /// A link on the window, and the dot on the filter button while a filter is narrowing the list.
    COLOR_M (linkText);

    // event list rows: one label and one value colour per kind of record. A label the shown palette leaves out,
    // where it gives the value, is the value blended labelBlend of the way toward deepBackground.
    COLOR_M (midi2Label);
    COLOR_M (midi2Value);
    COLOR_M (midi1Label);
    COLOR_M (midi1Value);
    COLOR_M (utilityLabel);
    COLOR_M (utilityValue);
    COLOR_M (systemCommonLabel);
    COLOR_M (systemCommonValue);
    COLOR_M (sysex7Label);
    COLOR_M (sysex7Value);
    COLOR_M (sysex8Label);
    COLOR_M (sysex8Value);
    COLOR_M (flexDataLabel);
    COLOR_M (flexDataValue);
    COLOR_M (streamLabel);
    COLOR_M (streamValue);
    COLOR_M (midiCiLabel);
    COLOR_M (midiCiValue);
    COLOR_M (peLabel);
    COLOR_M (peValue);
    COLOR_M (undefinedLabel);
    COLOR_M (undefinedValue);

    // sidebar endpoints: background and data colours for each protocol
    COLOR_M (endpointMidi1Background);
    COLOR_M (endpointMidi1Data);
    COLOR_M (endpointMidi2Background);
    COLOR_M (endpointMidi2Data);

    /// The colour of a status line at this level: \p otherwise when nothing is wrong.
    juce::Colour statusColour (StatusLevel level, juce::Colour otherwise) const;

private:
    /// Give each kind of record the \p written set gives a value colour and no label colour its derived label.
    void deriveLabels (const juce::NamedValueSet* written);
    /// A colour by name, following a reference to another colour in the palette.
    juce::Colour resolve (const juce::Identifier& name) const;
};

/**
 * @brief A background one step raised from this one, as a message row is from a packet row: lighter on a dark
 * background, darker by a like amount on a light one. Decided by the colour itself, not the appearance, so it holds
 * for a palette whose one dark set shows in Light too.
 */
inline juce::Colour raised (juce::Colour background)
{
    constexpr float step = 0.1f;
    return background.getPerceivedBrightness () > 0.5f ? background.darker (step) : background.brighter (step);
}

/// A list row's background while it is selected: \p highlight laid see-through over the list's own \p background.
inline juce::Colour selectedRow (juce::Colour background, juce::Colour highlight)
{
    return background.overlaidWith (highlight.withAlpha (0.35f));
}

/// How much of a disconnected endpoint's row shows: its background over the window's, then its text over that. Its
/// status line says Disconnected in words; the fade is a second cue, and its text still reaches 4.5:1.
constexpr float disconnectedBackgroundAlpha { 0.4f };
constexpr float disconnectedTextAlpha { 0.8f };

/// A disconnected endpoint row's background, as it shows over the window's.
inline juce::Colour disconnected (juce::Colour background, juce::Colour window)
{
    return window.overlaidWith (background.withAlpha (disconnectedBackgroundAlpha));
}

/// A disconnected endpoint row's text, as it shows over its row's \p shownBackground.
inline juce::Colour disconnectedText (juce::Colour text, juce::Colour shownBackground)
{
    return shownBackground.overlaidWith (text.withAlpha (disconnectedTextAlpha));
}

/// How much of a muted endpoint row's text shows over its background; its buttons are not dimmed.
constexpr float mutedTextAlpha { 0.8f };
/// How much of the data colour fills a button that is on because of something else (muted by solo, all paused).
constexpr float engagedFillAlpha { 0.15f };

/// A muted endpoint row's text, as it shows over its row's \p background.
inline juce::Colour mutedText (juce::Colour text, juce::Colour background)
{
    return background.overlaidWith (text.withAlpha (mutedTextAlpha));
}

/// The face of a button that is on because of something else, over its row's \p background.
inline juce::Colour engagedFill (juce::Colour data, juce::Colour background)
{
    return background.overlaidWith (data.withAlpha (engagedFillAlpha));
}

inline juce::Image renderSvgWithColor (const void* data, int dataSize,
                                        juce::Colour originalColor, juce::Colour newColor, int size)
{
    auto drawable = juce::Drawable::createFromImageData (data, dataSize);
    drawable->replaceColour (originalColor, newColor);
    juce::Image img (juce::Image::ARGB, size, size, true);
    juce::Graphics g (img);
    drawable->drawWithin (g, img.getBounds ().toFloat (),
                          juce::RectanglePlacement::centred, 1.0f);
    return img;
}
