// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
