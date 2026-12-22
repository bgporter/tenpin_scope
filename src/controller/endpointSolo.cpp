// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "endpointSolo.h"

#include <JuceHeader.h>

EndpointSolo::Event EndpointSolo::toggle (int endpoint)
{
    if (soloed.erase (endpoint) != 0)
        return any () ? Event::removed : Event::ended;
    soloed.insert (endpoint);
    return soloed.size () == 1 ? Event::started : Event::added;
}

EndpointSolo::Event EndpointSolo::only (int endpoint)
{
    soloed = { endpoint };
    return Event::started;
}

std::optional<EndpointSolo::Event> EndpointSolo::endpointMuted (int endpoint)
{
    if (!isSoloed (endpoint))
        return std::nullopt;
    return toggle (endpoint);
}

std::optional<EndpointSolo::Event> EndpointSolo::endpointRemoved (int endpoint)
{
    if (soloed.erase (endpoint) == 0 || any ())
        return std::nullopt;
    return Event::endedByRemoval;
}

bool EndpointSolo::clear ()
{
    const bool had = any ();
    soloed.clear ();
    return had;
}

#if RUN_UNIT_TESTS
#include "test/test_EndpointSolo.inl"
#endif
