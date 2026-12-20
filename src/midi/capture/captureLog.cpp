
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

#include <JuceHeader.h>

#include "captureLog.h"

#include <cstring>

namespace scope
{

CaptureLog::Record& CaptureLog::appendRecord (const RecordInfo& info, RecordKind kind)
{
    if (records.empty ())
        onlyEndpoint = info.endpointIndex;
    else if (info.endpointIndex != onlyEndpoint)
        onlyEndpoint = -1;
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
    r.message.data = storePayload (m.payload);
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

const uint8_t* CaptureLog::storePayload (std::span<const uint8_t> bytes)
{
    if (bytes.empty ())
        return nullptr;

    uint8_t* stored = nullptr;
    if (bytes.size () > payloadChunkSize)
    {
        // too big to share a chunk: it gets one of its own, and the current chunk keeps filling
        stored = payloadChunks.emplace_back (std::make_unique<uint8_t[]> (bytes.size ())).get ();
    }
    else
    {
        if (currentChunk == nullptr || chunkUsed + bytes.size () > payloadChunkSize)
        {
            currentChunk = payloadChunks.emplace_back (std::make_unique<uint8_t[]> (payloadChunkSize)).get ();
            chunkUsed    = 0;
        }
        stored = currentChunk + chunkUsed;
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

void CaptureLog::clear ()
{
    onlyEndpoint = -1;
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
