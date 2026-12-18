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

#include "sequenceCheck.h"

#include "midi/ci/management.h"
#include "midi/ci/peMessage.h"
#include "midi/ci/propertyExchange.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/sysex8.h"

namespace scope
{
namespace
{
SpecProblem umpProblem (const juce::String& what, const char* section)
{
    return { what, section, "M2-104" };
}

SpecProblem peProblem (const juce::String& what)
{
    return { what, "8.3", "M2-101" };
}

/// True if a packet of this kind may not come between the Start and End of a SysEx 7 message on its group: any with
/// a group but SysEx 7's own and the System Real Time messages (M2-104 7.7.1).
bool endsSysex7 (const Packet& packet)
{
    switch (packet.messageType ())
    {
        case MessageTypes::systemCommon: return ((packet.word (0) >> 16) & 0xFF) < 0xF8;
        case MessageTypes::midi1ChannelVoice:
        case MessageTypes::midi2ChannelVoice:
        case MessageTypes::sysex8:
        case MessageTypes::flexData: return true;
        default: return false;
    }
}
} // namespace

void SequenceCheck::part (Open& open, int format, const char* section, Finding& found)
{
    if (format <= 1)
    {
        if (open == Open::yes)
            found.problems.push_back (umpProblem ("sent before the last message's End", section));
        if (open == Open::yes || open == Open::interrupted)
            found.unfinished = umpProblem ("message has no End", section);
        open = format == 1 ? Open::yes : Open::no;
        return;
    }
    if (open == Open::no)
        found.problems.push_back (umpProblem (format == 2 ? "Continue with no Start" : "End with no Start", section));
    if (format == 3)
        open = Open::no;
}

SequenceCheck::DataSet& SequenceCheck::dataSetOf (int group, int mdsId)
{
    return dataSets.try_emplace ({ group, mdsId }, DataSet { gapped ? Open::unknown : Open::no }).first->second;
}

void SequenceCheck::closeIfWhole (DataSet& set)
{
    const bool isLast = set.chunkNumber == 0 || (set.numChunks != 0 && set.chunkNumber >= set.numChunks);
    if (set.bytesDue == 0 && isLast)
        set = {};
}

void SequenceCheck::hearHeader (const Packet& packet, Finding& found)
{
    const MixedDataSetHeader header { packet };
    auto& set        = dataSetOf (header.group (), header.mdsId ());
    const int number = header.chunkNumber ();

    // what is wrong here, and with what was kept of the data set this cuts off
    bool cut          = false;
    const auto cutOff = [&found, &cut] (const juce::String& here, const char* kept)
    {
        found.problems.push_back (umpProblem (here, "7.9"));
        found.unfinished = umpProblem (kept, "7.9");
        cut              = true;
    };
    if (set.open == Open::yes && !set.ignored)
    {
        if (set.bytesDue > 0)
            cutOff ("sent before the last chunk had all its Payload UMPs", "chunk is short of Payload UMPs");
        else if (number == 1)
            cutOff ("new data set before the last one's final chunk", "data set has no final chunk");
        else if (number != 0 && number != set.chunkNumber + 1)
            cutOff ("chunk " + juce::String (number) + " follows chunk " + juce::String (set.chunkNumber),
                    "data set is missing a chunk");
    }

    if (number == 1)
    {
        set = { Open::yes };
    }
    else
    {
        if (set.open == Open::no)
            found.problems.push_back (umpProblem ("chunk with no first chunk", "7.9"));
        set.ignored = set.ignored || set.open != Open::yes || cut;
        set.open    = Open::yes;
    }
    set.chunkNumber = number;
    set.numChunks   = header.numChunks ();
    set.bytesDue    = header.numValidBytes () - mixedDataSetPacketBytes;
    // wrong by itself, which umpSpecProblems says
    if (set.bytesDue < 0 || (set.numChunks != 0 && number > set.numChunks))
        set.ignored = true;
    closeIfWhole (set);
}

void SequenceCheck::hearPayload (const Packet& packet, Finding& found)
{
    const MixedDataSetPayload payload { packet };
    auto& set = dataSetOf (payload.group (), payload.mdsId ());
    if (set.open == Open::unknown)
        return;
    if (set.open == Open::no || (!set.ignored && set.bytesDue == 0))
    {
        found.problems.push_back (umpProblem ("Payload UMP that no chunk calls for", "7.9"));
        return;
    }
    if (set.bytesDue <= 0)
        return;

    const int counted = std::min (set.bytesDue, mixedDataSetPacketBytes);
    set.bytesDue -= counted;
    if (!set.ignored)
    {
        // the data bytes of this UMP that the chunk's count does not reach
        const int firstPad = std::max (0, counted - MixedDataSetPayload::prefixBytes);
        for (int i = firstPad; i < MixedDataSetPayload::maxDataBytes; ++i)
        {
            if (payload[i] != 0)
            {
                found.problems.push_back (umpProblem ("pad bytes are not zero", "7.9"));
                break;
            }
        }
    }
    closeIfWhole (set);
}

template <typename Map> SequenceCheck::Open& SequenceCheck::openIn (Map& map, const typename Map::key_type& key)
{
    return map.try_emplace (key, gapped ? Open::unknown : Open::no).first->second;
}

SequenceCheck::Finding SequenceCheck::hear (const Packet& packet)
{
    Finding found;
    if (endsSysex7 (packet))
    {
        auto& open = openIn (sysex7, packet.group ());
        if (open == Open::yes)
        {
            found.problems.push_back (umpProblem ("sent in the middle of a SysEx 7 message", "7.7.1"));
            open = Open::interrupted;
        }
    }

    switch (packet.messageType ())
    {
        case MessageTypes::sysex7:
        {
            const Sysex7 sysex { packet };
            const auto format = static_cast<int> (sysex.status ());
            if (format > static_cast<int> (SysexStatus::end))
                break;
            auto& open = openIn (sysex7, sysex.group ());
            // a new message in the middle of one is said in the words of anything else there
            if (format <= static_cast<int> (SysexStatus::start) && open == Open::yes)
            {
                found.problems.push_back (umpProblem ("sent in the middle of a SysEx 7 message", "7.7.1"));
                open = Open::interrupted;
            }
            part (open, format, "7.7", found);
            break;
        }
        case MessageTypes::sysex8:
        {
            const Sysex8 sysex { packet };
            const auto format = static_cast<int> (sysex.status ());
            if (format <= static_cast<int> (SysexStatus::end))
                part (openIn (sysex8, { sysex.group (), sysex.streamId () }), format, "7.8", found);
            else if (sysex.status () == SysexStatus::mdsHeader)
                hearHeader (packet, found);
            else if (sysex.status () == SysexStatus::mdsPayload)
                hearPayload (packet, found);
            break;
        }
        case MessageTypes::flexData:
        {
            const FlexDataText text { packet };
            const auto bank = static_cast<int> (text.statusBank ());
            if (bank == static_cast<int> (FlexDataStatusBank::metadataText)
                || bank == static_cast<int> (FlexDataStatusBank::performanceText))
                part (openIn (flexText, { text.group (), text.channel (), bank, text.status () }),
                      static_cast<int> (text.format ()), "7.5.1", found);
            break;
        }
        case MessageTypes::stream:
        {
            const StreamText text { packet };
            const auto status     = text.status ();
            const char* section   = status == StreamStatus::endpointNameNotification ? "7.1.4"
                                    : status == StreamStatus::productInstanceId      ? "7.1.5"
                                    : status == StreamStatus::functionBlockNameNotification ? "7.1.9"
                                                                                            : nullptr;
            if (section != nullptr)
                part (openIn (streamText, { status, text.functionBlockNumber () }), static_cast<int> (text.format ()),
                      section, found);
            break;
        }
        default: break;
    }
    return found;
}

template <typename Match> void SequenceCheck::end (const Message& ci, int requestId, Match matches)
{
    const CiMessage m { ci };
    for (auto& [key, state] : chunks)
    {
        const auto& [group, muid, ciType, request] = key;
        if (group == ci.group && request == requestId && (muid == m.sourceMuid () || muid == m.destMuid ())
            && matches (ciType) && state.open == Open::yes)
            state.ignored = true;
    }
}

SpecProblems SequenceCheck::hear (const Message& ci)
{
    if (ci.type != MessageType::ci || !CiMessage::isCi (ci.payload))
        return {};
    const CiMessage m { ci };

    // NAK Terminate and a Notify with status 144 end a request (as PeAssembler takes them)
    if (m.ciType () == CiType::nak)
    {
        const CiNak nak { ci };
        const int original = nak.originalSubId ();
        if (nak.statusCode () == CiNakStatus::responderTerminates && isPeDataType (original))
            end (ci, nak.detail (0), [original] (int type) { return type == original || type == (original | 1); });
        return {};
    }
    if (!isPeDataType (m.ciType ()))
        return {};

    const CiPeData chunk { ci };
    if (m.ciType () == CiType::peNotify)
    {
        const auto header = chunk.headerData ();
        juce::var parsed;
        if (juce::JSON::parse (juce::String::fromUTF8 (reinterpret_cast<const char*> (header.data ()),
                                                       static_cast<int> (header.size ())),
                               parsed)
                .wasOk ()
            && parsed.isObject () && static_cast<int> (parsed.getProperty ("status", 0)) == 144)
            end (ci, chunk.requestId (), [] (int type) { return type != CiType::peNotify; });
    }

    auto& state = chunks
                      .try_emplace ({ ci.group, chunk.sourceMuid (), chunk.ciType (), chunk.requestId () },
                                    Chunks { gapped ? Open::unknown : Open::no })
                      .first->second;
    const int number = chunk.chunkNumber ();
    const int total  = chunk.numberOfChunks ();
    // a chunk numbered 0 is the last one, of data that may be incomplete
    const bool last = number == 0 || (total != 0 && number == total);

    SpecProblems problems;
    if (number == 1)
    {
        if (state.open == Open::yes && !state.ignored)
            problems.push_back (peProblem ("new message before the last one's final chunk"));
        state = { Open::yes, 1, total, false };
    }
    else if (state.open == Open::no)
        problems.push_back (peProblem ("chunk with no first chunk"));
    else if (state.open == Open::yes && !state.ignored)
    {
        if (number != 0 && number != state.last + 1)
        {
            problems.push_back (peProblem ("chunk " + juce::String (number) + " follows chunk "
                                           + juce::String (state.last)));
            state.ignored = true;
        }
        else
        {
            // only the final chunk may settle or cut short the number of chunks
            if (total != state.total && number != total && number != 0)
                problems.push_back (peProblem ("number of chunks changed from " + juce::String (state.total) + " to "
                                               + juce::String (total)));
            state.last  = number;
            state.total = total;
        }
    }
    if (last)
        state = { Open::no };
    return problems;
}

void SequenceCheck::missed ()
{
    sysex7.clear ();
    sysex8.clear ();
    dataSets.clear ();
    flexText.clear ();
    streamText.clear ();
    chunks.clear ();
    gapped = true;
}

SpecProblems assembledSpecProblems (const Message& message)
{
    SpecProblems problems;
    if (message.type == MessageType::flexDataText && message.packetCount > 32)
        problems.push_back (umpProblem ("Flex Data message is longer than 32 UMPs", "7.5.1"));
    if (message.type == MessageType::streamText)
    {
        const TextMessage text { message };
        const auto longer = [&] (int status, size_t most, const char* named, const char* section)
        {
            if (text.status () == status && text.size () > most)
                problems.push_back (umpProblem (juce::String (named) + " is longer than "
                                                    + juce::String (static_cast<int> (most)) + " bytes",
                                                section));
        };
        longer (StreamStatus::endpointNameNotification, 98, "endpoint name", "7.1.4");
        longer (StreamStatus::productInstanceId, 42, "product instance ID", "7.1.5");
        longer (StreamStatus::functionBlockNameNotification, 91, "function block name", "7.1.9");
    }
    return problems;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_SequenceCheck.inl"
#endif
