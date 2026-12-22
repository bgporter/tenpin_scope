// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
