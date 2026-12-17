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


#include "ciConversations.h"

#include <algorithm>

CiConversations::CiConversations (Start theStart, IsPaused theIsPaused, ForgetProfiles theForgetProfiles)
: start { std::move (theStart) }
, isPaused { std::move (theIsPaused) }
, forgetProfiles { std::move (theForgetProfiles) }
{
}

void CiConversations::update (const std::vector<Device>& devices)
{
    const auto sameDevice = [] (const Entry& entry, const Device& device)
    { return entry.infoEndpoint == device.infoEndpoint && entry.askingEndpoint == device.askingEndpoint; };

    // closed before it is dropped, so its subscriptions end where the path still allows
    for (auto it = entries.begin (); it != entries.end ();)
    {
        const bool stays = std::any_of (devices.begin (), devices.end (),
                                        [&] (const Device& d) { return d.info && sameDevice (*it, d); });
        if (stays)
            ++it;
        else
        {
            it->conversation->close ();
            it = entries.erase (it);
        }
    }

    for (const auto& device : devices)
    {
        if (!device.info)
            continue;
        const bool known = std::any_of (entries.begin (), entries.end (),
                                        [&] (const Entry& e) { return sameDevice (e, device); });
        if (!known)
            entries.push_back ({ device.infoEndpoint, device.askingEndpoint, start (device),
                                 isAskerPaused (device.askingEndpoint) });
    }
}

void CiConversations::tick (const scope::CaptureLog& log, double now)
{
    for (auto& entry : entries)
        entry.conversation->tick (log, now);
}

void CiConversations::reconnect (const std::vector<int>& endpointIndices)
{
    for (auto& entry : entries)
    {
        const bool listed = std::any_of (endpointIndices.begin (), endpointIndices.end (),
                                         [&] (int index) { return entry.has (index); });
        if (listed)
            entry.conversation->reconnect ();
    }
}

void CiConversations::pauseChanged (double now)
{
    for (auto& entry : entries)
    {
        const bool paused = isAskerPaused (entry.askingEndpoint);
        if (paused == entry.paused)
            continue;
        entry.paused = paused;
        if (paused)
            entry.conversation->pause ();
        else
            entry.conversation->resume (now);
    }
}

void CiConversations::close ()
{
    for (auto& entry : entries)
        entry.conversation->close ();
    entries.clear ();
}

void CiConversations::quit ()
{
    for (auto& entry : entries)
    {
        entry.conversation->close ();
        if (entry.askingEndpoint >= 0)
            entry.conversation->leave ();
    }
    entries.clear ();
}

void CiConversations::muidChanged ()
{
    for (auto& entry : entries)
        entry.conversation->muidChanged ();
}

void CiConversations::deviceLeft (int muid)
{
    for (auto& entry : entries)
        for (const auto& [firstGroup, numGroups] : entry.conversation->deviceLeft (muid))
            forgetProfiles (entry.infoEndpoint, firstGroup, numGroups);
}

void CiConversations::deviceDiscovered (int endpointIndex, const scope::CiDiscoveryInquiry& discovery)
{
    auto* entry = entryFor (endpointIndex);
    if (entry == nullptr)
        return;
    if (const auto changed = entry->conversation->deviceDiscovered (discovery))
        forgetProfiles (entry->infoEndpoint, changed->first, changed->second);
}

CiConversation* CiConversations::find (int endpointIndex)
{
    auto* entry = entryFor (endpointIndex);
    return entry != nullptr ? entry->conversation.get () : nullptr;
}

CiConversations::Entry* CiConversations::entryFor (int endpointIndex)
{
    for (auto& entry : entries)
        if (entry.has (endpointIndex))
            return &entry;
    return nullptr;
}

#if RUN_UNIT_TESTS
#include "test/test_CiConversations.inl"
#endif
