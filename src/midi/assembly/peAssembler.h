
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

#include <map>
#include <tuple>

#include "assembler.h"
#include "midi/ci/peMessage.h"

namespace scope
{

/**
 * @brief Joins the MIDI-CI chunks of Property Exchange data messages (0x34-0x39, 0x3F) into PeMessages, for one
 * endpoint's received traffic.
 *
 * Chunks belong together when they share group, source MUID, CI type and request ID. A message is emitted when
 * its chunk number reaches the number of chunks (a count of 0, "unknown", is settled by the last chunk). A chunk
 * numbered 0 ends the message with the uncertain flag set. The message in progress is emitted with \c incomplete
 * set when a new chunk 1 arrives for its key, when a chunk number is skipped, when a NAK Terminate (0x20) or a
 * Notify with status 144 ends its request, or at cutOff (). Chunks with no chunk 1 seen are ignored; there is no
 * timeout.
 */
class PeAssembler
{
public:
    /// Takes one complete MIDI-CI message; other CI messages pass through (NAK and Notify may end a request).
    void process (const Message& ci, const EmitMessage& emit);
    /// Emits each message in progress as incomplete and forgets it: nothing more is added to it.
    void cutOff (const EmitMessage& emit);
    void reset () { inProgress.clear (); }

private:
    struct Key
    {
        int group;
        int sourceMuid;
        int ciType;
        int requestId;
        auto operator<=> (const Key&) const = default;
    };

    struct InProgress
    {
        PeAddress address;
        std::vector<uint8_t> header;
        std::vector<uint8_t> data;
        /// Number of the last chunk added; chunks are added in order, so this is also how many arrived.
        int lastChunk { 0 };
        uint64_t firstPacket { 0 };
        /// One past the last packet of the most recent chunk.
        uint64_t packetEnd { 0 };
        /// Time, endpoint and direction of the most recent chunk.
        RecordInfo last;
    };

    void processData (const Message& ci, const EmitMessage& emit);
    /// Ends (as incomplete) every message in progress for this request that \c matches accepts.
    template <typename Match> void terminate (const Message& ci, int requestId, Match matches, const EmitMessage& emit);
    static void emitMessage (const Key& key, const InProgress& ip, bool incomplete, bool uncertain,
                             const EmitMessage& emit);

    std::map<Key, InProgress> inProgress;
};

} // namespace scope
