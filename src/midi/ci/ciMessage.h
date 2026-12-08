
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
#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "midi/message/message.h"

namespace scope
{

namespace CiDeviceId
{
constexpr int group         = 0x7E;
constexpr int functionBlock = 0x7F;
/// True for a channel's address (0x00 to 0x0F), not a group's or the function block's.
constexpr bool isChannel (int deviceId) { return deviceId >= 0 && deviceId <= 0x0F; }
} // namespace CiDeviceId

namespace CiType
{
constexpr int profileInquiry             = 0x20;
constexpr int profileInquiryReply        = 0x21;
constexpr int profileSetOn               = 0x22;
constexpr int profileSetOff              = 0x23;
constexpr int profileEnabled             = 0x24;
constexpr int profileDisabled            = 0x25;
constexpr int profileAdded               = 0x26;
constexpr int profileRemoved             = 0x27;
constexpr int profileDetailsInquiry      = 0x28;
constexpr int profileDetailsInquiryReply = 0x29;
constexpr int profileSpecificData        = 0x2F;
constexpr int peCapabilitiesInquiry      = 0x30;
constexpr int peCapabilitiesReply        = 0x31;
constexpr int peGetPropertyDataInquiry   = 0x34;
constexpr int peGetPropertyDataReply     = 0x35;
constexpr int peSetPropertyDataInquiry   = 0x36;
constexpr int peSetPropertyDataReply     = 0x37;
constexpr int peSubscriptionInquiry      = 0x38;
constexpr int peSubscriptionReply        = 0x39;
constexpr int peNotify                   = 0x3F; // deprecated in MIDI-CI 1.2; ACK / NAK replace it
constexpr int piCapabilitiesInquiry      = 0x40;
constexpr int piCapabilitiesReply        = 0x41;
constexpr int piMessageReportInquiry     = 0x42;
constexpr int piMessageReportReply       = 0x43;
constexpr int piMessageReportEnd         = 0x44;
constexpr int discoveryInquiry           = 0x70;
constexpr int discoveryReply             = 0x71;
constexpr int endpointInquiry            = 0x72;
constexpr int endpointReply              = 0x73;
constexpr int ack                        = 0x7D;
constexpr int invalidateMuid             = 0x7E;
constexpr int nak                        = 0x7F;
} // namespace CiType

namespace CiAckStatus
{
constexpr int ack         = 0x00;
constexpr int timeout     = 0x10; // status data = wait time in 100 ms units
constexpr int flowControl = 0x11;
} // namespace CiAckStatus

namespace CiNakStatus
{
constexpr int nak                 = 0x00;
constexpr int messageNotSupported = 0x01;
constexpr int versionNotSupported = 0x02;
constexpr int channelNotInUse     = 0x03;
constexpr int profileNotSupported = 0x04;
constexpr int flowControlResend   = 0x12;
constexpr int responderTerminates = 0x20;
constexpr int retryError          = 0x40;
constexpr int malformed           = 0x41;
constexpr int timeout             = 0x42;
constexpr int busy                = 0x43; // status data = wait time in 100 ms units
} // namespace CiNakStatus

namespace CiCategory
{
constexpr int protocolNegotiation  = 0x02;
constexpr int profileConfiguration = 0x04;
constexpr int propertyExchange     = 0x08;
constexpr int processInquiry       = 0x10;
} // namespace CiCategory

constexpr int ciBroadcastMuid       = 0x0FFFFFFF;
constexpr int ciMessageFormatMin    = 0x01; // format 0 is not allowed
constexpr int ciMessageFormatLatest = 0x02; // the highest format implemented here
constexpr int ciSubId               = 0x0D;
constexpr size_t ciHeaderSize       = 13;

/// The five bytes that identify a MIDI-CI Profile.
struct ProfileId
{
    uint8_t byte1 { 0 };
    uint8_t byte2 { 0 };
    uint8_t byte3 { 0 };
    uint8_t byte4 { 0 };
    uint8_t byte5 { 0 };

