// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
