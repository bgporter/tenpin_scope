// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <optional>

#include <JuceHeader.h>

#include "controller/pendingPackets.h"
#include "controller/trafficSource.h"

/**
 * @brief A TrafficSource for a real device: its juce::ump input and output. The system lists the two as one endpoint,
 * or, for a MIDI 1.0 device on macOS, as two, which come and go on their own.
 *
 * Packets arrive on the MIDI thread and wait in a queue until poll () hands them over on the message thread.
 */
class DeviceSource : public TrafficSource,
                     private juce::ump::Consumer
{
public:
    /// See setPorts.
    DeviceSource (juce::ump::EndpointId id, bool twoPorts);
    ~DeviceSource () override;

    juce::ump::EndpointId getEndpointId () const { return endpointId; }
    /// True if the system lists the input and the output as two ports, each with its own ID.
    bool hasTwoPorts () const { return twoPorts; }
    /// Sets the device's ID and whether the system lists its two directions apart: then the ID is the source of one
    /// and the destination of the other. What is open stays so until connect ().
    void setPorts (juce::ump::EndpointId id, bool areTwoPorts);

    /// True if the system carries the device's messages as a MIDI 1.0 byte stream. Known from the start, and still
    /// known once the device has gone.
    bool isByteStream () const { return byteStream; }

    /// An input or output as it is when the endpoint list is looked at again.
    enum class Held
    {
        none,  ///< there is none
        alive,
        dead   ///< there is one, but what it led to has gone
    };

    /// What to do about it.
    enum class Change
    {
        leave,
        open, ///< a new one, in place of any there is
        close
    };

    /// \c needed is whether the endpoint now sends (for the input) or receives (for the output).
    static Change changeFor (Held held, bool needed);

    /// What a connection attempt found.
    struct Connection
    {
        bool inputAlive { false };
        bool outputAlive { false };
        /// An input or output was opened or closed.
        bool changed { false };
    };

    /**
     * @brief Brings the input and output into line with the endpoint: an input if it has a function block that
     * sends, an output if it has one that receives. Of two ports, one that is not listed has neither.
     * One that is alive and still needed stays open (see changeFor).
     * @param betweenInputs Called if the input is to be opened or closed, once any old one is closed and before a
     * new one opens: what is waiting for poll () then all arrived ahead of whatever is lost in between.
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
    /// The ID the system lists the input or the output under.
    juce::ump::EndpointId listedId (juce::ump::IOKind direction) const;
    /// Asks the system for the device's transport; left as it was if the device is not listed.
    void updateTransport ();

    juce::ump::EndpointId endpointId;
    bool twoPorts { false };
    bool byteStream { false };
    juce::ump::Input input;
    juce::ump::Output output;
    /// True once one is opened, until connect () closes it. disconnect () leaves these, so what a device that has
    /// gone had reads as dead when it is looked at again.
    bool inputOpened { false };
    bool outputOpened { false };
    PendingPackets pending;
};
