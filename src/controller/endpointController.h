/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to so, subject to the following conditions:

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
#include "controller/pendingPackets.h"
#include "controller/sendPath.h"
#include "model/appContext.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"

class EndpointController : public juce::ump::DisconnectionListener,
                           private juce::ump::Consumer
{
public:
    /**
     * @brief Construct a new Endpoint Controller object.
     *
     * @param id -- NOTE that we don't pass in an endpoint object, because
     * its state is ephemeral; when you need updated endpoint information, fetch a
     * fresh Endpoint instance using the ID.
     * @param midiProperties The MidiProperties object to append this endpoint's properties to.
     * @param clock The capture clock every endpoint times its records on.
     * @param flushReceived Records every endpoint's waiting received packets; called before a send is recorded.
     */
    EndpointController (juce::ump::EndpointId id, const MidiProperties& midiProperties,
                        AppContext& appContext, CaptureClock& clock, std::function<void ()> flushReceived);

    /**
     * @brief Destructor for the Endpoint Controller object.
     */
    ~EndpointController () override;

    juce::ValueTree getEndpointProperties () const { return midiEndpointProperties; }
    MidiEndpointProperties& getMidiEndpointProperties () { return midiEndpointProperties; }

    /**
     * @brief attempt to make fresh input/output connections.
     *
     * @param session The session to use for connecting the endpoint.
     */
    void connectEndpoint (juce::ump::Session* session);

    void disconnected () override;

    juce::ump::EndpointId getEndpointId () const { return midiEndpointProperties.endpointId; }

    /// The index this endpoint's records carry in the capture.
    int getEndpointIndex () const { return endpointIndex; }

    /// Splits a message into packets, sends them and records them as TX. Message thread only.
    bool send (const scope::Message& message) { return sendPath.send (message); }
    /// Sends packets unchanged and records them as TX packets. Message thread only.
    bool send (std::span<const scope::Packet> packets) { return sendPath.send (packets); }
    /// Sends a Property Exchange message in chunks; see SendPath::send. Message thread only.
    bool send (const scope::PeMessage& message, int maxChunkBytes) { return sendPath.send (message, maxChunkBytes); }

    /// Records the packets queued since the last call. Message thread only.
    void processPackets ();

    /// Copies this endpoint's record counts from the capture into its properties.
    void updateCounts ();

private:
    void consume (juce::ump::Iterator b, juce::ump::Iterator e, double time) override;
    void queuePacket (const juce::ump::View& packet, double time);
    /// Hands packets to the output, all or none.
    bool sendToOutput (std::span<const scope::Packet> packets);

private:
    int endpointIndex { -1 };
    juce::ump::Input input;
    juce::ump::Output output;
    MidiProperties midiProperties;
    MidiEndpointProperties midiEndpointProperties;
    RuntimeContext runtimeContext;
    std::shared_ptr<scope::Capture> capture;
    /// Packets from the MIDI thread, waiting for processPackets ().
    PendingPackets pending;
    /// Shared by every endpoint so their timestamps line up. Message thread only.
    CaptureClock& clock;
    SendPath sendPath;
    /// True while processPackets () is running, so a send made from inside it does not process packets again.
    bool processing { false };
};
