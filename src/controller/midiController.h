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

#include <JuceHeader.h>

#include "eventFilter.h"
#include "controller/announcer.h"
#include "controller/endpoint.h"
#include "controller/pendingPackets.h"
#include "midi/message/message.h"
#include "model/appContext.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

class DeviceSource;

class MidiController : public juce::ump::EndpointsListener,
                       public juce::Timer,
                       private scope::FilteredView::Listener
{
public:
    MidiController (juce::StringRef sessionName, AppContext& appContext);

    ~MidiController () override;

    /**
     * @brief This controller owns the one Session object that
     * manages all MIDI connections for the lifetime of the app.
     *
     * @return juce::ump::Session*
     */
    juce::ump::Session* getSession () { return &session; }

    void endpointsChanged () override;

    void virtualMidiServiceActiveChanged () override {}

    void timerCallback () override;

    /**
     * @brief Sends a message to an endpoint: it is split into packets by type, and recorded as TX (the message,
     * then its packets) unless the capture is paused. Message thread only.
     *
     * @param endpointIndex The endpoint index records carry, so an answer can go to `record.endpointIndex`.
     * @return false if there is no such endpoint, the message is incomplete, or the output did not take it.
     */
    bool send (int endpointIndex, const scope::Message& message);

    /// A raw send: the packets go out unchanged and are recorded as TX packets only.
    bool send (int endpointIndex, std::span<const scope::Packet> packets);

    /**
     * @brief Sends a Property Exchange message as MIDI-CI chunks of at most \c maxChunkBytes property data bytes.
     * Recorded as the PE message, then each chunk's CI message and its packets. False as for send (message).
     */
    bool send (int endpointIndex, const scope::PeMessage& message, int maxChunkBytes);

    /// Sends "end" for every Property Exchange subscription on every endpoint, without waiting for replies. For
    /// quitting: call it before this controller is destroyed.
    void endSubscriptions ();

private:
    /// Adds an endpoint for a device the session can see, and connects it.
    void addDeviceEndpoint (juce::ump::EndpointId endpointId);
    /// (Re)connects a device endpoint, and updates its properties with what the connection found.
    void connect (Endpoint& endpoint, DeviceSource& device);
    /// Adds an endpoint on this source to the list, keeping the filter in step with its hide flag.
    Endpoint& addEndpoint (std::unique_ptr<TrafficSource> source, const Endpoint::Identity& identity);
    /// Adds the synthetic endpoint, which plays syntheticScript () when its Play button is pressed. Debug builds
    /// call it.
    void addScriptEndpoint ();
    /// Adds the Synthetic Device endpoint, a made-up MIDI 2.0 device that answers Property Exchange (see
    /// SyntheticDevice); its Restart button switches it off and on. Debug builds call it.
    void addSyntheticDeviceEndpoint ();
    /// The device source of an endpoint; null for one that is not a device.
    static DeviceSource* deviceOf (Endpoint& endpoint);
    /// Pairs up the two halves of each MIDI 1.0 device (see endpointPairing) in the endpoints' properties.
    void updatePairings ();
    /// Records the waiting received packets of every endpoint.
    void processPackets ();
    /// Calls `fn` with the endpoint for an endpoint index; false if there is none.
    template <typename Fn> bool withEndpoint (int endpointIndex, Fn&& fn);
    /// Rebuilds the filtered view from the whole capture log with the current filter settings.
    void refilter ();
    /// Refilters on the next tick, so a burst of setting changes (such as "show all") rebuilds the view once.
    void refilterSoon () { refilterPending = true; }
    /// Keeps the filter's hidden endpoints in step with this endpoint's hide flag.
    void watchHide (MidiEndpointProperties& properties, int endpointIndex);

    /// Counts the new rows of the filtered view for the traffic summary.
    void rowsAppended (size_t firstRow, size_t count) override;
    /// A rebuilt view has no new rows to speak of.
    void rowsReset () override {}

    /**
     * @brief What the announcer follows about one endpoint: its pause, and whether its device's statuses changed
     * since they were last looked at.
     *
     * A plain ValueTree::Listener on the DeviceInfo hears changes anywhere beneath it. A cello wildcard handler hears
     * only the DeviceInfo's own properties, and most errors are written on its blocks' resources and profiles.
     */
    class AnnouncedEndpoint : private juce::ValueTree::Listener
    {
    public:
        AnnouncedEndpoint (Announcer& announcer, const MidiEndpointProperties& properties);
        ~AnnouncedEndpoint () override;
        /// Tells the announcer the device's statuses, if anything in its DeviceInfo has changed since last time.
        void checkStatuses (double now);

    private:
        void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override { statusesChanged = true; }
        void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override { statusesChanged = true; }
        void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { statusesChanged = true; }

        Announcer& announcer;
        /// Its own wrapper, so its handlers do not replace the Endpoint's.
        MidiEndpointProperties properties;
        juce::ValueTree deviceInfoTree;
        bool wasPaused { false };
        bool statusesChanged { true };
    };


    AppContext appContext;
    /// Speaks to a screen reader; outlives the endpoints, whose changes it is told about.
    Announcer announcer;
    /// False while the constructor adds the endpoints there already are, which are not news.
    bool announcing { false };
    /// How often, in seconds, the device statuses are looked at: a status is news to a listener, not to a tick.
    static constexpr double statusCheckInterval { 0.5 };
    /// When the device statuses were last looked at, on DeviceInfo::now ().
    double statusesCheckedAt { 0.0 };
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    MidiProperties midiProperties;
    EventFilter eventFilter;
    bool refilterPending { false };
    std::shared_ptr<scope::Capture> capture;
    /// Every endpoint times its records on this clock; restarted by a clear. Message thread only.
    CaptureClock clock;
    juce::ump::Endpoints* endpoints;
    juce::ump::Session session;
    /// Every endpoint the app records: the devices, and in Debug builds the synthetic one.
    std::vector<std::unique_ptr<Endpoint>> recordedEndpoints;
    /// One for each of recordedEndpoints, in the same order.
    std::vector<std::unique_ptr<AnnouncedEndpoint>> announcedEndpoints;
};