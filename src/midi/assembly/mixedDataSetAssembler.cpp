// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
    auto it = inProgress.find (key);

    auto finish = [this, &emit, &key, &it] (bool incomplete)
    {
        emit (it->second.message.toMessage (MessageType::mixedDataSet, key.first, incomplete));
        inProgress.erase (it);
        it = inProgress.end ();
    };

    if (header.status () == SysexStatus::mdsHeader)
    {
        const int number = header.chunkNumber ();
        if (it != inProgress.end () && !it->second.goesOnWith (number))
            finish (true);

        const bool isFirst = it == inProgress.end ();
        if (isFirst)
        {
            if (number != 1)
                return;
            it = inProgress.try_emplace (key).first;
            it->second.message.begin (packet);
        }
        else
        {
            it->second.message.add (packet);
        }

        // same layout as MixedDataSetMessage's meta words; the IDs are the first Header's
        const MixedDataSetMessage layout { key.first, key.second, header.manufacturerId (), header.deviceId (),
                                           header.subId1 (), header.subId2 (), ++it->second.chunksJoined, {} };
        if (isFirst)
            it->second.message.meta = layout.meta;
        else
            it->second.message.meta[0] = layout.meta[0];
        it->second.chunkNumber = number;
        it->second.numChunks   = header.numChunks ();
        it->second.bytesDue    = header.numValidBytes () - mixedDataSetPacketBytes;
    }
    else if (header.status () == SysexStatus::mdsPayload && it != inProgress.end () && it->second.bytesDue > 0)
    {
        const MixedDataSetPayload payload { packet };
        it->second.message.add (packet);
        const int counted = std::min (it->second.bytesDue, mixedDataSetPacketBytes);
        it->second.bytesDue -= counted;
        for (int i = 0; i < counted - MixedDataSetPayload::prefixBytes; ++i)
            it->second.message.bytes.push_back (static_cast<uint8_t> (payload[i]));
    }
    else
    {
        return;
    }

    const auto& ip = it->second;
    // 0 is the number of a chunk that ends a set which may be bad (M2-104 7.9.1)
    const bool isLast = ip.chunkNumber == 0 || (ip.numChunks != 0 && ip.chunkNumber >= ip.numChunks);
    // bytes due are negative only for a valid byte count smaller than the Header
    if (ip.bytesDue < 0)
        finish (true);
    else if (ip.bytesDue == 0 && isLast)
        finish (ip.chunkNumber == 0 || ip.chunkNumber > ip.numChunks);
}

void MixedDataSetAssembler::cutOff (const EmitMessage& emit)
{
    for (const auto& [key, set] : inProgress)
        emit (set.message.toMessage (MessageType::mixedDataSet, key.first, true));
    inProgress.clear ();
}
} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex8.h"
#include "test/test_MixedDataSetAssembler.inl"
#endif
