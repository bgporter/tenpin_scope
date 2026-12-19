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

#include "endpointSolo.h"

#include <JuceHeader.h>

EndpointSolo::Hidden EndpointSolo::restored (const Hidden& current) const
{
    // an endpoint with no flag from before the solo is shown
    Hidden out;
    for (const auto& [index, flag] : current)
    {
        const auto was = before.find (index);
        out[index]     = was != before.end () && was->second;
    }
    return out;
}

EndpointSolo::Outcome EndpointSolo::solo (int endpoint, const Hidden& hidden)
{
    Outcome out;
    out.endpoint = endpoint;

    if (soloedEndpoint == endpoint)
    {
        // the solo ends: each eye goes back to how it was
        out.event  = Event::ended;
        out.hidden = restored (hidden);
        soloedEndpoint.reset ();
        return out;
    }

    out.event = soloedEndpoint ? Event::moved : Event::started;
    // a move keeps the flags from before the first solo
    if (!soloedEndpoint)
        before = hidden;
    soloedEndpoint = endpoint;
    for (const auto& [index, flag] : hidden)
        out.hidden[index] = index != endpoint;
    return out;
}

std::optional<EndpointSolo::Hidden> EndpointSolo::endpointAdded (int endpoint, const Hidden& hidden)
{
    if (!soloedEndpoint)
        return std::nullopt;

    // with no flag from before the solo, it shows once the solo ends
    before[endpoint] = false;
    auto out         = hidden;
    out[endpoint]    = true;
    return out;
}

std::optional<EndpointSolo::Outcome> EndpointSolo::endpointRemoved (int endpoint, const Hidden& hidden)
{
    if (!soloedEndpoint)
        return std::nullopt;

    before.erase (endpoint);
    if (soloedEndpoint != endpoint)
        return std::nullopt;

    Outcome out;
    out.event    = Event::endedByRemoval;
    out.endpoint = endpoint;
    out.hidden   = restored (hidden);
    soloedEndpoint.reset ();
    return out;
}

std::optional<EndpointSolo::Outcome> EndpointSolo::eyeClicked (const Hidden& hidden)
{
    if (!soloedEndpoint)
        return std::nullopt;

    Outcome out;
    out.event    = Event::ended;
    out.endpoint = *soloedEndpoint;
    out.hidden   = restored (hidden);
    soloedEndpoint.reset ();
    return out;
}

EndpointSolo::Shown EndpointSolo::showAll (const Hidden& hidden)
{
    Shown out;
    out.endedSolo = soloedEndpoint.has_value ();
    for (const auto& [index, flag] : hidden)
        out.hidden[index] = false;
    soloedEndpoint.reset ();
    return out;
}

#if RUN_UNIT_TESTS
#include "test/test_EndpointSolo.inl"
#endif