    bool isStandardDefined () const { return byte1 == 0x7E; }
    bool operator== (const ProfileId&) const = default;
};

/**
 * @brief Serializes a MIDI-CI message: the 13-byte common header, then fields appended in wire order.
 *
 * Multi-byte numbers are written as 7-bit bytes, least significant first.
 */
class CiWriter
{
public:
    CiWriter (int ciType, int format, int sourceMuid, int destMuid, int deviceId = CiDeviceId::functionBlock)
    {
        u7 (0x7E);
        u7 (deviceId);
        u7 (ciSubId);
        u7 (ciType);
        u7 (std::max (format, ciMessageFormatMin));
        u28 (sourceMuid);
        u28 (destMuid);
    }

    CiWriter& u7 (int v)
    {
        out.push_back (static_cast<uint8_t> (v & 0x7F));
        return *this;
    }
    CiWriter& u14 (int v) { return u7 (v).u7 (v >> 7); }
    CiWriter& u28 (int v) { return u14 (v).u14 (v >> 14); }
    CiWriter& bytes (std::span<const uint8_t> b)
    {
        out.insert (out.end (), b.begin (), b.end ());
        return *this;
    }
    CiWriter& text (std::string_view s)
    {
        return bytes ({ reinterpret_cast<const uint8_t*> (s.data ()), s.size () });
    }
    CiWriter& profile (const ProfileId& p) { return u7 (p.byte1).u7 (p.byte2).u7 (p.byte3).u7 (p.byte4).u7 (p.byte5); }

    std::vector<uint8_t> take () { return std::move (out); }

private:
    std::vector<uint8_t> out;
};

/**
 * @brief A MIDI-CI message: a view over a universal sysex payload whose sub-ID 1 is MIDI-CI.
 *
 * Layout of the common header:
 *   [0]     0x7E universal non-realtime
 *   [1]     device ID
 *   [2]     0x0D MIDI-CI
 *   [3]     CI message type (sub-ID 2)
 *   [4]     message format version
 *   [5..8]  source MUID, LSB first
 *   [9..12] destination MUID, LSB first
 *
 * Getters read on demand and return 0 (or an empty span) for fields past the end of a short message.
 */
struct CiMessage : public Message
{
    explicit CiMessage (const Message& m)
    : Message (m)
    {
    }

    static bool isCi (std::span<const uint8_t> bytes)
    {
        return bytes.size () >= ciHeaderSize && bytes[0] == 0x7E && bytes[2] == ciSubId;
    }

    int deviceId () const { return u7 (1); }
    int ciType () const { return u7 (3); }
    int messageFormat () const { return u7 (4); }
    int sourceMuid () const { return u28 (5); }
    int destMuid () const { return u28 (9); }
    bool isBroadcast () const { return destMuid () == ciBroadcastMuid; }

protected:
    bool has (size_t count) const { return payload.size () >= count; }
    int u7 (size_t i) const { return i < payload.size () ? payload[i] : 0; }
    int u14 (size_t i) const { return u7 (i) | (u7 (i + 1) << 7); }
    int u28 (size_t i) const { return u14 (i) | (u14 (i + 2) << 14); }
    /// Up to \c count bytes from \c offset, clamped to the payload.
    std::span<const uint8_t> bytesAt (size_t offset, size_t count) const
    {
        if (offset >= payload.size ())
            return {};
        return payload.subspan (offset, std::min (count, payload.size () - offset));
    }
    ProfileId profileAt (size_t i) const
    {
        return { static_cast<uint8_t> (u7 (i)), static_cast<uint8_t> (u7 (i + 1)), static_cast<uint8_t> (u7 (i + 2)),
                 static_cast<uint8_t> (u7 (i + 3)), static_cast<uint8_t> (u7 (i + 4)) };
    }
    /// The bytes of the given span that are printable ASCII (and, if \c allowLineFeed, line feeds).
    static std::string printable (std::span<const uint8_t> b, bool allowLineFeed = false)
    {
        std::string s;
        for (auto c : b)
            if ((c >= 0x20 && c <= 0x7E) || (allowLineFeed && c == 0x0A))
                s += static_cast<char> (c);
        return s;
    }
};

} // namespace scope
