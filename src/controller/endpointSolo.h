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

#include <optional>
#include <set>

/**
 * @brief Which endpoints are soloed on their S buttons: while any is, only the soloed ones show in the event list.
 * An endpoint is never both soloed and muted: MidiController unmutes one as it is soloed, and takes a muted one out of
 * the solo (endpointMuted). The mutes themselves are not kept here. Plain C++, no cello.
 */
class EndpointSolo
{
public:
    /// What a change did, as the announcer words it.
    enum class Event
    {
        started,
        added,
        removed,
        ended,
        endedByRemoval
    };

    bool any () const { return !soloed.empty (); }
    bool isSoloed (int endpoint) const { return soloed.count (endpoint) != 0; }
    /// True if this endpoint is left out of the event list because others are soloed and it isn't.
    bool mutedBySolo (int endpoint) const { return any () && !isSoloed (endpoint); }

    /// An endpoint's S button: it joins the soloed ones, or leaves them.
    Event toggle (int endpoint);
    /// A shift+click on S: this endpoint is soloed and no other.
    Event only (int endpoint);
    /// An endpoint has been muted with its M button: it leaves the solo, if it was in it.
    std::optional<Event> endpointMuted (int endpoint);
    /// An endpoint's row has gone from the list; the event only if that ended the solo.
    std::optional<Event> endpointRemoved (int endpoint);
    /// Ends every solo; true if there was one.
    bool clear ();

private:
    std::set<int> soloed;
};
