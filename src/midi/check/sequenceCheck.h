// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <map>
#include <optional>
#include <tuple>

#include <JuceHeader.h>

#include "midi/check/specProblem.h"
#include "midi/message/message.h"

namespace scope
{

/**
 * @brief Spec problems that take more than one packet to see, in one endpoint's received traffic: a message continued
 * or ended that was never started, one started again before its end, a SysEx 7 message with something else in it
 * (M2-104), Mixed Data Set chunks that are missing or have the wrong Payload UMPs (M2-104 7.9), and Property Exchange
 * chunks that are missing or out of order (M2-101 8.3).
 *
 * It follows which messages are open, apart from the assemblers, so that it can be told when packets were lost. After
 * that it blames nothing on a message until it has seen where one starts or ends. There is no timeout: a message is
 * known to have no end only when another takes its place.
 */
class SequenceCheck
{
public:
    /// What hearing a packet shows.
    struct Finding
    {
        /// What is wrong with the packet.
        SpecProblems problems;
        /// Set if it leaves an earlier message without an end: what is wrong with whatever was kept of that one.
        std::optional<SpecProblem> unfinished;
    };

    Finding hear (const Packet& packet);
    /// For a MIDI-CI message received: what is wrong with it as a chunk of a Property Exchange message.
    SpecProblems hear (const Message& ci);
    /// Packets were not recorded, so what is open is no longer known.
    void missed ();

private:
    enum class Open
    {
        unknown,
        no,
        yes,
        /// A SysEx 7 message that something else was sent in, which ends it (M2-104 7.7.1); it is still joined.
        interrupted
    };

    struct Chunks
    {
        Open open { Open::no };
        int last { 0 };
        int total { 0 };
        /// A chunk was missing, or the request was ended: what is left of the message is not judged.
        bool ignored { false };
    };

    /// A Mixed Data Set, as far as its latest chunk.
    struct DataSet
    {
        Open open { Open::no };
        int chunkNumber { 0 };
        int numChunks { 0 };
        /// How many of that chunk's valid bytes are still to come in Payload UMPs.
        int bytesDue { 0 };
        /// Something was already wrong: what is left of the data set is not judged.
        bool ignored { false };
    };

    void hearHeader (const Packet& packet, Finding& found);
    void hearPayload (const Packet& packet, Finding& found);
    DataSet& dataSetOf (int group, int mdsId);
    /// Closes a data set whose last chunk is all in.
    static void closeIfWhole (DataSet& set);
    /// A part of a message: \c format 0 complete, 1 start, 2 continue, 3 end.
    static void part (Open& open, int format, const char* section, Finding& found);
    template <typename Map> Open& openIn (Map& map, const typename Map::key_type& key);
    /// Stops judging the Property Exchange messages of this request that \c matches accepts.
    template <typename Match> void end (const Message& ci, int requestId, Match matches);

    using ChunkKey = std::tuple<int, int, int, int>; // group, source MUID, CI type, request ID

    std::map<int, Open> sysex7;                              // group
    std::map<std::pair<int, int>, Open> sysex8;              // group, stream ID
    std::map<std::pair<int, int>, DataSet> dataSets;         // group, MDS ID
    std::map<std::tuple<int, int, int, int>, Open> flexText; // group, channel, bank, status
    std::map<std::pair<int, int>, Open> streamText;          // status, Function Block
    std::map<ChunkKey, Chunks> chunks;
    /// True once packets have been lost: a message not seen since may be open.
    bool gapped { false };
};

/**
 * @brief The spec problems in the length of a joined message that no one packet shows: a Flex Data message of more
 * than 32 UMPs, or a name or Product Instance ID longer than M2-104 allows.
 */
SpecProblems assembledSpecProblems (const Message& message);

} // namespace scope
