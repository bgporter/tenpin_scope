// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "ownDiscovery.h"

#include <algorithm>

#include "midi/address.h"
#include "midi/ci/discovery.h"
#include "midi/ci/management.h"
#include "midi/ump/stream.h"
#include "model/request.h"

OwnDiscovery::OwnDiscovery (DeviceOf theDeviceOf)
: deviceOf { std::move (theDeviceOf) }
{
}

bool OwnDiscovery::hasOtherPacketFrom (const scope::CaptureLog& log, uint64_t sequence)
{
    read (log);
    const auto from = std::max (sequence, log.firstSequence ());
    return lastOther >= from || undecided.lower_bound (from) != undecided.end ();
}

void OwnDiscovery::read (const scope::CaptureLog& log)
{
    for (next = std::max (next, log.firstSequence ()); next < log.endSequence (); ++next)
    {
        if (log.kind (next) == scope::RecordKind::packet)
            readPacket (log.packet (next), next);
        else
            readMessage (log, next);
    }
}

void OwnDiscovery::readPacket (const scope::Packet& packet, uint64_t sequence)
{
    using namespace scope;
    const bool sent = packet.direction == Direction::tx;
    if (packet.messageType () == MessageTypes::stream)
    {
        const auto status = Stream (packet).status ();
        if (sent && (status == StreamStatus::endpointDiscovery || status == StreamStatus::functionBlockDiscovery))
            streamAsked[deviceOf (packet.endpointIndex)] = packet.timestamp;
        else if (sent || !answersStream (packet))
            foundOther (sequence);
    }
    else if (packet.messageType () == MessageTypes::sysex7 && !sent)
        // its message, recorded once it ends, says what it is
        undecided[sequence] = { packet.endpointIndex, groupOf (packet).value_or (0) };
    else if (sequence < inquiryPackets.first || sequence >= inquiryPackets.second)
        foundOther (sequence);
}

bool OwnDiscovery::answersStream (const scope::Packet& packet) const
{
    const auto asked = streamAsked.find (deviceOf (packet.endpointIndex));
    if (asked == streamAsked.end ())
        return false;
    const auto after = packet.timestamp - asked->second;
    if (after < 0.0 || after > kNoReplySeconds)
        return false;
    switch (scope::Stream (packet).status ())
    {
        case StreamStatus::endpointInfoNotification:
        case StreamStatus::deviceIdentityNotification:
        case StreamStatus::endpointNameNotification:
        case StreamStatus::productInstanceId:
        case StreamStatus::streamConfigNotification:
        case StreamStatus::functionBlockInfoNotification:
        case StreamStatus::functionBlockNameNotification: return true;
        default: return false;
    }
}

void OwnDiscovery::readMessage (const scope::CaptureLog& log, uint64_t sequence)
{
    using namespace scope;
    const auto message = log.message (sequence);
    const bool sent    = message.direction == Direction::tx;
    if (message.type != MessageType::ci && message.type != MessageType::sysex7)
        return;
    // MIDI-CI is recorded as SysEx 7 and then, right after, as what it is
    if (message.type == MessageType::sysex7 && sequence + 1 < log.endSequence ()
        && log.kind (sequence + 1) == RecordKind::message && log.message (sequence + 1).type == MessageType::ci)
        return;

    bool discovery = false;
    if (message.type == MessageType::ci && !message.incomplete)
    {
        const CiMessage ci { message };
        const int type = ci.ciType ();
        if (sent)
        {
            discovery = type == CiType::discoveryInquiry;
            if (discovery)
                askedFrom.insert (ci.sourceMuid ());
        }
        else if (askedFrom.count (ci.destMuid ()) > 0)
            discovery = type == CiType::discoveryReply
                        || (type == CiType::nak && CiNak { message }.originalSubId () == CiType::discoveryInquiry);
    }

    if (sent)
    {
        // its packets follow it
        if (discovery)
            inquiryPackets = { message.firstPacket, message.firstPacket + message.packetCount };
        return;
    }

    // its packets came before it, among those of other endpoints and groups
    const std::pair<int, int> from { message.endpointIndex, message.group };
    uint64_t last = 0;
    for (auto it = undecided.begin (); it != undecided.end ();)
    {
        if (it->second != from)
        {
            ++it;
            continue;
        }
        last = it->first;
        it   = undecided.erase (it);
    }
    if (!discovery && last > 0)
        foundOther (last);
}

void OwnDiscovery::foundOther (uint64_t sequence)
{
    lastOther = std::max (lastOther, sequence);
    undecided.erase (undecided.begin (), undecided.upper_bound (lastOther));
}

#if RUN_UNIT_TESTS
#include "test/test_OwnDiscovery.inl"
#endif
