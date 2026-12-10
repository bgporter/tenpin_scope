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

#include <vector>

#include "palette.h"

/**
 * @brief How readable text is against what it is drawn on: the WCAG 2 contrast ratio between two colours.
 */
namespace paletteContrast
{
/// The least ratio WCAG 2 asks of ordinary text (level AA).
constexpr double minimumRatio { 4.5 };
/// The least ratio WCAG 2 asks of a control's outline, such as a focus outline, against what is next to it.
constexpr double nonTextRatio { 3.0 };
/// The ratio WCAG 2 asks of text at level AAA, which the High Contrast palette meets everywhere.
constexpr double enhancedRatio { 7.0 };

/// The WCAG 2 contrast ratio of two colours, from 1 (the same) to 21 (black and white), either way round.
/// Alpha is ignored: blend a see-through colour onto what is under it first.
double ratio (juce::Colour a, juce::Colour b);

/**
 * @brief One text colour the app draws on one background, both named as a palette names them. The one list of these
 * (drawnPairs ()) is what the High Contrast palette's tests read.
 */
struct DrawnPair
{
    /// The text colour's name, e.g. "midi2Label".
    juce::String text;
    /// The background's name: a palette colour's, or how one is made from them, e.g. "raised deepBackground".
    juce::String background;
    /// The text's colour in a palette as shown.
    juce::Colour (*textIn) (const Palette&);
    /// The background's colour in a palette as shown.
    juce::Colour (*backgroundIn) (const Palette&);
};

/**
 * @brief Every text colour the app draws, on each background it is drawn on. A view that draws text in a palette
 * colour on another belongs here.
 */
const std::vector<DrawnPair>& drawnPairs ();

/// A drawn pair whose text reads too poorly against its background.
struct Shortfall
{
    /// One of drawnPairs ().
    const DrawnPair& pair;
    double ratio;
};

/// The drawn pairs whose contrast in this palette, as shown, is below \p minimum, in drawnPairs ()'s order.
std::vector<Shortfall> shortfalls (const Palette& shown, double minimum);
/**
 * @brief The thin line drawn inside the focus outline, so that the two together stand out on any background: black
 * on a light outline, white on a dark one.
 */
juce::Colour focusHairline (juce::Colour outline);

/// A background a focus outline can be drawn on, named as a palette names it.
struct FocusBackground
{
    juce::String name;
    juce::Colour (*in) (const Palette&);
};

/// Every background the focus outline is drawn on: the window's, the widgets', the surfaces', a selected control's.
const std::vector<FocusBackground>& focusBackgrounds ();

/// The focus backgrounds on which neither the focus outline nor its hairline reaches nonTextRatio, in this palette.
juce::StringArray focusShortfalls (const Palette& shown);
} // namespace paletteContrast
