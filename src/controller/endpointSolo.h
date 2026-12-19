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

#include <map>
#include <optional>

/**
 * @brief The solo on an endpoint's eye button: while one endpoint is soloed, every other endpoint is hidden in the
 * event list, and the eyes come back as they were once the solo ends.
 *
 * It decides only which endpoints are hidden: it is given the hide flags as they stand and answers with the flags
 * to set, and it is told when a flag was changed by hand, since that ends the solo. Plain C++, no cello.
 */
class EndpointSolo
{
public:
    /// Whether each endpoint is hidden, by endpoint index.
    using Hidden = std::map<int, bool>;

    /// What happened, as the announcer words it.
    enum class Event
    {
        started,
        moved,
        ended,
        endedByRemoval
    };

    /// The flags to set, for every endpoint, and what happened to which endpoint.
    struct Outcome
    {
        Hidden hidden;
        Event event { Event::started };
        /// The endpoint soloed, or the one the solo has just left.
        int endpoint { -1 };
    };

    /// The flags that show every endpoint, and whether setting them ended a solo.
    struct Shown
    {
        Hidden hidden;
        bool endedSolo { false };
    };

    /// The endpoint soloed now, if any.
    std::optional<int> soloed () const { return soloedEndpoint; }

    /// A shift+click on this endpoint's eye. \c hidden are the flags as they stand.
    Outcome solo (int endpoint, const Hidden& hidden);

    /// An endpoint has appeared. While a solo is going it is hidden, and shows when the solo ends; the answer is
    /// every flag to set then, nothing otherwise. \c hidden holds the flags as they stand, the new endpoint's too.
    std::optional<Hidden> endpointAdded (int endpoint, const Hidden& hidden);
    /// An endpoint's row has gone from the list. If it was the soloed one the solo ends and the others' flags are
    /// brought back, as the answer says. Another's is forgotten; nothing otherwise. \c hidden holds the flags of the
    /// endpoints that remain.
    std::optional<Outcome> endpointRemoved (int endpoint, const Hidden& hidden);
    /// An eye was clicked by hand, \c hidden being the flags with its click in them. During a solo that ends it,
    /// and the answer brings every flag back to how it was before the solo, the click's own change included;
    /// otherwise nothing.
    std::optional<Outcome> eyeClicked (const Hidden& hidden);

    /// Every endpoint is to be shown: a solo ends, and the flags from before it are forgotten. \c hidden are the
    /// flags as they stand.
    Shown showAll (const Hidden& hidden);

private:
    /// The flags the endpoints in \c current go back to when the solo ends.
    Hidden restored (const Hidden& current) const;

    std::optional<int> soloedEndpoint;
    /// The flags from before the first solo.
    Hidden before;
};
