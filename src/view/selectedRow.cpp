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

#include "selectedRow.h"

#include <algorithm>

std::optional<size_t> SelectedRow::row () const
{
    return selected ? view.rowOf (*selected) : std::nullopt;
}

bool SelectedRow::move (Key key, OnScreen onScreen)
{
    const auto rows = static_cast<int> (view.size ());
    if (rows == 0)
        return false;

    int target = 0;
    if (const auto selectedIndex = row ())
    {
        const int from = static_cast<int> (*selectedIndex);
        const int page = std::max (1, onScreen.last - onScreen.first);
        switch (key)
        {
            case Key::up: target = from - 1; break;
            case Key::down: target = from + 1; break;
            case Key::pageUp: target = from - page; break;
            case Key::pageDown: target = from + page; break;
            case Key::home: target = 0; break;
            case Key::end: target = rows - 1; break;
        }
    }
    else
    {
        if (onScreen.first < 0 || onScreen.last < 0)
            return false;
        const bool lastOnScreen = key == Key::up || key == Key::pageUp || key == Key::end;
        target                  = lastOnScreen ? onScreen.last : onScreen.first;
    }
    target = std::clamp (target, 0, rows - 1);

    const auto sequence = view.sequence (static_cast<size_t> (target));
    if (selected == sequence)
        return false;
    selected = sequence;
    return true;
}

void SelectedRow::rowsReset ()
{
    if (!selected || row ())
        return;
    if (!log.contains (*selected) || view.size () == 0)
    {
        selected.reset ();
        return;
    }
    // the first row whose record comes after the selected one, by a binary search of the rows' sequence numbers
    size_t low = 0, high = view.size ();
    while (low < high)
    {
        const auto mid = low + (high - low) / 2;
        if (view.sequence (mid) < *selected)
            low = mid + 1;
        else
            high = mid;
    }
    selected = view.sequence (low < view.size () ? low : low - 1);
}

void SelectedRow::rowsAppended (size_t firstRow)
{
    if (selected && firstRow > 0 && firstRow <= view.size () && view.sequence (firstRow - 1) == *selected)
        selected = view.sequence (view.size () - 1);
}

bool SelectedRow::letsListFollow () const
{
    if (!selected)
        return true;
    const auto selectedIndex = row ();
    return selectedIndex && *selectedIndex + 1 == view.size ();
}

#if RUN_UNIT_TESTS
#include "midi/ump/channelVoice2.h"
#include "test/test_SelectedRow.inl"
#endif
