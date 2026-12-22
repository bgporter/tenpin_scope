// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <JuceHeader.h>

#include "filteredView.h"

namespace scope
{

void FilteredView::setFilter (Filter newFilter)
{
    filter = std::move (newFilter);
    rebuild ();
}

void FilteredView::update ()
{
    if (log.firstSequence () != logFirstSeq || scannedTo < log.firstSequence ())
    {
        rebuild ();
        return;
    }
    const auto firstRow = rows.size ();
    if (const auto added = scan (); added > 0)
        for (auto* l : listeners)
            l->rowsAppended (firstRow, added);
}

void FilteredView::rebuild ()
{
    rows.clear ();
    logFirstSeq = log.firstSequence ();
    scannedTo   = logFirstSeq;
    scan ();
    for (auto* l : listeners)
        l->rowsReset ();
}

size_t FilteredView::scan ()
{
    const auto before = rows.size ();
    for (const auto end = log.endSequence (); scannedTo < end; ++scannedTo)
        if (!filter || filter (log, scannedTo))
            rows.push_back (scannedTo);
    return rows.size () - before;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ump/channelVoice2.h"
#include "midi/ump/systemCommon.h"
#include "test/test_FilteredView.inl"
#endif
