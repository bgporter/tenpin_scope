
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

#include <deque>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include "midi/message/message.h"
#include "midi/check/specProblem.h"
#include "midi/profile/interpretation.h"

namespace scope
{

enum class RecordKind : uint8_t
{
    packet,
    message,
};

/**
 * @brief The single ordered store of every record (packet or message) in the current capture.
 *
 * Records are fixed-size and numbered with absolute sequence numbers that start at 1 and keep counting across
 * clear (), so a later capacity limit can drop old records without renumbering. A message's payload is copied
 * into a chunked payload store whose bytes never move, so message views stay valid until the log is cleared.
 *
 * Only the message thread writes to the log.
 */
class CaptureLog
{
public:
    /// Where a message record's payload lives, and the packets it was assembled from.
    struct MessageData
    {
        const uint8_t* data;
        uint32_t size;
        /// Packet range, relative to this record's sequence number (negative for RX, positive for TX).
        int32_t firstPacketOffset;
        uint32_t packetCount;
        std::array<uint32_t, 3> meta;
    };

    struct Record
    {
        double timestamp { 0 };
        int16_t endpointIndex { -1 };
        Direction direction { Direction::rx };
        RecordKind kind { RecordKind::packet };
        MessageType messageType { MessageType::sysex7 };
        uint8_t group { 0 };
        bool incomplete { false };

        union
        {
            std::array<uint32_t, 4> words;
            MessageData message;
        };
    };

    /// Appends a packet with its record info; returns its sequence number.
    uint64_t append (const Packet& packet);
    /// Appends a message, copying its payload; returns its sequence number.
    uint64_t append (const Message& message);

    bool empty () const { return records.empty (); }
    size_t size () const { return records.size (); }
    uint64_t firstSequence () const { return firstSeq; }
    /// One past the last sequence number in the log.
    uint64_t endSequence () const { return firstSeq + records.size (); }
    bool contains (uint64_t seq) const { return seq >= firstSeq && seq < endSequence (); }

    RecordKind kind (uint64_t seq) const { return at (seq).kind; }
    /// The index of the one endpoint every record came from or went to; -1 for no records, or more than one.
    int soleEndpoint () const { return onlyEndpoint; }
    /// The index of the endpoint the record at \c seq came from or went to.
    int endpointIndex (uint64_t seq) const { return at (seq).endpointIndex; }
    /// The packet at \c seq, which must be a packet record.
    Packet packet (uint64_t seq) const;
    /// The message at \c seq, which must be a message record. Its payload views the log's payload store.
    Message message (uint64_t seq) const;

    /// Keeps what an enabled profile made of the record at \c seq, which must be in the log. Only records that got
    /// one have an entry; it lives and goes with the record.
    void setInterpretation (uint64_t seq, const Interpretation& interpretation);
    /// What a profile made of the record at \c seq when it arrived; nothing if none did, or \c seq is not in the log.
    std::optional<Interpretation> interpretation (uint64_t seq) const;

    /// Keeps spec problems found in the record at \c seq, which must be in the log, by looking beyond it (see
    /// SequenceCheck): those one record shows are not stored.
    void addSpecProblems (uint64_t seq, const SpecProblems& found);
    /// Those kept for the record at \c seq.
    SpecProblems specProblems (uint64_t seq) const;

    /// Removes every record, payload, interpretation and problem. Sequence numbers carry on from where they were.
    void clear ();

private:
    const Record& at (uint64_t seq) const { return records[static_cast<size_t> (seq - firstSeq)]; }
    Record& appendRecord (const RecordInfo& info, RecordKind kind);
    const uint8_t* storePayload (std::span<const uint8_t> bytes);

    std::deque<Record> records;
    /// A side table, so records do not grow: keyed by sequence number.
    std::unordered_map<uint64_t, Interpretation> interpretations;
    std::unordered_map<uint64_t, SpecProblems> keptProblems;
    uint64_t firstSeq { 1 };
    int onlyEndpoint { -1 };

    static constexpr size_t payloadChunkSize = 64 * 1024;
    std::vector<std::unique_ptr<uint8_t[]>> payloadChunks;
    uint8_t* currentChunk { nullptr };
    size_t chunkUsed { 0 };
};

} // namespace scope
