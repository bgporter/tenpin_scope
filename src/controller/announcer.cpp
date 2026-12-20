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

#include "model/device.h"

#include <algorithm>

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

void Announcer::soloChanged (EndpointSolo::Event event, const juce::String& endpointName)
{
    using Event = EndpointSolo::Event;
    switch (event)
    {
        case Event::started: say ("Solo " + endpointName + ", other endpoints muted", Priority::medium); break;
        case Event::added: say (endpointName + " added to solo", Priority::medium); break;
        case Event::removed: say (endpointName + " removed from solo", Priority::medium); break;
        case Event::ended: say ("Solo ended", Priority::medium); break;
        case Event::endedByRemoval: say ("Solo ended, " + endpointName + " removed", Priority::medium); break;
    }
}

void Announcer::deviceStatus (int endpointIndex, const juce::String& endpointName,
                              const std::vector<StatusItem>& statuses)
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

AnnouncedEndpoint::AnnouncedEndpoint (Announcer& theAnnouncer, MidiProperties& theMidiProperties,
                                      const MidiEndpointProperties& theProperties)
: announcer { theAnnouncer }
, midiProperties { theMidiProperties }
, properties { theProperties }
, deviceInfoTree { properties.deviceInfo }
, wasPaused { properties.pause.get () }
{
    properties.pause.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            const bool paused = properties.pause.get ();
            if (paused != wasPaused)
                announcer.say (properties.name.get () + (paused ? " paused" : " resumed"), Announcer::Priority::low);
            wasPaused = paused;
        });
    deviceInfoTree.addListener (this);
}

AnnouncedEndpoint::~AnnouncedEndpoint ()
{
    deviceInfoTree.removeListener (this);
}

void AnnouncedEndpoint::checkStatuses (double now)
{
    if (!statusesChanged)
        return;
    statusesChanged = false;
    // the output port of a pair has a DeviceInfo nothing uses; the device is the input's, under the device's title
    const int index   = properties.endpointIndex.get ();
    const auto device = deviceFor (midiProperties, index);
    if (!device || device->infoEndpoint != index)
        return;
    announcer.deviceStatus (index, device->title, properties.deviceInfo.statuses (now));
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_Announcer.inl"
#endif
