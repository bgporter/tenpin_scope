// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <JuceHeader.h>

#include "replay.h"

#include <map>

#include "midi/ci/ciParser.h"

namespace scope
{

namespace
{
/// Finds the messages that a capture's sent packets make.
class SentMessages
{
public:
    /// A message, and the packets it went out as: \c message.packetCount of them.
    struct Sent
    {
        Message message;
        /// What \c message views.
        std::vector<uint8_t> payload;
    };

    /// Hears the capture's packets, in order; \c place is how many come before this one.
    void hear (const Packet& sentPacket, size_t place)
    {
        auto packet     = sentPacket;
        packet.sequence = place;
        auto& a         = assemblers[packet.endpointIndex];
        const auto emit = [&] (const Message& message)
        {
            // it is emitted at its last packet: if they follow each other, that many come before the end of this one
            if (message.incomplete || message.firstPacket + message.packetCount != place + 1)
                return;
            keep (messages, message, packet.timestamp);
            if (const auto ci = classifyCi (message))
                a.propertyExchange.process (*ci, [&] (const Message& pe) { hearWhole (PeMessage { pe }); });
        };
        switch (packet.messageType ())
        {
            case MessageTypes::sysex7: a.sysex7.process (packet, emit); break;
            case MessageTypes::sysex8:
                a.sysex8.process (packet, emit);
                a.mixedDataSet.process (packet, emit);
                break;
            case MessageTypes::flexData:
            case MessageTypes::stream: a.text.process (packet, emit); break;
            default: break;
        }
    }

    /// The message whose first packet is at \c place; null if there is none.
    const Sent* messageAt (size_t place) const { return find (messages, place); }
    /// The same for a Property Exchange message with a record of its own.
    const Sent* propertyExchangeAt (size_t place) const { return find (propertyExchange, place); }

private:
    struct Assemblers
    {
        Sysex7Assembler sysex7;
        Sysex8Assembler sysex8;
        MixedDataSetAssembler mixedDataSet;
        TextAssembler text;
        PeAssembler propertyExchange;
    };
    /// By the place of the first packet.
    using Found = std::map<uint64_t, Sent>;

    void hearWhole (const PeMessage& pe)
    {
        // the app sends every other single-chunk message as MIDI-CI, with no Property Exchange record
        if (pe.incomplete || (pe.chunkCount () < 2 && pe.ciType () != CiType::peSetPropertyDataInquiry))
            return;
        // sent as one message only if nothing but its chunks is there
        int numChunks    = 0;
        uint64_t covered = 0;
        const auto end   = pe.firstPacket + pe.packetCount;
        for (auto it = messages.lower_bound (pe.firstPacket); it != messages.end () && it->first < end; ++it)
        {
            ++numChunks;
            covered += it->second.message.packetCount;
        }
        if (numChunks == pe.chunkCount () && covered == pe.packetCount)
            keep (propertyExchange, pe, pe.timestamp);
    }

    static void keep (Found& found, const Message& message, double time)
    {
        auto& sent             = found[message.firstPacket];
        sent.payload           = { message.payload.begin (), message.payload.end () };
        sent.message           = message;
        sent.message.payload   = sent.payload;
        sent.message.timestamp = time;
    }
    static const Sent* find (const Found& found, size_t place)
    {
        const auto it = found.find (place);
        return it == found.end () ? nullptr : &it->second;
    }

    std::map<int, Assemblers> assemblers;
    Found messages;
    Found propertyExchange;
};

/// Every packet of the capture, in order.
std::vector<const Packet*> inOrder (const SavedCapture& saved)
{
    std::vector<const Packet*> packets;
    std::vector<size_t> next (saved.streams.size (), 0);
    for (const auto& run : saved.order)
        for (size_t i = 0; i < run.numPackets; ++i)
            packets.push_back (&saved.streams[run.stream].packets[next[run.stream]++]);
    return packets;
}
} // namespace

void replay (const SavedCapture& saved, Ingest& ingest)
{
    const auto packets = inOrder (saved);
    SentMessages sent;
    for (size_t place = 0; place < packets.size (); ++place)
        if (packets[place]->direction == Direction::tx)
            sent.hear (*packets[place], place);

    ingest.beginReplay (saved.startingProfiles);

    auto forgotten = saved.forgottenProfiles.begin ();
    auto gap       = saved.gaps.begin ();
    // what happened before the packet at \c place, or before the end
    const auto applyMarksUpTo = [&] (size_t place)
    {
        for (; forgotten != saved.forgottenProfiles.end () && forgotten->packetsBefore <= place; ++forgotten)
            ingest.forgetProfiles (forgotten->endpointIndex, forgotten->firstGroup, forgotten->numGroups);
        for (; gap != saved.gaps.end () && gap->packetsBefore <= place; ++gap)
            ingest.missed (gap->endpointIndex);
    };
    // packets that follow each other in the capture and are one endpoint's sends are beside each other in its stream
    const auto packetsOf = [&packets] (const Message& message)
    { return std::span<const Packet> { packets[message.firstPacket], message.packetCount }; };

    for (size_t place = 0; place < packets.size ();)
    {
        applyMarksUpTo (place);
        const auto& packet = *packets[place];
        if (packet.direction == Direction::rx)
        {
            ingest.receive (packet);
            ++place;
        }
        else if (const auto* whole = sent.propertyExchangeAt (place))
        {
            std::vector<Ingest::SentPart> parts;
            const auto end = place + whole->message.packetCount;
            while (place < end)
            {
                const auto& chunk = sent.messageAt (place)->message;
                parts.push_back ({ chunk, packetsOf (chunk) });
                place += chunk.packetCount;
            }
            ingest.transmit (whole->message, parts);
        }
        else if (const auto* message = sent.messageAt (place))
        {
            ingest.transmit (message->message, packetsOf (message->message));
            place += message->message.packetCount;
        }
        else
        {
            ingest.transmit (packet);
            ++place;
        }
    }
    applyMarksUpTo (packets.size ());
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_Replay.inl"
#endif
