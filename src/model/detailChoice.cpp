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

#include "detailChoice.h"

DetailChoice::DetailChoice (AppContext& appContext)
: runtimeContext { appContext }
, persistentContext { appContext }
{
}

bool DetailChoice::visible () const
{
    return persistentContext.detailPanelVisible.get ();
}

bool DetailChoice::showsRecord (uint64_t sequence) const
{
    return visible () && runtimeContext.detailShowsRecord.get ()
           && static_cast<uint64_t> (runtimeContext.detailRecord.get ()) == sequence;
}

bool DetailChoice::showsDevice (int endpointIndex) const
{
    return visible () && !runtimeContext.detailShowsRecord.get ()
           && runtimeContext.selectedEndpoint.get () == endpointIndex;
}

void DetailChoice::toggleRecord (uint64_t sequence)
{
    if (showsRecord (sequence))
    {
        persistentContext.detailPanelVisible = false;
        return;
    }
    runtimeContext.detailRecord      = static_cast<juce::int64> (sequence);
    runtimeContext.detailShowsRecord = true;
    persistentContext.detailPanelVisible = true;
}

void DetailChoice::toggleDevice (int endpointIndex)
{
    if (showsDevice (endpointIndex))
    {
        persistentContext.detailPanelVisible = false;
        return;
    }
    runtimeContext.selectedEndpoint      = endpointIndex;
    runtimeContext.detailShowsRecord     = false;
    persistentContext.detailPanelVisible = true;
}

void DetailChoice::toggleVisible ()
{
    persistentContext.detailPanelVisible = !visible ();
}

void DetailChoice::hide ()
{
    persistentContext.detailPanelVisible = false;
}

#if RUN_UNIT_TESTS
#include "test/test_DetailChoice.inl"
#endif
