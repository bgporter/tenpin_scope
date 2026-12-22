// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <functional>
#include <vector>

#include "midi/message/message.h"

namespace scope
{

/// Called with each message an assembler completes. The message's payload is only valid during the call.
using EmitMessage = std::function<void (const scope::Message&)>;

/**
 * @brief The bytes and bookkeeping for one message that is still being assembled.
 *
 * Tracks the first packet's sequence number, how many packets have been added, and the record info of the most
 * recent packet (a completed message takes its time, endpoint and direction from its final packet).
 */
struct MessageInProgress
{
    std::vector<uint8_t> bytes;
    uint64_t firstPacket { 0 };
    uint32_t packetCount { 0 };
    RecordInfo last;
    std::array<uint32_t, 3> meta {};

    void begin (const Packet& p)
    {
        bytes.clear ();
        firstPacket = p.sequence;
        packetCount = 0;
        meta        = {};
        add (p);
    }

    void add (const Packet& p)
    {
        ++packetCount;
        last = p;
    }

    /// Builds the message to emit; its payload views \c bytes.
    scope::Message toMessage (MessageType type, int group, bool incomplete = false) const
    {
        scope::Message m { type, group, bytes };
        static_cast<RecordInfo&> (m) = last;
        m.sequence                   = 0;
        m.incomplete                 = incomplete;
        m.meta                       = meta;
        m.firstPacket                = firstPacket;
        m.packetCount                = packetCount;
        return m;
    }
};

} // namespace scope
