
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

#include <algorithm>
#include <span>
#include <tuple>
#include <vector>

#include "midi/packet.h"
#include "midi/midiTypes.h"

namespace scope
{

/// Values for numBytes in a Sysex8 End packet that carries no data, per UMP 7.8.
enum class Sysex8EndType
{
    valid   = 0x1,
    unknown = 0xF,
};

/// UMP message type 0x5 with status 0-3: one packet of an 8-bit system exclusive message.
struct Sysex8 : public Packet
{
    static constexpr int maxDataBytes = 13;

    explicit Sysex8 (const Packet& p)
    : Packet (p)
    {
    }

    /// Takes up to 13 bytes. numBytes counts the stream ID as well, so it is one more than the data count.
    Sysex8 (MidiGroup theGroup, SysexStatus theStatus, int theStreamId, std::span<const uint8_t> bytes)
    : Sysex8 (theGroup, theStatus, theStreamId)
    {
        const auto n = std::min<int> (static_cast<int> (bytes.size ()), maxDataBytes);
        for (int i = 0; i < n; ++i)
            byte (3 + i, bytes[static_cast<size_t> (i)]);
        numBytes (n + 1);
    }

    /// An End packet with no data, signalling a valid or unknown end of message.
    Sysex8 (MidiGroup theGroup, int theStreamId, Sysex8EndType endType)
    : Sysex8 (theGroup, SysexStatus::end, theStreamId)
    {
        numBytes (static_cast<int> (endType));
    }

    SCOPE_FIELD (SysexStatus, status, 0, 4, 20)
    SCOPE_FIELD (int, numBytes, 0, 4, 16)
    SCOPE_FIELD (int, streamId, 0, 8, 8)

    /// Data byte \c index (0-12).
    int operator[] (int index) const { return byte (3 + index); }

private:
    Sysex8 (MidiGroup theGroup, SysexStatus theStatus, int theStreamId)
    {
        messageType (MessageTypes::sysex8);
        userGroup (theGroup);
        status (theStatus);
        streamId (theStreamId);
    }
};

/// Splits a payload into Sysex8 Complete, or Start / Continue... / End packets on one stream.
inline std::vector<Sysex8> makeSysex8Packets (MidiGroup group, int streamId, std::span<const uint8_t> data)
{
    std::vector<Sysex8> packets;
    if (data.size () <= Sysex8::maxDataBytes)
    {
        packets.emplace_back (group, SysexStatus::complete, streamId, data);
        return packets;
    }
    packets.emplace_back (group, SysexStatus::start, streamId, data.first (Sysex8::maxDataBytes));
    data = data.subspan (Sysex8::maxDataBytes);
    while (data.size () > Sysex8::maxDataBytes)
    {
        packets.emplace_back (group, SysexStatus::continue_, streamId, data.first (Sysex8::maxDataBytes));
        data = data.subspan (Sysex8::maxDataBytes);
    }
    packets.emplace_back (group, SysexStatus::end, streamId, data);
    return packets;
}

/**
 * @brief Convert a 1 or 3 byte manufacturer ID into the 16-bit format used by Mixed Data Set messages, see
 * section 7.10 of M2-104, the UMP & MIDI 2 protocol spec.
 */
inline int mfrIdToMdsFormat (MidiByte id1, MidiByte id2 = 0, MidiByte id3 = 0)
{
    if (id1 == 0x00)
        return static_cast<int> (0x8000 | (id2 << 8) | id3);
    return id1;
}

/// Convert a 16-bit Mixed Data Set manufacturer ID into the 1 or 3 byte format used by MIDI messages.
inline std::tuple<MidiByte, MidiByte, MidiByte> mdsFormatToMfrId (int mdsId)
{
    if ((mdsId & 0x8000) != 0)
        return { MidiByte { 0x00 }, MidiByte { (mdsId >> 8) & 0x7F }, MidiByte { mdsId & 0x7F } };
    return { MidiByte { mdsId & 0x7F }, MidiByte { 0 }, MidiByte { 0 } };
}

/// UMP message type 0x5, status 0x8: the header chunk of a Mixed Data Set.
struct MixedDataSetHeader : public Packet
{
    explicit MixedDataSetHeader (const Packet& p)
    : Packet (p)
    {
    }

    MixedDataSetHeader (MidiGroup theGroup, int theMdsId, int theNumValidBytes, int theNumChunks,
                        int theChunkNumber, int theManufacturerId, int theDeviceId, int theSubId1, int theSubId2)
    {
        messageType (MessageTypes::sysex8);
        userGroup (theGroup);
        status (SysexStatus::mdsHeader);
        mdsId (theMdsId);
        numValidBytes (theNumValidBytes);
        numChunks (theNumChunks);
        chunkNumber (theChunkNumber);
        manufacturerId (theManufacturerId);
        deviceId (theDeviceId);
        subId1 (theSubId1);
        subId2 (theSubId2);
    }

    SCOPE_FIELD (SysexStatus, status, 0, 4, 20)
    SCOPE_FIELD (int, mdsId, 0, 4, 16)
    SCOPE_FIELD (int, numValidBytes, 0, 16, 0)
    SCOPE_FIELD (int, numChunks, 1, 16, 16)
    SCOPE_FIELD (int, chunkNumber, 1, 16, 0)
    SCOPE_FIELD (int, manufacturerId, 2, 16, 16)
    SCOPE_FIELD (int, deviceId, 2, 16, 0)
    SCOPE_FIELD (int, subId1, 3, 16, 16)
    SCOPE_FIELD (int, subId2, 3, 16, 0)
};

/// UMP message type 0x5, status 0x9: a payload chunk of a Mixed Data Set (up to 14 bytes).
struct MixedDataSetPayload : public Packet
{
    static constexpr int maxDataBytes = 14;

    explicit MixedDataSetPayload (const Packet& p)
    : Packet (p)
    {
    }

    MixedDataSetPayload (MidiGroup theGroup, int theMdsId, std::span<const uint8_t> bytes)
    {
        messageType (MessageTypes::sysex8);
        userGroup (theGroup);
        status (SysexStatus::mdsPayload);
        mdsId (theMdsId);
        const auto n = std::min<int> (static_cast<int> (bytes.size ()), maxDataBytes);
        for (int i = 0; i < n; ++i)
            byte (2 + i, bytes[static_cast<size_t> (i)]);
    }

    SCOPE_FIELD (SysexStatus, status, 0, 4, 20)
    SCOPE_FIELD (int, mdsId, 0, 4, 16)

    /// Data byte \c index (0-13).
    int operator[] (int index) const { return byte (2 + index); }
};

/// Splits a payload into one Mixed Data Set header followed by its payload packets.
inline std::vector<Packet> makeMixedDataSetPackets (MidiGroup group, int mdsId, int manufacturerId, int deviceId,
                                                    int subId1, int subId2, std::span<const uint8_t> data)
{
    std::vector<Packet> packets;
    const int numPayloads = (static_cast<int> (data.size ()) + MixedDataSetPayload::maxDataBytes - 1)
                            / MixedDataSetPayload::maxDataBytes;
    packets.push_back (MixedDataSetHeader (group, mdsId, static_cast<int> (data.size ()), numPayloads, 1,
                                           manufacturerId, deviceId, subId1, subId2));
    while (!data.empty ())
    {
        auto chunk = data.first (std::min<size_t> (data.size (), MixedDataSetPayload::maxDataBytes));
        packets.push_back (MixedDataSetPayload (group, mdsId, chunk));
        data = data.subspan (chunk.size ());
    }
    return packets;
}

} // namespace scope
