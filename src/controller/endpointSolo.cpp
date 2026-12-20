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
