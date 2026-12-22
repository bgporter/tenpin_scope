// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <map>
#include <utility>

#include "assembler.h"

namespace scope
{

/**
 * @brief Joins Mixed Data Set header and payload packets into MixedDataSetMessages, one in progress per group
 * and MDS ID (M2-104 7.9).
 *
 * A data set is one or more chunks, each a Header followed by the Payload UMPs its valid byte count calls for. A
 * message is emitted when the number of a chunk reaches the number of chunks (a count of 0, "unknown", is settled
 * by the last chunk). A chunk numbered 0 ends the set with \c incomplete set, its data not known to be good. So
 * do a chunk numbered past the number of chunks, a valid byte count too small to take in the Header, and a Header
 * that arrives before the chunk in progress has had all its Payload UMPs or that carries any number but the next or
 * 0; that last one starts a new message if it is chunk 1. Other chunks with no set in progress, and Payload UMPs
 * that no chunk calls for, are ignored.
 */
class MixedDataSetAssembler
{
public:
    void process (const Packet& packet, const EmitMessage& emit);
    /// Emits each data set in progress as incomplete and forgets it: nothing more is added to it.
    void cutOff (const EmitMessage& emit);
    void reset () { inProgress.clear (); }

private:
    struct InProgress
    {
        MessageInProgress message;
        /// Number of This Chunk and Number of Chunks, as the latest Header gave them.
        int chunkNumber { 0 };
        int numChunks { 0 };
        /// How many of that chunk's valid bytes are still to come in Payload UMPs.
        int bytesDue { 0 };
        /// How many chunks have gone into the message, which for a set kept without its end may not be what any
        /// Header declared.
        int chunksJoined { 0 };

        /// True if a Header with this Number of This Chunk goes on with the set: the next chunk, or one numbered 0,
        /// once the last has had all its Payload UMPs.
        bool goesOnWith (int number) const { return bytesDue == 0 && (number == chunkNumber + 1 || number == 0); }
    };
    using Key = std::pair<int, int>; // group, MDS ID
    std::map<Key, InProgress> inProgress;
};

} // namespace scope
