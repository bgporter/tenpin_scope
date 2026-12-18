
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

/// What each UMP of a Mixed Data Set chunk, its Header too, counts toward the chunk's valid byte count (M2-104 7.9).
inline constexpr int mixedDataSetPacketBytes = 16;

/// UMP message type 0x5, status 0x8: the Header UMP that starts a chunk of a Mixed Data Set.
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

/// UMP message type 0x5, status 0x9: a Payload UMP of a Mixed Data Set chunk (up to 14 data bytes).
struct MixedDataSetPayload : public Packet
{
    static constexpr int maxDataBytes = 14;
    /// The bytes of a Payload UMP that are counted but carry no data.
    static constexpr int prefixBytes = mixedDataSetPacketBytes - maxDataBytes;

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

/**
 * @brief Splits data into the packets of a Mixed Data Set: one or more chunks, each a Header followed by the
 * Payload UMPs that carry its part of the data (M2-104 7.9). A chunk takes as much as its 16 bit valid byte count
 * allows.
 */
inline std::vector<Packet> makeMixedDataSetPackets (MidiGroup group, int mdsId, int manufacturerId, int deviceId,
                                                    int subId1, int subId2, std::span<const uint8_t> data)
{
    using Payload = MixedDataSetPayload;
    // what 65535 valid bytes leave for data after the Header, the last Payload UMP being part full
    constexpr int afterHeader    = 0xFFFF - mixedDataSetPacketBytes;
    constexpr size_t maxInAChunk = afterHeader / mixedDataSetPacketBytes * Payload::maxDataBytes
                                   + afterHeader % mixedDataSetPacketBytes - Payload::prefixBytes;
    // no data is still one chunk, a Header alone
    const int numChunks = data.empty () ? 1 : static_cast<int> ((data.size () + maxInAChunk - 1) / maxInAChunk);

    std::vector<Packet> packets;
    for (int chunk = 1; chunk <= numChunks; ++chunk)
    {
        auto part = data.first (std::min (data.size (), maxInAChunk));
        data      = data.subspan (part.size ());

        const int numPayloads = (static_cast<int> (part.size ()) + Payload::maxDataBytes - 1) / Payload::maxDataBytes;
        const int validBytes  = mixedDataSetPacketBytes + numPayloads * Payload::prefixBytes
                               + static_cast<int> (part.size ());
        packets.push_back (MixedDataSetHeader (group, mdsId, validBytes, numChunks, chunk, manufacturerId, deviceId,
                                               subId1, subId2));
        while (!part.empty ())
        {
            const auto bytes = part.first (std::min<size_t> (part.size (), Payload::maxDataBytes));
            packets.push_back (Payload (group, mdsId, bytes));
            part = part.subspan (bytes.size ());
        }
    }
    return packets;
}

} // namespace scope
