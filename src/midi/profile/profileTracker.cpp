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

#include "profileTracker.h"

#include "midi/address.h"
#include "midi/ci/profile.h"

namespace scope
{

EnabledProfile ProfileTracker::spotOf (int endpointIndex, const ProfileId& id, int address, int group,
                                       int channels) const
{
    EnabledProfile p;
    p.id        = id;
    p.address   = address;
    p.group     = group;
    p.channels  = channels;
    p.firstGroup = group;
    p.numGroups = 1;
    if (address == CiDeviceId::functionBlock && functionBlockGroups)
    {
        const auto [first, count] = functionBlockGroups (endpointIndex, group);
        p.firstGroup              = first;
        p.numGroups               = std::max (1, count);
    }
    return p;
}

EnabledProfile ProfileTracker::spanned (int endpointIndex, const EnabledProfile& profile) const
{
    const auto spot = spotOf (endpointIndex, profile.id, profile.address, profile.group, profile.channels);
    auto p          = profile;
    p.firstGroup    = spot.firstGroup;
    p.numGroups     = spot.numGroups;
    return p;
}

bool ProfileTracker::sameSpot (const EnabledProfile& a, const EnabledProfile& b)
{
    if (a.address != b.address)
        return false;
    // by the group the report came on: the function block's span can be learned after the report
    return a.group == b.group;
}

void ProfileTracker::enable (int endpointIndex, const EnabledProfile& profile)
{
    if (registry.find (profile.id) == nullptr)
        return;
    auto& list = endpoints[endpointIndex];
    for (auto& active : list)
    {
        if (sameSpot (active.profile, profile) && active.profile.id == profile.id)
        {
            // a report of what is already on says how many channels it is on, if it says; an inquiry does not
            if (profile.channels > 0)
                active.profile.channels = profile.channels;
            return;
        }
    }
    list.push_back ({ profile, registry.makeInterpreter (profile.id) });
}

void ProfileTracker::disable (int endpointIndex, const EnabledProfile& profile)
{
    auto& list = endpoints[endpointIndex];
    std::erase_if (list, [&] (const Active& a) { return sameSpot (a.profile, profile) && a.profile.id == profile.id; });
}

void ProfileTracker::hear (const Message& ci)
{
    if (ci.type != MessageType::ci)
        return;
    const CiMessage header { ci };
    const auto at = [&] (const ProfileId& id, int channels)
    { return spotOf (ci.endpointIndex, id, header.deviceId (), ci.group, channels); };

    switch (header.ciType ())
    {
        case CiType::profileInquiryReply:
        {
            const CiProfileInquiryReply reply { ci };
            // what it lists at this address is everything on there: what it does not list is off
            const auto here = at ({}, 0);
            auto& list      = endpoints[ci.endpointIndex];
            std::erase_if (list,
                           [&] (const Active& a)
                           {
                               if (!sameSpot (a.profile, here))
                                   return false;
                               for (int i = 0; i < reply.enabledCount (); ++i)
                                   if (reply.enabled (i) == a.profile.id)
                                       return false;
                               return true;
                           });
            for (int i = 0; i < reply.enabledCount (); ++i)
            {
                auto found    = at (reply.enabled (i), 0);
                found.foundOn = true;
                enable (ci.endpointIndex, found);
            }
            break;
        }
        case CiType::profileEnabled:
        {
            const CiProfileEnabled report { ci };
            enable (ci.endpointIndex, at (report.profile (), report.numChannels ()));
            break;
        }
        case CiType::profileDisabled:
        {
            const CiProfileDisabled report { ci };
            disable (ci.endpointIndex, at (report.profile (), 0));
            break;
        }
        case CiType::profileRemoved:
        {
            const CiProfileRemoved report { ci };
            disable (ci.endpointIndex, at (report.profile (), 0));
            break;
        }
        default: break;
    }
}

void ProfileTracker::forget (int endpointIndex, int firstGroup, int numGroups)
{
    const auto it = endpoints.find (endpointIndex);
    if (it == endpoints.end ())
        return;
    std::erase_if (it->second,
                   [&] (const Active& a)
                   { return a.profile.group >= firstGroup && a.profile.group < firstGroup + numGroups; });
}

#if RUN_UNIT_TESTS
std::vector<EnabledProfile> ProfileTracker::covering (int endpointIndex, int group, int channel) const
{
    std::vector<EnabledProfile> out;
    const auto it = endpoints.find (endpointIndex);
    if (it == endpoints.end ())
        return out;
    for (const auto& active : it->second)
    {
        const auto profile = spanned (endpointIndex, active.profile);
        if (const auto* entry = registry.find (profile.id); entry != nullptr && covers (entry->kind, profile, group, channel))
            out.push_back (profile);
    }
    return out;
}
#endif

std::optional<Interpretation> ProfileTracker::interpret (const Packet& packet)
{
    const auto type = packet.messageType ();
    if (type != MessageTypes::midi1ChannelVoice && type != MessageTypes::midi2ChannelVoice)
        return std::nullopt;
    const auto it = endpoints.find (packet.endpointIndex);
    if (it == endpoints.end ())
        return std::nullopt;

    const auto channel = channelOf (packet);
    if (!channel)
        return std::nullopt;

    std::optional<Interpretation> result;
    for (auto& active : it->second)
    {
        const auto* entry = registry.find (active.profile.id);
        if (entry == nullptr || active.interpreter == nullptr)
            continue;
        // the function block's span is read now, since it may have been learned after the report
        active.profile = spanned (packet.endpointIndex, active.profile);
        if (!covers (entry->kind, active.profile, packet.group (), *channel))
            continue;
        auto made = active.interpreter->interpret (packet, active.profile);
        if (!result && made)
            result = made;
    }
    return result;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_ProfileCoverage.inl"
#include "test/test_ProfileTracker.inl"
#endif
