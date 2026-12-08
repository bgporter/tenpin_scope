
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

#include "ciMessage.h"

namespace scope
{

/**
 * @brief Shared layout of CI ACK (0x7D) and NAK (0x7F):
 *   [13]     original transaction sub-ID 2 (the message type being answered)
 *   [14]     status code
 *   [15]     status data
 *   [16..20] details (5 bytes, meaning depends on the status)
 *   [21..22] message text length (LSB first)
 *   [23..]   message text (7-bit ASCII)
 */
struct CiAckNak : public CiMessage
{
    using CiMessage::CiMessage;
    using Details = std::array<uint8_t, 5>;

    int originalSubId () const { return u7 (13); }
    int statusCode () const { return u7 (14); }
    int statusData () const { return u7 (15); }
    int detail (int index) const { return index >= 0 && index < 5 ? u7 (16 + static_cast<size_t> (index)) : 0; }
    /// The message text, keeping printable ASCII and line feeds.
    std::string messageText () const
    {
        return has (23) ? printable (bytesAt (23, static_cast<size_t> (u14 (21))), true) : std::string {};
    }

protected:
    static std::vector<uint8_t> make (int ciType, int format, int sourceMuid, int destMuid, int originalSubId,
                                      int statusCode, int statusData, const Details& details, std::string_view text,
                                      int deviceId)
    {
        CiWriter w { ciType, format, sourceMuid, destMuid, deviceId };
        w.u7 (originalSubId).u7 (statusCode).u7 (statusData);
        for (auto d : details)
            w.u7 (d);
        return w.u14 (static_cast<int> (text.size ())).text (text).take ();
    }
};

struct CiAck : public CiAckNak
{
    using CiAckNak::CiAckNak;
    /// \c deviceId is the address it answers for: a channel, a group or the function block.
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int originalSubId, int statusCode,
                                      int statusData, const Details& details, std::string_view text,
                                      int deviceId = CiDeviceId::functionBlock)
    {
        return CiAckNak::make (CiType::ack, format, sourceMuid, destMuid, originalSubId, statusCode, statusData,
                               details, text, deviceId);
    }
};

struct CiNak : public CiAckNak
{
    using CiAckNak::CiAckNak;
    /// \c deviceId is the address it answers for: a channel, a group or the function block.
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int originalSubId, int statusCode,
                                      int statusData, const Details& details, std::string_view text,
                                      int deviceId = CiDeviceId::functionBlock)
    {
        return CiAckNak::make (CiType::nak, format, sourceMuid, destMuid, originalSubId, statusCode, statusData,
                               details, text, deviceId);
    }
};

/// CI Endpoint Inquiry (0x72): [13] status (0x00 = product instance ID).
struct CiEndpointInquiry : public CiMessage
{
    using CiMessage::CiMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int status)
    {
        return CiWriter { CiType::endpointInquiry, format, sourceMuid, destMuid }.u7 (status).take ();
    }
    int status () const { return u7 (13); }
};

/**
 * @brief CI Endpoint Reply (0x73):
 *   [13]     status
 *   [14..15] information length (LSB first)
 *   [16..]   information (for status 0, the product instance ID: ASCII 32-126, at most 42 bytes)
 */
struct CiEndpointReply : public CiMessage
{
    using CiMessage::CiMessage;
    static constexpr size_t maxProductInstanceIdLength = 42;

    /// Characters outside 32-126 are dropped and the ID is cut to maxProductInstanceIdLength.
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int status, std::string_view productId)
    {
        std::string id;
        for (auto c : productId)
            if (c >= 32 && c <= 126 && id.size () < maxProductInstanceIdLength)
                id += c;
        CiWriter w { CiType::endpointReply, format, sourceMuid, destMuid };
        return w.u7 (status).u14 (static_cast<int> (id.size ())).text (id).take ();
    }

    int status () const { return u7 (13); }
    std::string productInstanceId () const
    {
        return has (16) ? printable (bytesAt (16, static_cast<size_t> (u14 (14)))) : std::string {};
    }
};

/// CI Invalidate MUID (0x7E), sent to broadcast: [13..16] the MUID to invalidate (LSB first).
struct CiInvalidateMuid : public CiMessage
{
    using CiMessage::CiMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, int targetMuid)
    {
        return CiWriter { CiType::invalidateMuid, format, sourceMuid, ciBroadcastMuid }.u28 (targetMuid).take ();
    }
    int targetMuid () const { return u28 (13); }
};

} // namespace scope
