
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

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "midi/packet.h"

namespace scope
{

/// The kinds of message that are assembled from (or split into) packets.
enum class MessageType : uint8_t
{
    sysex7,
    sysex8,
    mixedDataSet,
    flexDataText,
    streamText,
    ci,
    /// A Property Exchange message joined from its MIDI-CI chunks (see PeMessage).
    propertyExchange,
};

/**
 * @brief A complete higher-level message that spans one or more packets.
 *
 * The payload is the message's bytes without packet framing (for sysex, without F0/F7). A Message does not own
 * its payload: it views bytes held by the capture log's payload store, an assembler's buffer, or a caller's
 * vector, so it is only valid while those bytes are. Typed views (Sysex8Message, CiDiscoveryInquiry...)
 * derive from Message and decode their fields from the payload and the \c meta words on demand.
 */
struct Message : public RecordInfo
{
    MessageType type { MessageType::sysex7 };
    /// Zero-based group.
    int group { 0 };
    /// True if the message's packets stopped arriving before its end; the payload is what did arrive.
    bool incomplete { false };
    /// Type-specific header fields that are not part of the payload (stream ID, MDS header, text status...).
    std::array<uint32_t, 3> meta {};
    std::span<const uint8_t> payload;
    /// Sequence number of the first packet of this message in the capture log, and how many packets it spans.
    uint64_t firstPacket { 0 };
    uint32_t packetCount { 0 };

    Message () = default;
    Message (MessageType theType, int theGroup, std::span<const uint8_t> thePayload)
    : type { theType }
    , group { theGroup }
    , payload { thePayload }
    {
    }

    int userGroup () const { return group + 1; }
    size_t size () const { return payload.size (); }
    uint8_t operator[] (size_t index) const { return payload[index]; }
};

/// A 7-bit system exclusive message, payload without F0/F7.
struct Sysex7Message : public Message
{
    explicit Sysex7Message (const Message& m)
    : Message (m)
    {
    }
    Sysex7Message (int theGroup, std::span<const uint8_t> bytes)
    : Message (MessageType::sysex7, theGroup, bytes)
    {
    }
};

/// An 8-bit system exclusive message on one stream.
struct Sysex8Message : public Message
{
    explicit Sysex8Message (const Message& m)
    : Message (m)
    {
    }
    Sysex8Message (int theGroup, int theStreamId, std::span<const uint8_t> bytes)
    : Message (MessageType::sysex8, theGroup, bytes)
    {
        meta[0] = static_cast<uint32_t> (theStreamId);
    }

    int streamId () const { return static_cast<int> (meta[0] & 0xFF); }
};

/// A Mixed Data Set: header fields plus the joined payload chunks.
struct MixedDataSetMessage : public Message
{
    explicit MixedDataSetMessage (const Message& m)
    : Message (m)
    {
    }
    MixedDataSetMessage (int theGroup, int theMdsId, int theManufacturerId, int theDeviceId, int theSubId1,
                         int theSubId2, int theNumChunks, std::span<const uint8_t> bytes)
    : Message (MessageType::mixedDataSet, theGroup, bytes)
    {
        meta[0] = (static_cast<uint32_t> (theNumChunks & 0xFFFF) << 16) | static_cast<uint32_t> (theMdsId & 0xF);
        meta[1] = (static_cast<uint32_t> (theManufacturerId & 0xFFFF) << 16)
                  | static_cast<uint32_t> (theDeviceId & 0xFFFF);
        meta[2] = (static_cast<uint32_t> (theSubId1 & 0xFFFF) << 16) | static_cast<uint32_t> (theSubId2 & 0xFFFF);
    }

    int mdsId () const { return static_cast<int> (meta[0] & 0xF); }
    /// How many chunks the payload was joined from.
    int numChunks () const { return static_cast<int> (meta[0] >> 16); }
    int manufacturerId () const { return static_cast<int> (meta[1] >> 16); }
    int deviceId () const { return static_cast<int> (meta[1] & 0xFFFF); }
    int subId1 () const { return static_cast<int> (meta[2] >> 16); }
    int subId2 () const { return static_cast<int> (meta[2] & 0xFFFF); }
};

/**
 * @brief Text carried by flex data (metadata / performance text) or stream messages (endpoint name, product
 * instance ID, function block name). The payload is UTF-8 without a terminator.
 */
struct TextMessage : public Message
{
    explicit TextMessage (const Message& m)
    : Message (m)
    {
    }

    /// Flex data text.
    TextMessage (int theGroup, int theChannel, int theAddress, int theStatusBank, int theStatus,
                 std::span<const uint8_t> utf8)
    : Message (MessageType::flexDataText, theGroup, utf8)
    {
        meta[0] = (static_cast<uint32_t> (theStatusBank & 0xFF) << 16) | static_cast<uint32_t> (theStatus & 0x3FF);
        meta[1] = (static_cast<uint32_t> (theAddress & 0x3) << 8) | static_cast<uint32_t> (theChannel & 0xF);
    }

    /// Stream text.
    TextMessage (int theStatus, int theFunctionBlockNumber, std::span<const uint8_t> utf8)
    : Message (MessageType::streamText, 0, utf8)
    {
        meta[0] = static_cast<uint32_t> (theStatus & 0x3FF);
        meta[2] = static_cast<uint32_t> (theFunctionBlockNumber & 0xFF);
    }

    bool isFlexData () const { return type == MessageType::flexDataText; }
    int statusBank () const { return static_cast<int> ((meta[0] >> 16) & 0xFF); }
    int status () const { return static_cast<int> (meta[0] & 0x3FF); }
    int channel () const { return static_cast<int> (meta[1] & 0xF); }
    int userChannel () const { return channel () + 1; }
    int address () const { return static_cast<int> ((meta[1] >> 8) & 0x3); }
    int functionBlockNumber () const { return static_cast<int> (meta[2] & 0xFF); }

    std::string_view text () const
    {
        return { reinterpret_cast<const char*> (payload.data ()), payload.size () };
    }
};

} // namespace scope
