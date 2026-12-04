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

#include "model/runtimeContext.h"

namespace rowLayout
{

Columns Columns::from (RuntimeContext& runtimeContext)
{
    return { runtimeContext.col1Width.get (), runtimeContext.col2Width.get (), runtimeContext.col3Width.get () };
}

int padding (float naturalTextHeight)
{
    return static_cast<int> (naturalTextHeight * paddingFraction);
}

int lineHeight (float naturalTextHeight)
{
    return static_cast<int> (std::ceil (naturalTextHeight * (1.0f + 2.0f * paddingFraction)));
}

std::vector<Placement> place (const std::vector<int>& valueWidths, int width, const Columns& columns, int padding)
{
    const bool wrap          = width >= minWrapWidth;
    const int availableWidth = width - columns.valuesOriginX ();
    std::vector<Placement> placements;
    placements.reserve (valueWidths.size ());
    int line = 0;
    int x    = 0;
    for (const int valueWidth : valueWidths)
    {
        const bool isLineBreak = valueWidth == 0;
        const int spanned      = valueWidth + padding;
        if (isLineBreak || (wrap && x > 0 && x + spanned > availableWidth))
        {
            ++line;
            x = 0;
        }
        placements.push_back ({ line, x });
        if (!isLineBreak)
            x += spanned;
    }
    return placements;
}

int lineCount (const std::vector<int>& valueWidths, int width, const Columns& columns, int padding)
{
    const auto placements = place (valueWidths, width, columns, padding);
    return placements.empty () ? 1 : placements.back ().line + 1;
}

namespace
{
/// The colon between a label and its value is always this grey, whatever the label's colour.
const juce::Colour colonColour { 0xFF555555 };
} // namespace

juce::AttributedString labeledText (const juce::String& label, juce::Colour labelColour, const juce::String& value,
                                    juce::Colour valueColour, const juce::Font& labelFont, const juce::Font& valueFont)
{
    juce::AttributedString text;
    if (label.isNotEmpty ())
    {
        text.append (label, labelFont, labelColour);
        // a label alone gets no colon
        if (value.isNotEmpty ())
            text.append (": ", labelFont, colonColour);
    }
    if (value.isNotEmpty ())
        text.append (value, valueFont, valueColour);
    return text;
}

juce::TextLayout singleLineLayout (const juce::AttributedString& text)
{
    constexpr float veryLargeWidth = 10000.0f;
    juce::TextLayout layout;
    layout.createLayout (text, veryLargeWidth);
    return layout;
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
    const auto naturalHeight = singleLineLayout (labeledText ({}, {}, row.time, {}, labelFont, valueFont)).getHeight ();

    // EventView shows a line break before every line but the first
    std::vector<int> widths;
    for (size_t i = 0; i < row.lines.size (); ++i)
    {
        if (i > 0)
            widths.push_back (0);
        for (const auto& field : row.lines[i])
            widths.push_back (
                static_cast<int> (singleLineLayout (labeledText (field.label, {}, field.value, {}, labelFont, valueFont)).getWidth ()));
    }

    return lineCount (widths, width, columns, padding (naturalHeight)) * lineHeight (naturalHeight);
}

#if RUN_UNIT_TESTS
#include "test/test_RowLayout.inl"
#endif
