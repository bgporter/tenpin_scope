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

#include <memory>
#include <optional>

#include <JuceHeader.h>

#include "controller/ciInitiator.h"
#include "controller/deviceInfoUpdater.h"
#include "controller/sendPath.h"
#include "controller/trafficSource.h"
#include "model/appContext.h"
#include "model/device.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"
#include "model/runtimeContext.h"

/**
 * @brief One endpoint the app records: a real device or a script, depending on its TrafficSource.
 *
 * The Endpoint does everything that is the same for both. It registers its properties with the app and itself with
 * the capture; it timestamps, stamps and records what its source receives, dropping it while recording is paused;
 * it sends through a SendPath, recording what goes out; and it keeps its record counts up to date. Message thread
 * only.
 */
class Endpoint
{
public:
    /// What an endpoint is, set in its properties before they join the app's endpoint list (views read some of
    /// it only when they are built).
    struct Identity
    {
        /// The device's endpoint ID; empty for a script.
        juce::ump::EndpointId id;
        /// The name shown for this endpoint and its records.
        juce::String name;
        /// True for the synthetic (scripted) endpoint.
        bool synthetic { false };
    };

    /**
     * @param source Where this endpoint's traffic comes from and goes to.
     * @param identity What this endpoint is: its endpoint ID, name, and whether it is the synthetic one.
     * @param midiProperties The app's MIDI properties, whose endpoint list this endpoint's properties join.
     * @param appContext The app context, whose capture this endpoint records into.
     * @param clock The capture clock every endpoint times its records on.
     * @param flushReceived Records every endpoint's waiting received packets; called before a send is recorded.
     */
    Endpoint (std::unique_ptr<TrafficSource> source, const Identity& identity, const MidiProperties& midiProperties,
              AppContext& appContext, CaptureClock& clock, std::function<void ()> flushReceived);

    MidiEndpointProperties& getMidiEndpointProperties () { return properties; }
    juce::ump::EndpointId getEndpointId () const { return properties.endpointId; }
    /// The index this endpoint's records carry in the capture.
    int getEndpointIndex () const { return endpointIndex; }
    TrafficSource& getSource () { return *source; }

    /// Sets the name shown for this endpoint and its records.
    void setName (const juce::String& name);

    /// Records what the source has received since the last call, unless recording is paused.
    void processPackets ();

    /**
     * @brief Sends the UMP Stream inquiries that ask the device about itself (Endpoint Discovery and Function Block
     * Discovery for every block), and notes in its DeviceInfo that they went out. The replies are recorded like any
     * other received traffic and fill in the DeviceInfo from there.
     *
     * Whatever the DeviceInfo held before is forgotten once the inquiries are out.
     *
     * A MIDI 1.0 device has no Stream messages to ask for. The output port of a pair makes up one function block on
     * the input port's DeviceInfo instead, so that MIDI-CI Discovery is tried on it.
     *
     * @return false if the inquiries did not go out: this endpoint is not the one that asks its device (see
     * deviceFor), or the device can't be sent to now (recording paused, the output gone).
     */
    bool queryDeviceInfo ();
    /// Sends "end" for each of our subscriptions to the device and forgets them, without waiting for replies: for
    /// quitting.
    void endSubscriptions ();
    /// Called when the device has connected again and its info needs asking for again (if anything wanted it).
    void deviceReconnected () { askAgainIfWanted (); }
    /**
     * @brief Called once MidiController has stored the endpoints' pairing (and by the constructor): finds again which
     * device this endpoint asks, if any, and listens on that device's DeviceInfo for a view wanting its info (\c
     * wanted) or asking again (\c refresh).
     */
    void pairingChanged ();
    /// True if this endpoint is the one that sends to its device (see deviceFor).
    bool asks () const { return asked.has_value (); }

    /// Copies this endpoint's record counts from the capture into its properties.
    void updateCounts ();

    /// Splits a message into packets, sends them and records them as TX.
    bool send (const scope::Message& message) { return sendPath.send (message); }
    /// Sends packets unchanged and records them as TX packets.
    bool send (std::span<const scope::Packet> packets) { return sendPath.send (packets); }
    /// Sends a Property Exchange message in chunks; see SendPath::send.
    bool send (const scope::PeMessage& message, int maxChunkBytes) { return sendPath.send (message, maxChunkBytes); }

private:
    /// The device this endpoint is part of, as the lookup finds it now.
    std::optional<Device> device () { return deviceFor (midiProperties, endpointIndex); }
    /// True if this endpoint asks its device and the device can be sent to now.
    bool canSend ();
    /// Sends the inquiries again if something wanted this device's info and it has not been asked on this connection
    /// (a reconnect, or recording unpaused since).
    void askAgainIfWanted ();
    /// Sends the MIDI-CI requests the DeviceInfo says are due.
    void updateCi ();
    /// An initiator for this endpoint's device, sending through this endpoint.
    CiInitiator makeInitiator ();
    /// Recording was paused or unpaused (for every endpoint or this one): ends the subscriptions for the pause, or
    /// starts them again, and asks the device again if that is due.
    void pauseChanged ();
    /// True while recording is paused, for every endpoint or for this one.
    bool isPaused () const;

    std::unique_ptr<TrafficSource> source;
    MidiProperties midiProperties;
    MidiEndpointProperties properties;
    RuntimeContext runtimeContext;
    std::shared_ptr<scope::Capture> capture;
    int endpointIndex;
    CaptureClock& clock;
    SendPath sendPath;
    /// Fills this endpoint's DeviceInfo from what it receives.
    DeviceInfoUpdater deviceInfoUpdater;
    /// True while processPackets () is running, so a send made from inside it does not process packets again.
    bool processing { false };
    /// Its own wrapper on the DeviceInfo of the device this endpoint asks, whose handlers hear a view ask; none if
    /// this endpoint does not ask (the input port of a pair, a port that can't be asked, the script).
    std::optional<DeviceInfo> asked;
    /// The kind of the device asked: a MIDI 1.0 pair has no Stream inquiries.
    DeviceKind askedKind { DeviceKind::ump };
    /// Whether recording was paused when last looked at, to tell a pause from an unpause.
    bool wasPaused { false };
    /// True while the subscriptions' ends go out as recording pauses or the app quits: they pass the send path's pause.
    bool endingSubscriptions { false };
};
