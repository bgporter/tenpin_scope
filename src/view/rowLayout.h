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

#include <optional>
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
/// Width of the divider between two columns, and of the ResizeHandle that drags it.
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

    // x offsets from the left edge of a row: each column's divider, and where the next column starts
    int timeDividerX () const { return time; }
    int endpointX () const { return timeDividerX () + dividerWidth; }
    int endpointDividerX () const { return endpointX () + endpoint; }
    int eventX () const { return endpointDividerX () + dividerWidth; }
    int eventDividerX () const { return eventX () + event; }
    int valuesOriginX () const { return eventDividerX () + dividerWidth; }
};

/// The padding around a value whose text is this high.
int padding (float naturalTextHeight);

/// The height of one line of a row whose text is this high.
int lineHeight (float naturalTextHeight);

/// One value's natural width, or lineBreak.
using ValueWidth = std::optional<int>;
inline constexpr ValueWidth lineBreak {};

/// The ValueWidth of a value this wide: a value with no width, having neither label nor text, is a line break.
inline ValueWidth widthOrBreak (int naturalWidth)
{
    return naturalWidth == 0 ? lineBreak : ValueWidth { naturalWidth };
}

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
 * @param valueWidths each value's natural width or line break, in order.
 * @param width the row's width.
 * @return one Placement per value, line breaks included.
 */
std::vector<Placement> place (const std::vector<ValueWidth>& valueWidths, int width, const Columns& columns, int padding);

/// How many lines a row's values take, as place () lays them out.
int lineCount (const std::vector<ValueWidth>& valueWidths, int width, const Columns& columns, int padding);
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
