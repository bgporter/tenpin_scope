// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <memory>
#include <optional>

#include <JuceHeader.h>

#include "controller/sendPath.h"
#include "controller/trafficSource.h"
#include "model/appContext.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"
#include "model/runtimeContext.h"

/**
 * @brief One endpoint the app records: a real device or a script, depending on its TrafficSource.
 *
 * The Endpoint does everything that is the same for both. It registers its properties with the app and itself with
 * the capture; it timestamps, stamps and records what its source receives, dropping it while recording is paused;
 * it sends through a SendPath, recording what goes out; and it keeps its record counts up to date. What is said to
 * the device it is part of is the CiConversation's. Message thread only.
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
        /// True for the app's own endpoint, the one it publishes.
        bool appEndpoint { false };
#if JUCE_DEBUG
        /// True for the synthetic (scripted) endpoint.
        bool synthetic { false };
#endif
    };

    /**
     * @param source Where this endpoint's traffic comes from and goes to.
     * @param identity What this endpoint is: its endpoint ID, name, and what kind of endpoint it is.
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

    /// Hears every packet this endpoint receives, with the endpoint's index, whether or not it is recorded.
    using Tap = std::function<void (int endpointIndex, const scope::Packet&)>;
    /// Sets what hears every packet received, ahead of the pause (the app answers MIDI-CI while paused).
    void setTap (Tap theTap) { tap = std::move (theTap); }

    /// Records what the source has received since the last call, unless recording is paused. The tap hears it
    /// either way.
    void processPackets ();
    /// Packets are about to be lost, or have been (the source's input is opened or closed): records what is waiting,
    /// which arrived ahead of them, then ends each message in progress as incomplete.
    void missed ();
    /// True while recording is paused, for every endpoint or for this one, or a saved capture is being viewed.
    bool isPaused () const;

    /// Copies this endpoint's record counts from the capture into its properties.
    void updateCounts ();

    /// Splits a message into packets, sends them and records them as TX.
    bool send (const scope::Message& message) { return sendPath.send (message); }
    /// Sends packets unchanged and records them as TX packets.
    bool send (std::span<const scope::Packet> packets) { return sendPath.send (packets); }
    /// Sends a Property Exchange message in chunks; see SendPath::send.
    bool send (const scope::PeMessage& message, int maxChunkBytes) { return sendPath.send (message, maxChunkBytes); }
    /// Sends a message as the path closes, recorded even while paused; see SendPath::sendClosing.
    bool sendClosing (const scope::Message& message) { return sendPath.sendClosing (message); }

private:

    std::unique_ptr<TrafficSource> source;
    MidiProperties midiProperties;
    MidiEndpointProperties properties;
    RuntimeContext runtimeContext;
    std::shared_ptr<scope::Capture> capture;
    int endpointIndex;
    CaptureClock& clock;
    SendPath sendPath;
    Tap tap;
    /// True while processPackets () is running, so a send made from inside it does not process packets again.
    bool processing { false };
};
