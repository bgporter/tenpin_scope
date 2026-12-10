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

#include "announcer.h"

#include <algorithm>

#include "view/deviceInfoText.h"

namespace announcement
{

juce::String trafficSummary (std::vector<EndpointCount> counts)
{
    std::erase_if (counts, [] (const EndpointCount& c) { return c.count <= 0; });
    if (counts.empty ())
        return {};
    std::stable_sort (counts.begin (), counts.end (),
                      [] (const EndpointCount& a, const EndpointCount& b) { return a.count > b.count; });

    constexpr size_t maxNamed = 3;
    juce::StringArray parts;
    for (size_t i = 0; i < std::min (counts.size (), maxNamed); ++i)
    {
        const auto& c = counts[i];
        const auto number = juce::String (c.count);
        parts.add ((i == 0 ? number + (c.count == 1 ? " new event" : " new events") : number) + ", " + c.name);
    }
    if (counts.size () > maxNamed)
    {
        const auto others = static_cast<int> (counts.size () - maxNamed);
        parts.add ("and " + juce::String (others) + (others == 1 ? " other" : " others"));
    }
    return parts.joinIntoString ("; ");
}

std::vector<StatusItem> deviceStatuses (DeviceInfo& info, double now)
{
    using namespace deviceInfoText;
    std::vector<StatusItem> items;
    auto add = [&items] (const juce::String& key, StatusLevel level, const juce::String& text)
    {
        if (level != StatusLevel::none)
            items.push_back ({ key, level, text });
    };

    if (info.status (now) == DeviceInfo::Status::noReply)
        add ("endpoint", StatusLevel::warning, "Endpoint discovery, no reply");

    auto blocks = info.functionBlocks ();
    for (auto& block : blocks)
    {
        const auto key = "block " + juce::String (block.number.get ()) + "/";
        juce::String prefix;
        if (blocks.size () > 1)
            prefix = (block.name.get ().isNotEmpty () ? block.name.get () : "Block " + juce::String (block.number.get () + 1))
                     + ", ";

        if (block.ciStatus (now) == CiStatus::noReply)
            add (key + "ci", StatusLevel::warning, prefix + "MIDI-CI Discovery, no reply");
        // after a Discovery with no reply the features have nothing more to say: that is said once, above
        if (block.profileStatus (now) == FeatureStatus::noReply)
            add (key + "profiles", StatusLevel::warning, prefix + "Profiles, no reply");
        if (block.propertiesStatus (now) == FeatureStatus::noReply)
            add (key + "properties", StatusLevel::warning, prefix + "Property Exchange, no reply");
        if (block.listError.get ().isNotEmpty ())
            add (key + "list", StatusLevel::error, prefix + "ResourceList, " + block.listError.get ());

        for (auto& resource : block.resources ())
        {
            const auto resId = resource.resId.get ();
            const auto name  = resource.resource.get () + (resId.isEmpty () ? juce::String () : " " + resId);
            const auto resourceKey = key + "resource " + name + "/";
            add (resourceKey + "read", resourceStatusLevel (resource, now),
                 prefix + name + ", " + resourceStatusText (resource, now));
            add (resourceKey + "set", setStatusLevel (resource, now), prefix + name + ", " + setStatusText (resource, now));
            add (resourceKey + "subscribe", subscribeStatusLevel (resource, now),
                 prefix + name + ", " + subscribeStatusText (resource, now));
        }

        for (auto& profile : block.profiles ())
        {
            const auto id = profileIdText (profile.id ()) + " " + profileTargetText (profile);
            add (key + "profile " + id, profileSwitchNoteLevel (profile, now),
                 prefix + "Profile " + profileIdText (profile.id ()) + ", " + profileSwitchNote (profile, now));
        }
    }
    return items;
}

std::vector<StatusItem> StatusRises::update (const std::vector<StatusItem>& current)
{
    std::vector<StatusItem> risen;
    std::map<juce::String, StatusLevel> now;
    for (const auto& item : current)
    {
        const auto before = levels.find (item.key);
        if (item.level > (before == levels.end () ? StatusLevel::none : before->second))
            risen.push_back (item);
        now[item.key] = item.level;
    }
    levels = std::move (now);
    return risen;
}

} // namespace announcement

Announcer::Announcer (Speaker theSpeaker)
: speaker { std::move (theSpeaker) }
{
}

void Announcer::postToScreenReader (const juce::String& text, Priority priority)
{
    juce::AccessibilityHandler::postAnnouncement (text, priority);
}

void Announcer::say (const juce::String& text, Priority priority)
{
    if (text.isEmpty ())
        return;
    if (queued.isEmpty () || priority > queuedPriority)
        queuedPriority = priority;
    queued.addIfNotAlreadyThere (text);
}

void Announcer::deviceStatus (int endpointIndex, const juce::String& endpointName,
                              const std::vector<announcement::StatusItem>& statuses)
{
    for (const auto& item : statusRises[endpointIndex].update (statuses))
        say (endpointName + ": " + item.text, item.level == StatusLevel::error ? Priority::medium : Priority::low);
}

void Announcer::setSummaryOn (bool on)
{
    summaryOn = on;
    counts.clear ();
    countingSince.reset ();
}

void Announcer::countRows (int endpointIndex, const juce::String& endpointName, int count)
{
    if (!summaryOn || count <= 0)
        return;
    auto& entry = counts[endpointIndex];
    entry.name  = endpointName;
    entry.count += count;
}

void Announcer::tick (double now)
{
    if (!counts.empty ())
    {
        if (!countingSince)
            countingSince = now;
        if (now - *countingSince >= summaryInterval)
        {
            std::vector<announcement::EndpointCount> summary;
            for (const auto& [index, count] : counts)
                summary.push_back (count);
            say (announcement::trafficSummary (std::move (summary)), Priority::low);
            counts.clear ();
            countingSince.reset ();
        }
    }

    if (!queued.isEmpty ())
    {
        speaker (queued.joinIntoString (". "), queuedPriority);
        queued.clear ();
    }
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_Announcer.inl"
#endif
