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
#include <optional>
#include <span>

#include "controller/pendingPackets.h"
#include "midi/capture/ingest.h"
#include "midi/ci/peMessage.h"

/**
 * @brief One endpoint's send path: splits a message into packets, hands them to the endpoint's output and
 * records what went out as TX.
 *
 * Before a send is recorded, every endpoint's waiting received packets are recorded first, so the capture log
 * stays in arrival order. Nothing is recorded if the output refuses the packets, or while the capture is paused
 * (the packets still go out). Message thread only.
 */
class SendPath
{
public:
    struct Hooks
    {
        /// Hands packets to the endpoint's output, all or none; returns false if they did not go out.
        std::function<bool (std::span<const scope::Packet>)> output;
        /// True while recording is paused for this endpoint (or globally). Null: never paused.
        std::function<bool ()> isPaused;
        /// Records every endpoint's waiting received packets. Null: nothing waits.
        std::function<void ()> flushReceived;
        /// Now, in seconds on JUCE's MIDI receive clock. Null: juce::Time::getMillisecondCounterHiRes () * 0.001.
        std::function<double ()> now;
    };

    SendPath (scope::Ingest& ingest, CaptureClock& clock, int endpointIndex, Hooks hooks);

    /// Splits a message into packets by type and sends them. False if it was incomplete or did not go out.
    bool send (const scope::Message& message);

    /**
     * @brief Sends a message as the path closes: recorded even while recording is paused, since it is what the
     * pause (or quitting) sends on its way out, such as the end of a Property Exchange subscription. False as for
     * send ().
     */
    bool sendClosing (const scope::Message& message);

    /// A raw send: the packets go out unchanged and are recorded as packets only. False if they did not go out.
    bool send (std::span<const scope::Packet> packets);

    /**
     * @brief Splits a Property Exchange message into MIDI-CI chunks of at most \c maxChunkBytes property data bytes
     * (see scope::splitPeChunks), and sends them.
     *
     * Records the PE message first, then each chunk's CI message followed by its packets. The recorded PE message
     * carries the number of chunks it was sent in. False if it was incomplete or did not go out.
     */
    bool send (const scope::PeMessage& message, int maxChunkBytes);

private:
    bool sendMessage (const scope::Message& message, bool closing);
    bool sendAndRecord (std::span<const scope::Packet> packets, const scope::Message* message, bool closing = false);
    struct Outcome
    {
        bool sent { false };
        /// The capture time to record the send at; nothing if it is not to be recorded (not sent, or paused).
        std::optional<double> recordAt;
    };
    /// Hands packets to the output, after recording what was received before them. A closing send is recorded
    /// even while paused.
    Outcome output (std::span<const scope::Packet> packets, bool closing = false);
    /// Sets the time and endpoint of each record.
    std::vector<scope::Packet> stamp (std::span<const scope::Packet> packets, double time) const;

    scope::Ingest& ingest;
    CaptureClock& clock;
    int endpointIndex;
    Hooks hooks;
};
