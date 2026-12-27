// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <JuceHeader.h>

#include "captureLog.h"

#include <algorithm>
#include <cstring>

namespace scope
{

CaptureLog::Record& CaptureLog::appendRecord (const RecordInfo& info, RecordKind kind)
{
    auto& r         = records.emplace_back ();
    r.timestamp     = info.timestamp;
    r.endpointIndex = static_cast<int16_t> (info.endpointIndex);
    r.direction     = info.direction;
    r.kind          = kind;
    return r;
}

uint64_t CaptureLog::append (const Packet& packet)
{
    auto& r = appendRecord (packet, RecordKind::packet);
    r.words = packet.words ();
    return endSequence () - 1;
}

uint64_t CaptureLog::append (const Message& m)
{
    const auto seq = endSequence ();
    auto& r        = appendRecord (m, RecordKind::message);
    r.messageType  = m.type;
    r.group        = static_cast<uint8_t> (m.group);
    r.incomplete   = m.incomplete;
    r.message.data = storePayload (m.payload, seq);
    r.message.size = static_cast<uint32_t> (m.payload.size ());
    r.message.firstPacketOffset =
        m.packetCount > 0 ? static_cast<int32_t> (static_cast<int64_t> (m.firstPacket) - static_cast<int64_t> (seq))
                          : 0;
    r.message.packetCount = m.packetCount;
    r.message.meta        = m.meta;
    return seq;
}

Packet CaptureLog::packet (uint64_t seq) const
{
    const auto& r = at (seq);
    jassert (r.kind == RecordKind::packet);
    Packet p { r.words };
    p.timestamp     = r.timestamp;
    p.endpointIndex = r.endpointIndex;
    p.direction     = r.direction;
    p.sequence      = seq;
    return p;
}

Message CaptureLog::message (uint64_t seq) const
{
    const auto& r = at (seq);
    jassert (r.kind == RecordKind::message);
    Message m { r.messageType, r.group, { r.message.data, r.message.size } };
    m.timestamp     = r.timestamp;
    m.endpointIndex = r.endpointIndex;
    m.direction     = r.direction;
    m.sequence      = seq;
    m.incomplete    = r.incomplete;
    m.meta          = r.message.meta;
    m.packetCount   = r.message.packetCount;
    m.firstPacket   = r.message.packetCount > 0
                          ? static_cast<uint64_t> (static_cast<int64_t> (seq) + r.message.firstPacketOffset)
                          : 0;
    return m;
}

const uint8_t* CaptureLog::storePayload (std::span<const uint8_t> bytes, uint64_t seq)
{
    if (bytes.empty ())
        return nullptr;

    uint8_t* stored = nullptr;
    if (bytes.size () > payloadChunkSize)
    {
        // too big to share a chunk: it gets one of its own, and the current chunk keeps filling
        stored = payloadChunks.emplace_back (std::make_unique<uint8_t[]> (bytes.size ()), seq).bytes.get ();
    }
    else
    {
        if (currentChunk == nullptr || chunkUsed + bytes.size () > payloadChunkSize)
        {
            currentChunk = payloadChunks.emplace_back (std::make_unique<uint8_t[]> (payloadChunkSize), seq).bytes.get ();
            chunkUsed    = 0;
        }
        const auto current = std::find_if (payloadChunks.rbegin (), payloadChunks.rend (),
                                           [this] (const PayloadChunk& c) { return c.bytes.get () == currentChunk; });
        current->lastSequence = seq;
        stored                = currentChunk + chunkUsed;
        chunkUsed += bytes.size ();
    }
    std::memcpy (stored, bytes.data (), bytes.size ());
    return stored;
}

void CaptureLog::setInterpretation (uint64_t seq, const Interpretation& interpretation)
{
    if (contains (seq))
        interpretations.insert_or_assign (seq, interpretation);
}

void CaptureLog::addSpecProblems (uint64_t seq, const SpecProblems& found)
{
    if (found.empty () || !contains (seq))
        return;
    auto& kept = keptProblems[seq];
    kept.insert (kept.end (), found.begin (), found.end ());
}

SpecProblems CaptureLog::specProblems (uint64_t seq) const
{
    const auto it = keptProblems.find (seq);
    return it == keptProblems.end () ? SpecProblems {} : it->second;
}

std::optional<Interpretation> CaptureLog::interpretation (uint64_t seq) const
{
    const auto it = interpretations.find (seq);
    return it == interpretations.end () ? std::nullopt : std::optional<Interpretation> { it->second };
}

void CaptureLog::dropBefore (uint64_t sequence)
{
    const auto end = std::min (sequence, endSequence ());
    if (end <= firstSeq)
        return;
    for (; firstSeq < end; ++firstSeq)
    {
        records.pop_front ();
        interpretations.erase (firstSeq);
        keptProblems.erase (firstSeq);
    }
    dropped = true;
    std::erase_if (payloadChunks,
                   [this] (const PayloadChunk& chunk)
                   {
                       if (chunk.lastSequence >= firstSeq)
                           return false;
                       if (chunk.bytes.get () == currentChunk)
                           currentChunk = nullptr;
                       return true;
                   });
}

void CaptureLog::clear ()
{
    dropped  = false;
    firstSeq = endSequence ();
    records.clear ();
    interpretations.clear ();
    keptProblems.clear ();
    payloadChunks.clear ();
    currentChunk = nullptr;
    chunkUsed    = 0;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ump/channelVoice2.h"
#include "test/test_CaptureLog.inl"
#endif
