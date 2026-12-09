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

#include "rowLayout.h"

#include "labeledText.h"
#include "model/runtimeContext.h"

namespace rowLayout
{

Columns Columns::from (RuntimeContext& runtimeContext)
{
    return { runtimeContext.col1Width.get (), runtimeContext.col2Width.get (), runtimeContext.col3Width.get () };
}

Columns Columns::fitted (int listWidth) const
{
    const int wanted    = endpoint + event;
    const int available = listWidth - time - 3 * dividerWidth - minDataWidth;
    if (available >= wanted)
        return *this;

    const int shared        = juce::jmax (available, 2 * minColumnWidth);
    const int drawnEndpoint = juce::jlimit (minColumnWidth, shared - minColumnWidth, shared * endpoint / wanted);
    return { time, drawnEndpoint, shared - drawnEndpoint };
}

Columns Columns::drawn (RuntimeContext& runtimeContext, int areaWidth, juce::LookAndFeel& lookAndFeel)
{
    return from (runtimeContext).fitted (listWidth (areaWidth, lookAndFeel));
}

int Columns::dragSlack (int listWidth) const
{
    return juce::jmax (0, listWidth - valuesOriginX () - minDataWidth);
}

int listWidth (int areaWidth, juce::LookAndFeel& lookAndFeel)
{
    return juce::jmax (0, areaWidth - lookAndFeel.getDefaultScrollbarWidth ());
}

int padding (float naturalTextHeight)
{
    return static_cast<int> (naturalTextHeight * paddingFraction);
}

int lineHeight (float naturalTextHeight)
{
    return static_cast<int> (std::ceil (naturalTextHeight * (1.0f + 2.0f * paddingFraction)));
}

int iconSize (float naturalTextHeight)
{
    return static_cast<int> (std::ceil (naturalTextHeight));
}

int iconReserve (float naturalTextHeight)
{
    return iconSize (naturalTextHeight) + padding (naturalTextHeight);
}

std::vector<Placement> place (const std::vector<ValueWidth>& valueWidths, int width, const Columns& columns, int padding,
                              int firstLineReserve)
{
    const bool wrap          = width >= minWrapWidth;
    const int availableWidth = width - columns.fitted (width).valuesOriginX ();
    std::vector<Placement> placements;
    placements.reserve (valueWidths.size ());
    int line = 0;
    int x    = 0;
    for (const auto& valueWidth : valueWidths)
    {
        const int spanned = valueWidth.value_or (0) + padding;
        const int lineWidth = line == 0 ? availableWidth - firstLineReserve : availableWidth;
        if (!valueWidth || (wrap && x > 0 && x + spanned > lineWidth))
        {
            ++line;
            x = 0;
        }
        placements.push_back ({ line, x });
        if (valueWidth)
            x += spanned;
    }
    return placements;
}

int lineCount (const std::vector<ValueWidth>& valueWidths, int width, const Columns& columns, int padding,
               int firstLineReserve)
{
    const auto placements = place (valueWidths, width, columns, padding, firstLineReserve);
    return placements.empty () ? 1 : placements.back ().line + 1;
}

} // namespace rowLayout

RowMeasure::RowMeasure (const juce::Font& theLabelFont, const juce::Font& theValueFont)
: labelFont { theLabelFont }
, valueFont { theValueFont }
{
}

int RowMeasure::height (const Row& row, int width, const rowLayout::Columns& columns) const
{
    using namespace rowLayout;
    // EventView's line height comes from its time value's text
    const auto layoutOf      = [this] (const juce::String& label, const juce::String& value)
    { return valueText::singleLineLayout (valueText::labeledText (label, {}, value, {}, {}, labelFont, valueFont)); };
    const auto naturalHeight = layoutOf ({}, row.time).getHeight ();

    // EventView shows a line break before every line but the first
    std::vector<ValueWidth> widths;
    for (size_t i = 0; i < row.lines.size (); ++i)
    {
        if (i > 0)
            widths.push_back (lineBreak);
        for (const auto& field : row.lines[i])
            widths.push_back (widthOrBreak (static_cast<int> (layoutOf (field.label, field.value).getWidth ())));
    }

    const int reserve = row.expandable ? iconReserve (naturalHeight) : 0;
    return lineCount (widths, width, columns, padding (naturalHeight), reserve) * lineHeight (naturalHeight);
}

#if RUN_UNIT_TESTS
#include "test/test_RowLayout.inl"
#endif
