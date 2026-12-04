
/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to so, subject to the following conditions:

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

#include "peMessage.h"

#include <algorithm>
#include <optional>

namespace scope
{

namespace mcoded7
{
std::vector<uint8_t> encode (std::span<const uint8_t> bytes)
{
    std::vector<uint8_t> out;
    out.reserve (bytes.size () + (bytes.size () + 6) / 7);
    for (size_t i = 0; i < bytes.size (); i += 7)
    {
        const auto count = std::min<size_t> (7, bytes.size () - i);
        uint8_t highBits = 0;
        for (size_t j = 0; j < count; ++j)
            highBits |= static_cast<uint8_t> (((bytes[i + j] >> 7) & 1) << (6 - j));
        out.push_back (highBits);
        for (size_t j = 0; j < count; ++j)
            out.push_back (bytes[i + j] & 0x7F);
    }
    return out;
}

std::vector<uint8_t> decode (std::span<const uint8_t> bytes)
{
    std::vector<uint8_t> out;
    out.reserve (bytes.size ());
    for (size_t i = 0; i < bytes.size (); i += 8)
    {
        const auto highBits = bytes[i];
        const auto count    = std::min<size_t> (7, bytes.size () - i - 1);
        for (size_t j = 0; j < count; ++j)
            out.push_back (static_cast<uint8_t> ((bytes[i + 1 + j] & 0x7F) | (((highBits >> (6 - j)) & 1) << 7)));
    }
    return out;
}
} // namespace mcoded7

const char* peTypeName (int ciType)
{
    switch (ciType)
    {
        case CiType::peGetPropertyDataInquiry: return "PE Get Property Data";
        case CiType::peGetPropertyDataReply: return "PE Get Property Data Reply";
        case CiType::peSetPropertyDataInquiry: return "PE Set Property Data";
        case CiType::peSetPropertyDataReply: return "PE Set Property Data Reply";
        case CiType::peSubscriptionInquiry: return "PE Subscription";
        case CiType::peSubscriptionReply: return "PE Subscription Reply";
        case CiType::peNotify: return "PE Notify";
        default: return "PE Message";
    }
}

namespace
{
void putU32 (std::vector<uint8_t>& out, size_t value)
{
    for (int shift = 0; shift < 32; shift += 8)
        out.push_back (static_cast<uint8_t> ((value >> shift) & 0xFF));
}

std::vector<uint8_t> zlibCompress (std::span<const uint8_t> bytes)
{
    juce::MemoryOutputStream compressed;
    {
        juce::GZIPCompressorOutputStream zlib { compressed, 9 }; // windowBits 0: zlib format
        zlib.write (bytes.data (), bytes.size ());
    }
    const auto* data = static_cast<const uint8_t*> (compressed.getData ());
    return { data, data + compressed.getDataSize () };
}

std::optional<std::vector<uint8_t>> zlibDecompress (std::span<const uint8_t> bytes)
{
    juce::MemoryInputStream source { bytes.data (), bytes.size (), false };
    juce::GZIPDecompressorInputStream zlib { source };
    juce::MemoryOutputStream out;
    out.writeFromInputStream (zlib, -1);
    // the stream reports no error state; bad data reads as nothing (or stops early)
    if (out.getDataSize () == 0 && !bytes.empty ())
        return std::nullopt;
    const auto* data = static_cast<const uint8_t*> (out.getData ());
    return std::vector<uint8_t> { data, data + out.getDataSize () };
}

juce::String toText (std::span<const uint8_t> bytes)
{
    return juce::String::fromUTF8 (reinterpret_cast<const char*> (bytes.data ()), static_cast<int> (bytes.size ()));
}
} // namespace

std::vector<uint8_t> PeMessage::makePayload (std::span<const uint8_t> header, std::span<const uint8_t> data,
                                             int chunkCount)
{
    std::vector<uint8_t> out;
    out.reserve (prefixSize + header.size () + data.size ());
    putU32 (out, header.size ());
    putU32 (out, static_cast<size_t> (std::max (chunkCount, 0)));
    out.insert (out.end (), header.begin (), header.end ());
    out.insert (out.end (), data.begin (), data.end ());
    return out;
}

std::vector<uint8_t> PeMessage::make (std::string_view header, std::span<const uint8_t> body, PeEncoding encoding)
{
    const std::span<const uint8_t> h { reinterpret_cast<const uint8_t*> (header.data ()), header.size () };
    switch (encoding)
    {
        case PeEncoding::mcoded7: return makePayload (h, mcoded7::encode (body), 0);
        case PeEncoding::zlibMcoded7: return makePayload (h, mcoded7::encode (zlibCompress (body)), 0);
        case PeEncoding::ascii:
        case PeEncoding::unknown: break;
    }
    return makePayload (h, body, 0);
}

std::span<const uint8_t> PeMessage::headerData () const
{
    if (payload.size () < prefixSize)
        return {};
    return payload.subspan (prefixSize, std::min<size_t> (u32 (0), payload.size () - prefixSize));
}

std::span<const uint8_t> PeMessage::propertyData () const
{
    if (payload.size () < prefixSize)
        return {};
    const auto start = prefixSize + headerData ().size ();
    return payload.subspan (start);
}

juce::var PeMessage::header () const
{
    juce::var result;
    if (headerData ().empty () || juce::JSON::parse (toText (headerData ()), result).failed ())
        return {};
    return result;
}

juce::String PeMessage::headerProperty (const juce::Identifier& name) const
{
    const auto h = header ();
    return h.isObject () && h.hasProperty (name) ? h[name].toString () : juce::String {};
}

juce::String PeMessage::encodingName () const
{
    const auto name = headerProperty ("mutualEncoding");
    return name.isEmpty () ? juce::String ("ASCII") : name;
}

PeEncoding PeMessage::encoding () const
{
    const auto name = encodingName ();
    if (name.equalsIgnoreCase ("ASCII"))
        return PeEncoding::ascii;
    if (name.equalsIgnoreCase ("Mcoded7"))
        return PeEncoding::mcoded7;
    if (name.equalsIgnoreCase ("zlib+Mcoded7"))
        return PeEncoding::zlibMcoded7;
    return PeEncoding::unknown;
}

juce::String PeMessage::mediaType () const
{
    const auto type = headerProperty ("mediaType");
    return type.isEmpty () ? juce::String ("application/json") : type;
}

PeMessage::Decoded PeMessage::decodedData () const
{
    const auto data = propertyData ();
    switch (encoding ())
    {
        case PeEncoding::ascii: return { { data.begin (), data.end () }, {} };
        case PeEncoding::mcoded7: return { mcoded7::decode (data), {} };
        case PeEncoding::zlibMcoded7:
        {
            if (auto inflated = zlibDecompress (mcoded7::decode (data)))
                return { std::move (*inflated), {} };
            return { {}, "zlib data did not decompress" };
        }
        case PeEncoding::unknown: break;
    }
    return { { data.begin (), data.end () }, "unknown encoding \"" + encodingName () + "\"" };
}

juce::var PeMessage::body () const
{
    if (!isJson ())
        return {};
    const auto decoded = decodedData ();
    if (decoded.error.isNotEmpty () || decoded.bytes.empty ())
        return {};
    // bodies may be any JSON value ("Synth Piano"), not only objects and arrays
    return juce::JSON::fromString (toText (decoded.bytes));
}

std::vector<std::vector<uint8_t>> splitPeChunks (const PeMessage& message, int maxChunkBytes)
{
    const auto maxBytes = static_cast<size_t> (std::clamp (maxChunkBytes, 1, 0x3FFF));
    const auto header   = message.headerData ();
    const auto data     = message.propertyData ();
    const auto count    = data.empty () ? size_t { 1 } : (data.size () + maxBytes - 1) / maxBytes;

    std::vector<std::vector<uint8_t>> chunks;
    for (size_t i = 0; i < count; ++i)
    {
        const auto piece = data.empty () ? data : data.subspan (i * maxBytes, std::min (maxBytes, data.size () - i * maxBytes));
        const auto h     = i == 0 ? header : std::span<const uint8_t> {};
        CiWriter w { message.ciType (), message.messageFormat (), message.sourceMuid (), message.destMuid (),
                     message.deviceId () };
        w.u7 (message.requestId ()).u14 (static_cast<int> (h.size ())).bytes (h);
        w.u14 (static_cast<int> (count)).u14 (static_cast<int> (i + 1)).u14 (static_cast<int> (piece.size ()));
        chunks.push_back (w.bytes (piece).take ());
    }
    return chunks;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "propertyExchange.h"
#include "test/test_PeMessage.inl"
#endif
