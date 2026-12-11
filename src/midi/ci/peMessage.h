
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

#include <JuceHeader.h>

#include <span>
#include <string_view>
#include <vector>

#include "ciMessage.h"

namespace scope
{

/// How a PE message's property data is encoded (the header's "mutualEncoding"; ASCII if absent).
enum class PeEncoding
{
    ascii,
    mcoded7,
    zlibMcoded7,
    unknown,
};

namespace mcoded7
{
/// Encodes 8-bit bytes as 7-bit: each group of up to 7 bytes becomes their high bits, then their low 7 bits.
std::vector<uint8_t> encode (std::span<const uint8_t> bytes);
/// Undoes encode (). A trailing group with only its high-bits byte adds nothing.
std::vector<uint8_t> decode (std::span<const uint8_t> bytes);
} // namespace mcoded7

/// The encoding with this "mutualEncoding" name, whatever its case; ASCII for an empty name.
PeEncoding peEncodingNamed (const juce::String& name);

/// True for the PE message types that carry a header and chunked property data (0x34-0x39, 0x3F).
inline bool isPeDataType (int ciType)
{
    return (ciType >= CiType::peGetPropertyDataInquiry && ciType <= CiType::peSubscriptionReply)
           || ciType == CiType::peNotify;
}

/// The display name of a PE data message type, e.g. "PE Get Property Data Reply".
const char* peTypeName (int ciType);

/// Who a PE message is from and to, and which request it belongs to.
struct PeAddress
{
    int ciType { CiType::peGetPropertyDataInquiry };
    int format { ciMessageFormatLatest };
    int deviceId { CiDeviceId::functionBlock };
    int sourceMuid { 0 };
    int destMuid { 0 };
    int requestId { 0 };
};

/**
 * @brief A Property Exchange message joined from its MIDI-CI chunks, with its header and body decoded on demand.
 *
 * Payload layout:
 *   [0..3]       header length (LSB first)
 *   [4..7]       number of chunks the message arrived (or was sent) in
 *   [8..8+hl)    header data (JSON text)
 *   [8+hl..]     property data, all chunks joined, still encoded
 *
 * meta[0] holds the CI type, request ID, device ID, CI message format and the uncertain flag; meta[1] and meta[2]
 * hold the source and destination MUIDs. \c incomplete is set when chunks stopped arriving before the end.
 */
struct PeMessage : public Message
{
    explicit PeMessage (const Message& m)
    : Message (m)
    {
    }
    PeMessage (int theGroup, const PeAddress& address, std::span<const uint8_t> thePayload, bool uncertain = false)
    : Message (MessageType::propertyExchange, theGroup, thePayload)
    {
        meta[0] = static_cast<uint32_t> (address.ciType & 0x7F)
                  | (static_cast<uint32_t> (address.requestId & 0x7F) << 8)
                  | (static_cast<uint32_t> (address.deviceId & 0x7F) << 16)
                  | (static_cast<uint32_t> (address.format & 0x7F) << 24) | (uncertain ? 0x80000000u : 0u);
        meta[1] = static_cast<uint32_t> (address.sourceMuid & 0x0FFFFFFF);
        meta[2] = static_cast<uint32_t> (address.destMuid & 0x0FFFFFFF);
    }

    static constexpr size_t prefixSize = 8;

    /// A payload in the layout above from raw (already encoded) header and property data.
    static std::vector<uint8_t> makePayload (std::span<const uint8_t> header, std::span<const uint8_t> data,
                                             int chunkCount);
    /**
     * @brief A payload for a message to send: the header as given and the body encoded as \c encoding says.
     * The chunk count is left at 0 until the message is split into chunks.
     */
    static std::vector<uint8_t> make (std::string_view header, std::span<const uint8_t> body, PeEncoding encoding);
    static std::vector<uint8_t> make (std::string_view header, std::string_view body,
                                      PeEncoding encoding = PeEncoding::ascii)
    {
        return make (header, { reinterpret_cast<const uint8_t*> (body.data ()), body.size () }, encoding);
    }

    int ciType () const { return static_cast<int> (meta[0] & 0x7F); }
    int requestId () const { return static_cast<int> ((meta[0] >> 8) & 0x7F); }
    int deviceId () const { return static_cast<int> ((meta[0] >> 16) & 0x7F); }
    int messageFormat () const { return static_cast<int> ((meta[0] >> 24) & 0x7F); }
    /// The sender ended the message with chunk number 0: it did not know whether the data was complete.
    bool isUncertain () const { return (meta[0] & 0x80000000u) != 0; }
    int sourceMuid () const { return static_cast<int> (meta[1]); }
    int destMuid () const { return static_cast<int> (meta[2]); }
    PeAddress address () const
    {
        return { ciType (), messageFormat (), deviceId (), sourceMuid (), destMuid (), requestId () };
    }
    int chunkCount () const { return static_cast<int> (u32 (4)); }

    std::span<const uint8_t> headerData () const;
    /// The property data as received (still encoded).
    std::span<const uint8_t> propertyData () const;
    std::string_view headerText () const
    {
        const auto h = headerData ();
        return { reinterpret_cast<const char*> (h.data ()), h.size () };
    }

    /// The header parsed as JSON; void if it is empty or does not parse.
    juce::var header () const;
    /// A top-level header property as text, or empty if absent.
    juce::String headerProperty (const juce::Identifier& name) const;
    /// The "mutualEncoding" header property; "ASCII" if absent.
    juce::String encodingName () const;
    PeEncoding encoding () const;
    /// The "mediaType" header property; "application/json" if absent.
    juce::String mediaType () const;
    bool isJson () const { return mediaType () == "application/json"; }

    struct Decoded
    {
        std::vector<uint8_t> bytes;
        /// Empty on success.
        juce::String error;
    };
    /// The property data with its encoding undone.
    Decoded decodedData () const;
    /// The decoded property data parsed as JSON; void if the media type is not JSON or it does not parse.
    juce::var body () const;

private:
    uint32_t u32 (size_t i) const
    {
        if (payload.size () < i + 4)
            return 0;
        return static_cast<uint32_t> (payload[i]) | (static_cast<uint32_t> (payload[i + 1]) << 8)
               | (static_cast<uint32_t> (payload[i + 2]) << 16) | (static_cast<uint32_t> (payload[i + 3]) << 24);
    }
};

/// What a Property Exchange chunk carries besides its header and property data, counting the sysex F0 and F7:
/// the MIDI-CI header (universal sysex ID, device ID, sub-IDs, version, two MUIDs), the request ID, and the
/// header length, chunk count, chunk number and data length.
constexpr int kPeChunkOverhead { 24 };

/**
 * @brief Splits a PE message into the payloads of the MIDI-CI chunks that carry it.
 *
 * The header goes in chunk 1 only. A message with no property data is sent as chunk 1 of 1; otherwise the
 * property data is cut into pieces of at most \c maxChunkBytes (clamped to 1-16383) bytes.
 */
std::vector<std::vector<uint8_t>> splitPeChunks (const PeMessage& message, int maxChunkBytes);

} // namespace scope
