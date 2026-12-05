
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
 * @brief Shared layout of the PE Capabilities Inquiry (0x30) and Reply (0x31):
 *   [13] number of simultaneous requests supported
 *   [14] PE major version (format 2+)
 *   [15] PE minor version (format 2+)
 */
struct CiPeCapabilities : public CiMessage
{
    using CiMessage::CiMessage;
    int simultaneousRequests () const { return u7 (13); }
    bool hasVersion () const { return has (16); }
    int majorVersion () const { return hasVersion () ? u7 (14) : 0; }
    int minorVersion () const { return hasVersion () ? u7 (15) : 0; }

protected:
    static std::vector<uint8_t> make (int ciType, int format, int sourceMuid, int destMuid, int simultaneousRequests,
                                      int major, int minor)
    {
        CiWriter w { ciType, format, sourceMuid, destMuid };
        w.u7 (simultaneousRequests);
        if (format >= 2)
            w.u7 (major).u7 (minor);
        return w.take ();
    }
};

struct CiPeCapabilitiesInquiry : public CiPeCapabilities
{
    using CiPeCapabilities::CiPeCapabilities;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int simultaneousRequests, int major,
                                      int minor)
    {
        return CiPeCapabilities::make (CiType::peCapabilitiesInquiry, format, sourceMuid, destMuid,
                                       simultaneousRequests, major, minor);
    }
};

struct CiPeCapabilitiesReply : public CiPeCapabilities
{
    using CiPeCapabilities::CiPeCapabilities;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int simultaneousRequests, int major,
                                      int minor)
    {
        return CiPeCapabilities::make (CiType::peCapabilitiesReply, format, sourceMuid, destMuid,
                                       simultaneousRequests, major, minor);
    }
};

/**
 * @brief Shared layout of the PE data messages (0x34-0x39, 0x3F), with hl the header length:
 *   [13]             request ID
 *   [14..15]         header data length (LSB first)
 *   [16..]           header data (JSON)
 *   [16+hl..17+hl]   number of chunks (0 = unknown)
 *   [18+hl..19+hl]   chunk number (from 1)
 *   [20+hl..21+hl]   property data length
 *   [22+hl..]        property data
 *
 * Inquiries and replies that carry no property data use 1 chunk, chunk 1, length 0.
 */
struct CiPeData : public CiMessage
{
    using CiMessage::CiMessage;

    int requestId () const { return u7 (13); }
    std::span<const uint8_t> headerData () const { return bytesAt (16, headerLength ()); }
    int numberOfChunks () const { return u14 (chunksIndex ()); }
    int chunkNumber () const { return u14 (chunksIndex () + 2); }
    std::span<const uint8_t> propertyData () const
    {
        return bytesAt (chunksIndex () + 6, static_cast<size_t> (u14 (chunksIndex () + 4)));
    }

protected:
    size_t headerLength () const { return has (16) ? static_cast<size_t> (u14 (14)) : 0; }
    size_t chunksIndex () const { return 16 + headerLength (); }

    static std::vector<uint8_t> make (int ciType, int format, int sourceMuid, int destMuid, int requestId,
                                      std::string_view header, int numberOfChunks, int chunkNumber,
                                      std::string_view data)
    {
        CiWriter w { ciType, format, sourceMuid, destMuid };
        w.u7 (requestId).u14 (static_cast<int> (header.size ())).text (header);
        w.u14 (numberOfChunks).u14 (chunkNumber).u14 (static_cast<int> (data.size ())).text (data);
        return w.take ();
    }
};

/// Declares a PE data message whose inquiry or reply carries only a header (1 chunk, no property data).
#define SCOPE_PE_HEADER_ONLY(Name, typeValue)                                                                     \
    struct Name : public CiPeData                                                                                 \
    {                                                                                                             \
        using CiPeData::CiPeData;                                                                                 \
        static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int requestId,               \
                                          std::string_view header)                                                \
        {                                                                                                         \
            return CiPeData::make (typeValue, format, sourceMuid, destMuid, requestId, header, 1, 1, {});        \
        }                                                                                                         \
    };

/// Declares a PE data message that carries a header and chunked property data.
#define SCOPE_PE_CHUNKED(Name, typeValue)                                                                         \
    struct Name : public CiPeData                                                                                 \
    {                                                                                                             \
        using CiPeData::CiPeData;                                                                                 \
        static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int requestId,               \
                                          std::string_view header, int numberOfChunks, int chunkNumber,          \
                                          std::string_view data)                                                  \
        {                                                                                                         \
            return CiPeData::make (typeValue, format, sourceMuid, destMuid, requestId, header, numberOfChunks,   \
                                   chunkNumber, data);                                                            \
        }                                                                                                         \
    };

SCOPE_PE_HEADER_ONLY (CiPeGetPropertyDataInquiry, CiType::peGetPropertyDataInquiry)
SCOPE_PE_CHUNKED (CiPeGetPropertyDataReply, CiType::peGetPropertyDataReply)
SCOPE_PE_CHUNKED (CiPeSetPropertyDataInquiry, CiType::peSetPropertyDataInquiry)
SCOPE_PE_HEADER_ONLY (CiPeSetPropertyDataReply, CiType::peSetPropertyDataReply)
SCOPE_PE_CHUNKED (CiPeSubscriptionInquiry, CiType::peSubscriptionInquiry)
SCOPE_PE_CHUNKED (CiPeSubscriptionReply, CiType::peSubscriptionReply)
SCOPE_PE_CHUNKED (CiPeNotify, CiType::peNotify)

#undef SCOPE_PE_HEADER_ONLY
#undef SCOPE_PE_CHUNKED

} // namespace scope
