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

#include <optional>

#include <JuceHeader.h>

#include "controller/pendingPackets.h"
#include "controller/trafficSource.h"

/**
 * @brief A TrafficSource for a real device: its juce::ump input and output.
 *
 * Packets arrive on the MIDI thread and wait in a queue until poll () hands them over on the message thread.
 */
class DeviceSource : public TrafficSource,
                     private juce::ump::Consumer
{
public:
    explicit DeviceSource (juce::ump::EndpointId id);
    ~DeviceSource () override;

    juce::ump::EndpointId getEndpointId () const { return endpointId; }

    /// What a connection attempt found.
    struct Connection
    {
        juce::String name;
        bool inputAlive { false };
        bool outputAlive { false };
        /// The system carries its messages as UMP, not as a MIDI 1.0 byte stream.
        bool umpTransport { false };
    };

    /**
     * @brief Makes fresh input and output connections: an input if the endpoint has a function block that sends,
     * an output if it has one that receives.
     * @param betweenInputs Called once the old input is closed and before a new one opens: what is waiting for
     * poll () then all arrived ahead of whatever is lost in between.
     * @return What it found; nothing, with the connections left as they were and betweenInputs not called, if the
     * session is dead or no longer lists the endpoint.
     */
    std::optional<Connection> connect (juce::ump::Session& session, const std::function<void ()>& betweenInputs = {});

    /// Drops the connections; the device has gone.
    void disconnect ();

    void poll (const Receive& receive) override;
    bool send (std::span<const scope::Packet> packets) override;
    void clear () override { pending.clear (); }

private:
    /// MIDI thread: queues the packets for poll ().
    void consume (juce::ump::Iterator b, juce::ump::Iterator e, double time) override;
    void closeInput ();

    juce::ump::EndpointId endpointId;
    juce::ump::Input input;
    juce::ump::Output output;
    PendingPackets pending;
};
