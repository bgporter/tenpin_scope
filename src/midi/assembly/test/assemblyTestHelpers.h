// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <vector>

#include "midi/assembly/assembler.h"

/// A message emitted by an assembler, with a copy of its payload (which is only valid during the callback).
struct CollectedMessage
{
    scope::Message message;
    std::vector<uint8_t> bytes;
};

/// Feeds packets to an assembler with consecutive sequence numbers and collects what it emits.
template <typename Assembler>
std::vector<CollectedMessage> assemble (Assembler& assembler, const std::vector<scope::Packet>& packets,
                                        uint64_t firstSeq = 1)
{
    std::vector<CollectedMessage> out;
    uint64_t seq = firstSeq;
    for (auto p : packets)
    {
        p.sequence = seq++;
        assembler.process (p, [&] (const scope::Message& m)
                           { out.push_back ({ m, { m.payload.begin (), m.payload.end () } }); });
    }
    return out;
}

template <typename Assembler>
std::vector<CollectedMessage> assemble (const std::vector<scope::Packet>& packets, uint64_t firstSeq = 1)
{
    Assembler assembler;
    return assemble (assembler, packets, firstSeq);
}

template <typename T> std::vector<scope::Packet> asPackets (const std::vector<T>& typed)
{
    return { typed.begin (), typed.end () };
}

inline std::vector<uint8_t> bytesFrom (const std::string& s)
{
    return { s.begin (), s.end () };
}
