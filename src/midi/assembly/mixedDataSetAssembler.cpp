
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

#include "mixedDataSetAssembler.h"

#include <algorithm>

#include "midi/ump/sysex8.h"

namespace scope
{
void MixedDataSetAssembler::process (const Packet& packet, const EmitMessage& emit)
{
    if (packet.messageType () != MessageTypes::sysex8)
        return;

    const MixedDataSetHeader header { packet };
    const Key key { header.group (), header.mdsId () };

    auto toMessage = [&key] (const InProgress& ip, bool incomplete)
    {
        return ip.message.toMessage (MessageType::mixedDataSet, key.first, incomplete);
    };

    if (header.status () == SysexStatus::mdsHeader)
    {
        if (auto it = inProgress.find (key); it != inProgress.end ())
        {
            emit (toMessage (it->second, true));
            inProgress.erase (it);
        }
        auto& ip = inProgress[key];
        ip.message.begin (packet);
        ip.numChunks      = header.numChunks ();
        ip.numValidBytes  = header.numValidBytes ();
        ip.chunksReceived = 0;
        // same layout as MixedDataSetMessage's meta words
        const MixedDataSetMessage layout { key.first, key.second, header.manufacturerId (), header.deviceId (),
                                           header.subId1 (), header.subId2 (), header.numChunks (), {} };
        ip.message.meta = layout.meta;
        return;
    }

    if (header.status () != SysexStatus::mdsPayload)
        return;

    auto it = inProgress.find (key);
    if (it == inProgress.end ())
        return;

    auto& ip = it->second;
    const MixedDataSetPayload payload { packet };
    ip.message.add (packet);
    ++ip.chunksReceived;
    const bool isLast = ip.chunksReceived >= ip.numChunks;
    // The final chunk carries only the remaining valid bytes; earlier chunks are full.
    const int count = isLast ? ip.numValidBytes - (ip.numChunks - 1) * MixedDataSetPayload::maxDataBytes
                             : MixedDataSetPayload::maxDataBytes;
    for (int i = 0; i < std::clamp (count, 0, MixedDataSetPayload::maxDataBytes); ++i)
        ip.message.bytes.push_back (static_cast<uint8_t> (payload[i]));

    if (isLast)
    {
        emit (toMessage (ip, false));
        inProgress.erase (it);
    }
}
} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex8.h"
#include "test/test_MixedDataSetAssembler.inl"
#endif
