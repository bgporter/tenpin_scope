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

#include "columnSet.h"

#include "rowLayout.h"

ColumnSet::ColumnSet (std::vector<Spec> theSpecs)
: specs { std::move (theSpecs) }
{
    for (const auto& s : specs)
        widths.push_back (juce::jlimit (s.minWidth, kMaxWidth, s.width));
}

int ColumnSet::clamped (size_t column, int width) const
{
    return juce::jlimit (specs[column].minWidth, kMaxWidth, width);
}

void ColumnSet::setWidth (size_t column, int width)
{
    if (column >= size ())
        return;
    width = clamped (column, width);
    if (width == widths[column])
        return;
    widths[column] = width;
    sendSynchronousChangeMessage ();
}

int ColumnSet::xOf (size_t column) const
{
    int x = 0;
    for (size_t i = 0; i < column && i < size (); ++i)
        x += widths[i] + rowLayout::dividerWidth;
    return x;
}

int ColumnSet::widthIn (size_t column, int tableWidth) const
{
    if (column + 1 < size ())
        return widths[column];
    return juce::jmax (specs[column].minWidth, tableWidth - xOf (column));
}

int ColumnSet::minTotalWidth () const
{
    return size () == 0 ? 0 : xOf (size () - 1) + specs.back ().minWidth;
}

juce::String ColumnSet::toString () const
{
    juce::StringArray parts;
    for (const auto w : widths)
        parts.add (juce::String (w));
    return parts.joinIntoString (",");
}

void ColumnSet::restore (const juce::String& text)
{
    const auto parts = juce::StringArray::fromTokens (text, ",", {});
    bool changed     = false;
    for (size_t i = 0; i < size () && static_cast<int> (i) < parts.size (); ++i)
    {
        const auto part = parts[static_cast<int> (i)].trim ();
        if (!part.containsOnly ("0123456789") || part.isEmpty ())
            continue;
        const int width = clamped (i, part.getIntValue ());
        changed         = changed || width != widths[i];
        widths[i]       = width;
    }
    if (changed)
        sendSynchronousChangeMessage ();
}

#if RUN_UNIT_TESTS
#include "test/test_ColumnSet.inl"
#endif
