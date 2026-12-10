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

#include <cstdint>
#include <optional>

#include "midi/capture/captureLog.h"
#include "midi/capture/filteredView.h"

/**
 * @brief The selected row of the event list (see GLOSSARY.md), held as its record's sequence number and found
 * in the filtered view when it is needed, so new rows never move it.
 */
class SelectedRow
{
public:
    /// The keys that move the selection.
    enum class Key
    {
        up,
        down,
        pageUp,
        pageDown,
        home,
        end
    };

    /// The rows of the filtered view wholly on screen, first to last; -1 for both when there are none.
    struct OnScreen
    {
        int first { -1 };
        int last { -1 };
    };

    SelectedRow (const scope::FilteredView& theView, const scope::CaptureLog& theLog)
    : view { theView }
    , log { theLog }
    {
    }

    /// The selected row's record; none when nothing is selected.
    std::optional<uint64_t> record () const { return selected; }
    /// The row of the filtered view showing the selected record; none when nothing is selected.
    std::optional<size_t> row () const;

    /// Selects the row showing this record.
    void select (uint64_t sequence) { selected = sequence; }
    /// Leaves nothing selected.
    void clear () { selected.reset (); }

    /**
     * @brief Moves the selection for a key. Up and down move one row; page up and page down as many rows as are
     * on screen (at least one); Home and End go to the first and last row. With nothing selected, down, page down
     * and Home select the first row on screen, and up, page up and End the last; with no row on screen, nothing.
     *
     * @return true if the selection changed.
     */
    bool move (Key key, OnScreen onScreen);

    /**
     * @brief The filtered view was rebuilt (a filter changed, or the capture was cleared). A selected record the
     * filter now hides gives the selection to the next record shown after it, or else the one before it; one that
     * has left the capture leaves nothing selected.
     */
    void rowsReset ();
    /// Rows were added from \c firstRow on. A selection on what was the last row moves on to the newest.
    void rowsAppended (size_t firstRow);

    /// True if the list follows new rows: nothing is selected, or the last row is.
    bool letsListFollow () const;

private:
    const scope::FilteredView& view;
    const scope::CaptureLog& log;
    std::optional<uint64_t> selected;
};
