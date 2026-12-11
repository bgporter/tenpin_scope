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

#include "selectedRow.h"

/**
 * @brief The event list's rows as places on the list, and whether the list is following new rows (see "Following"
 * in GLOSSARY.md), without a Component: EventListView sizes itself, scrolls and keeps EventViews as this says.
 *
 * Rows are known by their row of the filtered view and placed one under the other from y = 0. An area is the part
 * of the list in view, in the list's coordinates: the viewport's view area.
 */
class EventListRows
{
public:
    /// Whether the list follows new rows (see "Following" in GLOSSARY.md).
    enum class Following
    {
        /// At the bottom, and the selection lets the list follow: new rows scroll into view.
        following,
        /// At the bottom when rows came, but a selected row other than the last keeps the list where it is, until
        /// the selection goes or reaches the last row, or the list is scrolled.
        held,
        /// Scrolled up: new rows are added below, and nothing scrolls.
        scrolledAway
    };

    /// What the list must do after rows were appended.
    struct Appended
    {
        /// Scroll to the bottom, to show the new rows.
        bool scrollToBottom { false };
        /// The selection moved on with the new rows: draw it, and tell assistive technology.
        bool selectionMoved { false };
    };

    /**
     * @brief Which rows to give EventViews: the rows in an area, and a margin of rows above and below it. The rows
     * that have views now are dropped at the top and the bottom, then views are added at each end.
     */
    struct Plan
    {
        /// How many views to drop from the top, then the bottom, of those there are now.
        int dropTop { 0 };
        int dropBottom { 0 };
        /// The rows to add views for above what is left, added last row first; empty for none.
        juce::Range<int> addTop;
        /// The rows to add views for below what is left, first row first; empty for none.
        juce::Range<int> addBottom;

        bool isEmpty () const
        {
            return dropTop == 0 && dropBottom == 0 && addTop.isEmpty () && addBottom.isEmpty ();
        }
    };

    /// How many rows above an area are given views as well, so a small scroll shows rows at once; below it, the row
    /// past its bottom edge and this many less one.
    static constexpr int margin { 2 };

    explicit EventListRows (SelectedRow& theSelectedRow)
    : selectedRow { theSelectedRow }
    {
    }

    /// The number of rows placed.
    int size () const { return static_cast<int> (tops.size ()); }
    /// How tall all the rows are together.
    int contentHeight () const { return totalHeight; }
    /// Where a row starts.
    int top (int row) const { return tops[static_cast<size_t> (row)]; }
    /// Where a row ends: where the next starts, or the content's height for the last.
    int bottom (int row) const;
    /// The row at this y: the last one starting at or above it (the first, above the first row); 0 with no rows.
    int rowAt (int y) const;

    /**
     * @brief The last row wholly inside an area. If no row is wholly inside (one is taller than the area), the row
     * at its bottom edge; -1 when there are no rows.
     */
    int lastRowShown (juce::Rectangle<int> area) const;
    /// The rows wholly inside an area, for the keys that move the selection.
    SelectedRow::OnScreen rowsShown (juce::Rectangle<int> area) const;

    /// True if an area shows the bottom of the list: it is not empty and its bottom is below the last row's top. An
    /// empty list is at the bottom whatever the area.
    bool atBottom (juce::Rectangle<int> area) const;

    /// Whether the list follows new rows. A held list follows as soon as the selection lets it.
    Following state () const;
    /// True if new rows scroll into view.
    bool isFollowing () const { return state () == Following::following; }

    /**
     * @brief Rows from \c firstRow on were added to the filtered view, as tall as \c heights, while \c area was in
     * view. A list following or held moves a selection on the last row on to the newest (SelectedRow::rowsAppended);
     * then it follows if the selection lets it, and is held if not. A list scrolled away stays where it is, and so
     * does its selection.
     */
    Appended rowsAppended (int firstRow, const std::vector<int>& heights, juce::Rectangle<int> area);

    /**
     * @brief The area in view is now \c area. An area that starts or ends somewhere new decides again: at the
     * bottom it follows, or is held if the selection doesn't let it follow; anywhere else it is scrolled away. One
     * only wider or narrower (a scroll bar coming or going), or an empty one (a viewport not laid out yet), changes
     * nothing.
     */
    void visibleAreaChanged (juce::Rectangle<int> area);

    /**
     * @brief Places every row again, as tall as \c heights, after the rows were measured again or the filtered view
     * was rebuilt. Following stays as it was until the next area decides again, as the next one does, wherever it
     * is; an empty list follows.
     */
    void rebuild (const std::vector<int>& heights);

    /**
     * @brief How to go from views for the rows \c viewed to views for the rows in \c area, with the margin. A row
     * whose view could not be made is left out of \c viewed, so the next plan asks for it again.
     */
    Plan plan (juce::Range<int> viewed, juce::Rectangle<int> area) const;

private:
    void append (const std::vector<int>& heights);
    /// Follows, or is held by the selection, if at the bottom; is scrolled away if not.
    void decide (bool atTheBottom);

    SelectedRow& selectedRow;
    /// Where each row starts, ascending.
    std::vector<int> tops;
    /// How tall all the rows are together.
    int totalHeight { 0 };
    Following following { Following::following };
    /// The last area in view, as visibleAreaChanged was told.
    juce::Rectangle<int> area;
};
