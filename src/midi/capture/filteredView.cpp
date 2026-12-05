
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
