// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <JuceHeader.h>

#include "ingest.h"

#include "midi/ci/ciParser.h"

namespace scope
{

namespace
{
/// The records one message is kept as: the SysEx 7 message as it went over the wire and, when it is MIDI-CI, the
/// same message again read as CI, recorded right after it. A message sent as CI is still recorded first as the
/// SysEx 7 message it went out as.
struct Records
{
    Message asSent;
    std::optional<Message> asCi;

    size_t size () const { return asCi ? 2 : 1; }
};

Records recordsOf (const Message& message)
{
    if (message.type == MessageType::ci)
    {
        Message sysex { message };
        sysex.type = MessageType::sysex7;
        return { sysex, message };
    }
    return { message, classifyCi (message) };
}
} // namespace

void Ingest::receive (const Packet& packet)
{
    Packet p { packet };
    p.direction = Direction::rx;
    p.sequence  = log.append (p);
    countPacket (p.endpointIndex, Direction::rx);
    inGap.erase (p.endpointIndex);
    interpret (p);

    const auto found = checkFor (p.endpointIndex).hear (p);
    log.addSpecProblems (p.sequence, found.problems);

    auto& a = assemblers[p.endpointIndex];
    // the message cut off is the first an assembler emits: one the same packet starts may be incomplete too
    auto unfinished = found.unfinished;
    const auto emit = [this, &unfinished] (const Message& m)
    { record (m, m.incomplete ? std::exchange (unfinished, std::nullopt) : std::nullopt); };
    switch (p.messageType ())
    {
        case MessageTypes::sysex7: a.sysex7.process (p, emit); break;
        case MessageTypes::sysex8:
            a.sysex8.process (p, emit);
            a.mixedDataSet.process (p, emit);
            break;
        case MessageTypes::flexData:
        case MessageTypes::stream: a.text.process (p, emit); break;
        default: break;
    }
}

void Ingest::record (const Message& message, const std::optional<SpecProblem>& unfinished)
{
    const auto records = recordsOf (message);
    const auto noEnd   = unfinished ? SpecProblems { *unfinished } : SpecProblems {};
    log.addSpecProblems (log.append (records.asSent), noEnd);
    if (!records.asCi)
        return;
    const auto ci = log.append (*records.asCi);
    log.addSpecProblems (ci, noEnd);
    // only what a device reports is what it has enabled; what the app sends is a request
    if (records.asCi->direction == Direction::rx)
    {
        profiles.hear (*records.asCi);
        log.addSpecProblems (ci, checkFor (message.endpointIndex).hear (*records.asCi));
    }
    assemblers[message.endpointIndex].propertyExchange.process (*records.asCi,
                                                               [this] (const Message& pe) { log.append (pe); });
}

void Ingest::transmit (const Message& message, std::span<const Packet> packets)
{
    Message m { message };
    m.direction  = Direction::tx;
    const auto records = recordsOf (m);
    // every record of the message views the packets that follow them all
    const auto firstPacket = log.endSequence () + records.size ();
    const auto viewingPackets = [&] (Message r)
    {
        r.firstPacket = firstPacket;
        r.packetCount = static_cast<uint32_t> (packets.size ());
        return r;
    };
    log.append (viewingPackets (records.asSent));
    if (records.asCi)
        log.append (viewingPackets (*records.asCi));
    for (const auto& p : packets)
        transmit (p);
}

void Ingest::transmit (const Message& message, std::span<const SentPart> parts)
{
    // after this message's own record come, per part, its message records and then its packets
    size_t records = 0;
    for (const auto& part : parts)
        records += recordsOf (part.message).size () + part.packets.size ();

    Message m { message };
    m.direction   = Direction::tx;
    const auto at = log.endSequence ();
    const bool hasPackets = !parts.empty () && !parts.front ().packets.empty ();
    const auto beforePackets = hasPackets ? recordsOf (parts.front ().message).size () : 0;
    m.firstPacket = hasPackets ? at + 1 + beforePackets : 0;
    m.packetCount = hasPackets ? static_cast<uint32_t> (records - beforePackets) : 0;
    log.append (m);
    for (const auto& part : parts)
        transmit (part.message, part.packets);
}

void Ingest::transmit (const Packet& packet)
{
    Packet p { packet };
    p.direction = Direction::tx;
    p.sequence  = log.append (p);
    countPacket (p.endpointIndex, Direction::tx);
    interpret (p);
}

void Ingest::missed (int endpointIndex)
{
    // told of every packet dropped, but one gap is enough until the endpoint is heard again
    if (inGap.insert (endpointIndex).second)
        recordingGaps.push_back ({ endpointIndex, log.endSequence () });
    checkFor (endpointIndex).missed ();
    const auto found = assemblers.find (endpointIndex);
    if (found == assemblers.end ())
        return;
    auto& a        = found->second;
    const auto cut = [this] (const Message& m) { record (m, std::nullopt); };
    a.sysex7.cutOff (cut);
    a.sysex8.cutOff (cut);
    a.mixedDataSet.cutOff (cut);
    a.text.cutOff (cut);
    // last: a SysEx 7 message cut off above may be the chunk that was on its way
    a.propertyExchange.cutOff ([this] (const Message& pe) { log.append (pe); });
}

void Ingest::forgetProfiles (int endpointIndex, int firstGroup, int numGroups)
{
    if (profiles.forget (endpointIndex, firstGroup, numGroups))
        profilesForgotten.push_back ({ endpointIndex, firstGroup, numGroups, log.endSequence () });
}

void Ingest::interpret (const Packet& packet)
{
    if (const auto interpretation = profiles.interpret (packet))
        log.setInterpretation (packet.sequence, *interpretation);
}

void Ingest::clear ()
{
    log.clear ();
    assemblers.clear ();
    // what was open has gone from the log
    for (auto& [endpoint, check] : checks)
        check.missed ();
    endpointCounts.clear ();
    recordingGaps.clear ();
    inGap.clear ();
    profilesForgotten.clear ();
    profilesAtStart = profiles.enabled ();
}

void Ingest::beginReplay (const std::vector<ProfileTracker::EndpointProfile>& startingProfiles)
{
    clear ();
    checks.clear ();
    replaying = true;
    profiles.restore (startingProfiles);
    profilesAtStart = profiles.enabled ();
}

SequenceCheck& Ingest::checkFor (int endpointIndex)
{
    const auto [found, isNew] = checks.try_emplace (endpointIndex);
    if (isNew && replaying)
        found->second.missed ();
    return found->second;
}

Ingest::Counts Ingest::counts (int endpointIndex) const
{
    const auto it = endpointCounts.find (endpointIndex);
    return it == endpointCounts.end () ? Counts {} : it->second;
}

void Ingest::countPacket (int endpointIndex, Direction direction)
{
    auto& c = endpointCounts[endpointIndex];
    if (direction == Direction::rx)
        ++c.received;
    else
        ++c.transmitted;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ci/management.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"
#include "midi/profile/test/profileTestHelpers.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/sysex8.h"
#include "test/test_Ingest.inl"
#endif
