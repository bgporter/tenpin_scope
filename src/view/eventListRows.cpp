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

#include "eventListRows.h"

#include <algorithm>

int EventListRows::bottom (int row) const
{
    return row + 1 < size () ? top (row + 1) : totalHeight;
}

int EventListRows::rowAt (int y) const
{
    const auto after = std::upper_bound (tops.begin (), tops.end (), y);
    return std::max (0, static_cast<int> (std::distance (tops.begin (), after)) - 1);
}

int EventListRows::lastRowShown (juce::Rectangle<int> shown) const
{
    if (tops.empty ())
        return -1;
    // the row at the bottom edge, then up from it until a row starts above the area
    const int edge = rowAt (shown.getBottom () - 1);
    for (int row = edge; row >= 0 && top (row) >= shown.getY (); --row)
        if (bottom (row) <= shown.getBottom ())
            return row;
    return edge;
}

SelectedRow::OnScreen EventListRows::rowsShown (juce::Rectangle<int> shown) const
{
    if (tops.empty ())
        return {};
    const int last = lastRowShown (shown);
    // the row at the top edge, or the one after it if it starts above the area
    int first = rowAt (shown.getY ());
    if (top (first) < shown.getY () && first < last)
        ++first;
    return { first, last };
}

bool EventListRows::atBottom (juce::Rectangle<int> shown) const
{
    return tops.empty () || (!shown.isEmpty () && shown.getBottom () > tops.back ());
}

EventListRows::Appended EventListRows::rowsAppended (int firstRow, const std::vector<int>& heights,
                                                     juce::Rectangle<int> shown)
{
    // decided once, before the rows are placed: a hold lasts, though the new rows are below the area
    visibleAreaChanged (shown);
    const bool atTheBottom = following != Following::scrolledAway;

    const auto wasSelected = selectedRow.record ();
    if (atTheBottom)
        selectedRow.rowsAppended (static_cast<size_t> (firstRow));
    append (heights);

    decide (atTheBottom);
    return { .scrollToBottom = following == Following::following,
             .selectionMoved = selectedRow.record () != wasSelected };
}

EventListRows::Following EventListRows::state () const
{
    if (following == Following::held && selectedRow.letsListFollow ())
        return Following::following;
    return following;
}

void EventListRows::visibleAreaChanged (juce::Rectangle<int> newArea)
{
    if (newArea.isEmpty () || (newArea.getY () == area.getY () && newArea.getBottom () == area.getBottom ()))
        return;
    area = newArea;
    decide (atBottom (area));
}

void EventListRows::decide (bool atTheBottom)
{
    if (!atTheBottom)
        following = Following::scrolledAway;
    else
        following = selectedRow.letsListFollow () ? Following::following : Following::held;
}

void EventListRows::rebuild (const std::vector<int>& heights)
{
    tops.clear ();
    totalHeight = 0;
    append (heights);
    // the rows moved under it: the area decides again, even if it is where it was
    area = {};
    if (tops.empty ())
        following = Following::following;
}

EventListRows::Plan EventListRows::plan (juce::Range<int> viewed, juce::Rectangle<int> shown) const
{
    // the rows from the top edge to the bottom edge, two more above, and the row past the bottom edge and one more
    const juce::Range<int> wanted = tops.empty ()
                                      ? juce::Range<int> {}
                                      : juce::Range<int> { std::max (rowAt (shown.getY ()) - margin, 0),
                                                           std::min (rowAt (shown.getBottom ()) + margin, size ()) };
    Plan plan;
    if (viewed.isEmpty () || wanted.isEmpty () || !viewed.intersects (wanted))
    {
        plan.dropBottom = viewed.getLength ();
        plan.addBottom  = wanted;
        return plan;
    }
    plan.dropTop    = std::max (0, wanted.getStart () - viewed.getStart ());
    plan.dropBottom = std::max (0, viewed.getEnd () - wanted.getEnd ());
    if (wanted.getStart () < viewed.getStart ())
        plan.addTop = { wanted.getStart (), viewed.getStart () };
    if (wanted.getEnd () > viewed.getEnd ())
        plan.addBottom = { viewed.getEnd (), wanted.getEnd () };
    return plan;
}

void EventListRows::append (const std::vector<int>& heights)
{
    tops.reserve (tops.size () + heights.size ());
    for (const int rowHeight : heights)
    {
        tops.push_back (totalHeight);
        totalHeight += rowHeight;
    }
}

#if RUN_UNIT_TESTS
#include "midi/ump/channelVoice2.h"
#include "test/test_EventListRows.inl"
#endif
