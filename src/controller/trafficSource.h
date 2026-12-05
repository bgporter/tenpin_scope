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
