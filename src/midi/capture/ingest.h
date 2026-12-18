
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

#include <map>

#include "midi/check/sequenceCheck.h"
#include "captureLog.h"
#include "midi/assembly/mixedDataSetAssembler.h"
#include "midi/assembly/peAssembler.h"
#include "midi/assembly/sysex7Assembler.h"
#include "midi/assembly/sysex8Assembler.h"
#include "midi/assembly/textAssembler.h"
#include "midi/profile/profileTracker.h"

namespace scope
{

/**
 * @brief Records traffic into the capture log, on the message thread.
 *
 * Received packets are recorded as they arrive and passed through that endpoint's assemblers; each message they
 * complete is recorded after the packet that completed it, and complete MIDI-CI sysex is recorded as a CI
 * message. The chunks of a Property Exchange message are joined too: the PE message is recorded after the CI
 * message of the chunk that completed it. Sent traffic is never assembled: a sent message is recorded first,
 * then the packets it was split into (a sent PE message: first, then each chunk's CI message and its packets),
 * and a raw send is recorded as packets only.
 *
 * Each endpoint's received traffic is also followed by a SequenceCheck, whose spec problems the log keeps with the
 * record that shows them, whether or not the views are showing problems. It is told of packets that were not recorded.
 *
 * It also keeps which profiles each endpoint's device has enabled, from the profile reports it records, and what
 * the enabled profiles make of each channel voice packet, received or sent, which the log keeps with the packet. That
 * is decided as the packet is recorded, from what was reported before it: a packet that arrives before the report
 * is never interpreted, and a profile switched off later does not change a record already kept.
 */
class Ingest
{
public:
    struct Counts
    {
        uint64_t received { 0 };
        uint64_t transmitted { 0 };
    };

    /// \c registry says which profiles are known and how they interpret.
    explicit Ingest (CaptureLog& theLog, const ProfileRegistry& registry = ProfileRegistry::standard ())
    : log { theLog }
    , profiles { registry }
    {
    }

    /// Records a received packet; its endpointIndex picks the assemblers.
    void receive (const Packet& packet);
    /// Records a sent message, then the packets it was split into. MIDI-CI (sent as CI or as a SysEx 7 message that
    /// is MIDI-CI) is recorded as its SysEx 7 message and then as CI, as a received one is.
    void transmit (const Message& message, std::span<const Packet> packets);
    /// Records a raw send.
    void transmit (const Packet& packet);

    /// One part of a sent message that was split in two stages: a CI chunk and the packets it went out as.
    struct SentPart
    {
        Message message;
        std::span<const Packet> packets;
    };
    /// Records a sent message that was split into parts (a PE message into CI chunks), then each part.
    void transmit (const Message& message, std::span<const SentPart> parts);

    /// Packets from this endpoint were not recorded (it is paused, or was disconnected). Each message in progress is
    /// recorded as incomplete, holding what arrived before them, and no message begun or ended among them is blamed
    /// on the device.
    void missed (int endpointIndex);

    /// Clears the capture log, the counts and every message still being assembled. What the devices have enabled is
    /// kept: clearing the log does not switch their profiles off.
    void clear ();

    /// Where the devices' enabled profiles are tracked, for the function block layout to be told to.
    ProfileTracker& profileTracker () { return profiles; }
    /// The profiles the app knows, for the words of what was interpreted.
    const ProfileRegistry& profileRegistry () const { return profiles.profileRegistry (); }

    /// UMP packets received and sent per endpoint since the last clear; messages are not counted.
    Counts counts (int endpointIndex) const;
    uint64_t totalCount () const { return log.size (); }

private:
    struct Assemblers
    {
        Sysex7Assembler sysex7;
        Sysex8Assembler sysex8;
        MixedDataSetAssembler mixedDataSet;
        TextAssembler text;
        PeAssembler propertyExchange;
    };

    /// Records a received message and, when it is MIDI-CI, what follows from that. \c unfinished is the spec problem
    /// of a message that was kept without its end.
    void record (const Message& message, const std::optional<SpecProblem>& unfinished);
    /// Asks the tracker what the profiles that cover a recorded channel voice packet make of it, and keeps that.
    void interpret (const Packet& packet);
    void countPacket (int endpointIndex, Direction direction);

    CaptureLog& log;
    ProfileTracker profiles;
    std::map<int, Assemblers> assemblers;
    std::map<int, SequenceCheck> checks;
    std::map<int, Counts> endpointCounts;
};

} // namespace scope
