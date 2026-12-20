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

#include <functional>
#include <map>
#include <optional>
#include <vector>

#include <JuceHeader.h>

#include "controller/endpointSolo.h"
#include "model/deviceInfo.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"
#include "model/statusLevel.h"

/// What the app says to a screen reader: the wording of each announcement.
namespace announcement
{

/// How many new rows one endpoint brought to the filtered view.
struct EndpointCount
{
    juce::String name;
    int count { 0 };
};

/**
 * @brief The traffic summary: "340 new events, USB Keyboard; 12, Synth", most active first, naming at most three
 * endpoints and then "and N others". Endpoints with no new rows are left out; empty when there were none at all.
 */
juce::String trafficSummary (std::vector<EndpointCount> counts);

/**
 * @brief Follows a device's statuses from one look to the next, to tell which have just got worse: only a move up
 * (none to warning, warning to error) is news. A status that falls back or goes away is forgotten quietly, so
 * rising again is news again.
 */
class StatusRises
{
public:
    /// Takes every status as it stands now; returns those whose level rose since the last update, in its order.
    std::vector<StatusItem> update (const std::vector<StatusItem>& current);

private:
    std::map<juce::String, StatusLevel> levels;
};

} // namespace announcement

/**
 * @brief Speaks to a screen reader for the controller: the rare things a listener should hear without going to look
 * (endpoints coming and going, pause and resume, a device status getting worse) and, if asked for, a summary of
 * new rows in the filtered view at most every summaryInterval seconds. Never a single record.
 *
 * What is said during a tick waits for the tick () that ends it, and goes out then as one announcement, so one
 * does not cut off another. Message thread only.
 */
class Announcer
{
public:
    using Priority = juce::AccessibilityHandler::AnnouncementPriority;
    /// Says something to a screen reader; postAnnouncement () unless a test listens instead.
    using Speaker = std::function<void (const juce::String& text, Priority priority)>;

    /// The least time from the first new rows counted to the summary that speaks of them.
    static constexpr double summaryInterval { 5.0 };

    explicit Announcer (Speaker speaker = postToScreenReader);

    /// Says this at the next tick.
    void say (const juce::String& text, Priority priority);

    /// Takes an endpoint's device statuses as they stand now, and says the ones that just got worse: "USB Keyboard:
    /// Property Exchange, no reply". An error at medium priority, a warning at low.
    void deviceStatus (int endpointIndex, const juce::String& endpointName,
                       const std::vector<StatusItem>& statuses);

    /// Says what happened to a solo on the endpoints' S buttons, naming \c endpointName: the endpoint soloed, or the
    /// one the solo left.
    void soloChanged (EndpointSolo::Event event, const juce::String& endpointName);

    /// Turns the traffic summary on or off. Off forgets what was counted.
    void setSummaryOn (bool on);
    bool isSummaryOn () const { return summaryOn; }
    /// Counts rows of an endpoint that just reached the filtered view, for the summary; nothing while it is off.
    void countRows (int endpointIndex, const juce::String& endpointName, int count);

    /// Speaks what was said since the last tick, then the summary if one is due. \c now is in seconds.
    void tick (double now);

    /// Speaks through juce::AccessibilityHandler::postAnnouncement, which says nothing without a screen reader.
    static void postToScreenReader (const juce::String& text, Priority priority);

private:
    Speaker speaker;
    juce::StringArray queued;
    Priority queuedPriority { Priority::low };
    std::map<int, announcement::StatusRises> statusRises;

    bool summaryOn { false };
    /// New rows per endpoint index since the last summary.
    std::map<int, announcement::EndpointCount> counts;
    /// When the first rows of the next summary were counted (seen at a tick); none while there are none.
    std::optional<double> countingSince;
};

/**
 * @brief What the announcer follows about one endpoint: its pause, and, if its DeviceInfo is its device's (see
 * deviceFor; for a MIDI 1.0 pair, the input's), whether the device's statuses changed since they were last looked
 * at. So each device is announced once, under its title.
 *
 * A plain ValueTree::Listener on the DeviceInfo hears changes anywhere beneath it. A cello wildcard handler hears
 * only the DeviceInfo's own properties, and most errors are written on its blocks' resources and profiles.
 */
class AnnouncedEndpoint : private juce::ValueTree::Listener
{
public:
    AnnouncedEndpoint (Announcer& announcer, MidiProperties& midiProperties, const MidiEndpointProperties& properties);
    ~AnnouncedEndpoint () override;
    /// Tells the announcer the device's statuses, if this endpoint keeps its device's info and anything in it has
    /// changed since last time.
    void checkStatuses (double now);

private:
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override { statusesChanged = true; }
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override { statusesChanged = true; }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { statusesChanged = true; }

    Announcer& announcer;
    MidiProperties& midiProperties;
    /// Its own wrapper, so its handlers do not replace the Endpoint's.
    MidiEndpointProperties properties;
    juce::ValueTree deviceInfoTree;
    bool wasPaused { false };
    bool statusesChanged { true };
};
