// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
