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

#include <vector>

#include <JuceHeader.h>

#include "row.h"

class RuntimeContext;

/**
 * @brief How a row is laid out: the arithmetic EventView uses to place a row's values, and that RowMeasure
 * uses to tell a row's height without building an EventView.
 */
namespace rowLayout
{
/// Width of each inter-column ResizeHandle, matching DataViewHeader::kDividerWidth.
inline constexpr int dividerWidth = 5;
/// Below this width values stop wrapping; only a row's own line breaks start new lines.
inline constexpr int minWrapWidth = 500;
/// Fraction of the natural text height added as padding on each side (top, bottom, left, right).
inline constexpr float paddingFraction = 0.25f;

/// The widths of the Time, Endpoint and Event columns; the values start after them.
struct Columns
{
    int time { 90 };
    int endpoint { 140 };
    int event { 160 };

    static Columns from (RuntimeContext& runtimeContext);

    int valuesOriginX () const { return time + dividerWidth + endpoint + dividerWidth + event + dividerWidth; }
};

/// The padding around a value whose text is this high.
int padding (float naturalTextHeight);

/// The height of one line of a row whose text is this high.
int lineHeight (float naturalTextHeight);

/// Where one value goes: its line, and its x offset from the start of the values.
struct Placement
{
    int line;
    int x;
};

/**
 * @brief Places a row's values: each starts a new line after a line break, or when the row is at least
 * minWrapWidth wide and the value would overflow it.
 *
 * @param valueWidths each value's natural width, in order; 0 is a line break.
 * @param width the row's width.
 * @return one Placement per value, line breaks included.
 */
std::vector<Placement> place (const std::vector<int>& valueWidths, int width, const Columns& columns, int padding);

/// How many lines a row's values take, as place () lays them out.
int lineCount (const std::vector<int>& valueWidths, int width, const Columns& columns, int padding);

/// The text of one labelled value: "label: value", label and value in their own fonts and colours.
juce::AttributedString labeledText (const juce::String& label, juce::Colour labelColour, const juce::String& value,
                                    juce::Colour valueColour, const juce::Font& labelFont,
                                    const juce::Font& valueFont);

/// Lays out labelled text on one unbroken line.
juce::TextLayout singleLineLayout (const juce::AttributedString& text);
} // namespace rowLayout

/**
 * @brief Tells how tall a Row is at a width, without building an EventView: the same height EventView takes
 * when it shows that Row.
 */
class RowMeasure
{
public:
    RowMeasure (const juce::Font& labelFont, const juce::Font& valueFont);

    int height (const Row& row, int width, const rowLayout::Columns& columns) const;

private:
    juce::Font labelFont;
    juce::Font valueFont;
};
