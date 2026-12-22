// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <functional>
#include <span>

#include "midi/packet.h"

/**
 * @brief Where an Endpoint's traffic comes from and goes to: a real device, or a script. The Endpoint does
 * everything else (timestamps, pause, recording, counts), so a source only moves packets. Message thread only.
 */
class TrafficSource
{
public:
    /// Called with each received packet and its arrival time, in seconds on JUCE's MIDI receive clock
    /// (juce::Time::getMillisecondCounterHiRes () * 0.001).
    using Receive = std::function<void (const scope::Packet& packet, double arrivalTime)>;

    virtual ~TrafficSource () = default;

    /// Hands every packet that arrived since the last call to \c receive, oldest first.
    virtual void poll (const Receive& receive) = 0;

    /// Takes packets to send, all or none; false if it could not take them (a device with no output). True means
    /// they count as sent and are recorded as TX.
    virtual bool send (std::span<const scope::Packet> packets) = 0;

    /// Drops any packets waiting to be polled: they belong to a capture that was just cleared.
    virtual void clear () = 0;
};
