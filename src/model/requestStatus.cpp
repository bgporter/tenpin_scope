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

#include "requestStatus.h"

namespace requestStatus
{

juce::String invalidResIdText ()
{
    return "Not a valid resId (a-z, 0-9, _)";
}

juce::String profileIdText (const scope::ProfileId& id)
{
    return juce::String::formatted ("%02X %02X %02X %02X %02X", id.byte1, id.byte2, id.byte3, id.byte4, id.byte5);
}

StatusLine readLine (ResourceInfo& resource, double now)
{
    if (resource.needsResId ())
        return { resource.resIds ().empty () ? juce::String ("Needs a resId") : juce::String (), StatusLevel::none };
    const bool isResId = resource.resId.get ().isNotEmpty ();
    const auto state   = resource.state (now);
    StatusLine line;
    switch (state)
    {
        case ResourceStatus::waiting: line = { "Waiting...", StatusLevel::none }; break;
        case ResourceStatus::noReply: line = { "No reply", StatusLevel::warning }; break;
        case ResourceStatus::notSent: line = { "Not sent", StatusLevel::warning }; break;
        case ResourceStatus::error: line = { "Status " + juce::String (resource.status.get ()), StatusLevel::error }; break;
        case ResourceStatus::notAsked:
            line = { isResId ? juce::String ("Not read yet") : juce::String (), StatusLevel::none };
            break;
        case ResourceStatus::data:
            // what was read stays; the page after it is what is in question
            if (resource.isReadingMore () && resource.getRequest ().status (now) == RequestStatus::waiting)
                line = { "Reading more...", StatusLevel::none };
            else if (const auto why = resource.readMoreError (now); why.isNotEmpty ())
                line = { "Read more failed: " + why, StatusLevel::error };
            break;
    }
    // a resId the device will likely refuse is still asked about: what it said shows beside the warning
    if (!isResId || isValidResId (resource.resId.get ()))
        return line;
    const bool asked = state != ResourceStatus::notAsked;
    return { invalidResIdText () + (asked && line.text.isNotEmpty () ? "; " + line.text : juce::String ()),
             StatusLevel::error };
}

StatusLine setLine (ResourceInfo& resource, double now)
{
    switch (resource.setStatus (now))
    {
        case SetStatus::idle: break;
        case SetStatus::pending:
        case SetStatus::waiting: return { "Setting...", StatusLevel::none };
        case SetStatus::ok: return { "Set OK", StatusLevel::none };
        case SetStatus::noReply: return { "Set: no reply", StatusLevel::warning };
        case SetStatus::notSent: return { "Set: not sent", StatusLevel::warning };
        case SetStatus::rejected: return { "Set failed: " + resource.setRequest ().failure (), StatusLevel::error };
    }
    return {};
}

StatusLine subscribeLine (ResourceInfo& resource, double now)
{
    auto sub = resource.subscription ();
    if (!sub)
        return {};
    const bool start         = sub->isStart ();
    const juce::String verb = start ? "Subscribe" : "Unsubscribe";
    switch (sub->status (now))
    {
        case SwitchStatus::pending:
        case SwitchStatus::waiting: return { start ? "Subscribing..." : "Unsubscribing...", StatusLevel::none };
        case SwitchStatus::noReply: return { verb + ": no reply", StatusLevel::warning };
        case SwitchStatus::notSent: return { verb + ": not sent", StatusLevel::warning };
        case SwitchStatus::rejected:
            return { verb + " failed: " + sub->subscribeRequest ().failure (), StatusLevel::error };
        case SwitchStatus::idle: break;
    }
    if (sub->active.get ())
        return { "Subscribed", StatusLevel::none };
    if (sub->suspended.get ())
        return { "Suspended", StatusLevel::none };
    if (sub->lost.get ())
        return { "Lost: device restarted", StatusLevel::none };
    if (sub->endedByDevice.get ())
        return { "Ended by device", StatusLevel::none };
    return {};
}

StatusLine profileSwitchLine (ProfileInfo& profile, double now)
{
    auto request = profile.switchRequest ();
    switch (profile.switchStatus (now))
    {
        case SwitchStatus::noReply:
            return { juce::String ("No reply: the device did not report it ") + (request.on () ? "on" : "off"),
                     StatusLevel::warning };
        // never reached the device, which is not the device's doing
        case SwitchStatus::notSent: return { "Not sent", StatusLevel::warning };
        case SwitchStatus::rejected: return { "Rejected: " + request.failure (), StatusLevel::error };
        case SwitchStatus::pending:
        case SwitchStatus::waiting:
        case SwitchStatus::idle: break;
    }
    return {};
}

} // namespace requestStatus

std::vector<StatusItem> DeviceInfo::statuses (double at)
{
    using namespace requestStatus;
    std::vector<StatusItem> items;
    auto add = [&items] (const juce::String& key, const StatusLine& line, const juce::String& prefix)
    {
        if (line.level != StatusLevel::none)
            items.push_back ({ key, line.level, prefix + line.text });
    };

    if (status (at) == Status::noReply)
        add ("endpoint", { "Endpoint discovery, no reply", StatusLevel::warning }, {});

    auto blocks = functionBlocks ();
    for (auto& block : blocks)
    {
        const auto key = "block " + juce::String (block.number.get ()) + "/";
        juce::String prefix;
        if (blocks.size () > 1)
            prefix = (block.name.get ().isNotEmpty () ? block.name.get () : "Block " + juce::String (block.number.get () + 1))
                     + ", ";

        const auto ci = block.ciStatus (at);
        if (ci == CiStatus::noReply)
            add (key + "ci", { "MIDI-CI Discovery, no reply", StatusLevel::warning }, prefix);
        if (ci == CiStatus::notSent)
            add (key + "ci", { "MIDI-CI Discovery, not sent", StatusLevel::warning }, prefix);
        if (ci == CiStatus::left)
            add (key + "ci", { "Left MIDI-CI", StatusLevel::warning }, prefix);
        // after a Discovery with no reply the features have nothing more to say: that is said once, above
        const auto feature = [&] (const juce::String& id, const juce::String& name, FeatureStatus status)
        {
            if (status == FeatureStatus::noReply)
                add (key + id, { name + ", no reply", StatusLevel::warning }, prefix);
            if (status == FeatureStatus::notSent)
                add (key + id, { name + ", not sent", StatusLevel::warning }, prefix);
        };
        feature ("profiles", "Profiles", block.profileStatus (at));
        feature ("properties", "Property Exchange", block.propertiesStatus (at));
        if (block.listError.get ().isNotEmpty ())
            add (key + "list", { "ResourceList, " + block.listError.get (), StatusLevel::error }, prefix);

        for (auto& resource : block.resources ())
        {
            const auto resId       = resource.resId.get ();
            const auto name        = resource.resource.get () + (resId.isEmpty () ? juce::String () : " " + resId);
            const auto resourceKey = key + "resource " + name + "/";
            add (resourceKey + "read", readLine (resource, at), prefix + name + ", ");
            add (resourceKey + "set", setLine (resource, at), prefix + name + ", ");
            add (resourceKey + "subscribe", subscribeLine (resource, at), prefix + name + ", ");
        }

        for (auto& profile : block.profiles ())
            add (key + "profile " + profile.profileId.get () + " " + juce::String (profile.address.get ()),
                 profileSwitchLine (profile, at), prefix + "Profile " + profileIdText (profile.id ()) + ", ");
    }
    return items;
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_RequestStatus.inl"
#endif
