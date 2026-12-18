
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

#include <JuceHeader.h>

#include "peAssembler.h"

#include "midi/ci/management.h"
#include "midi/ci/propertyExchange.h"

namespace scope
{

void PeAssembler::process (const Message& ci, const EmitMessage& emit)
{
    if (ci.type != MessageType::ci)
        return;
    const CiMessage m { ci };

    if (m.ciType () == CiType::nak)
    {
        // NAK Terminate (0x20) ends the request named by the original sub-ID and the request ID (details byte 1).
        // Either side may send it, so the chunks it ends may come from either MUID: the inquiry's own chunks
        // (Set) or the reply's (Get).
        const CiNak nak { ci };
        if (nak.statusCode () != CiNakStatus::responderTerminates || !isPeDataType (nak.originalSubId ()))
            return;
        const auto original = nak.originalSubId ();
        terminate (ci, nak.detail (0),
                   [original] (const Key& k) { return k.ciType == original || k.ciType == (original | 1); }, emit);
        return;
    }

    if (!isPeDataType (m.ciType ()))
        return;

    if (m.ciType () == CiType::peNotify)
    {
        // a Notify with status 144 ends every other message of its request (Common Rules for PE, 12.1.3)
        const CiPeData notify { ci };
        const auto h = notify.headerData ();
        juce::var header;
        if (juce::JSON::parse (juce::String::fromUTF8 (reinterpret_cast<const char*> (h.data ()),
                                                       static_cast<int> (h.size ())),
                               header)
                .wasOk ()
            && header.isObject () && static_cast<int> (header.getProperty ("status", 0)) == 144)
            terminate (ci, notify.requestId (), [] (const Key& k) { return k.ciType != CiType::peNotify; }, emit);
    }

    processData (ci, emit);
}

void PeAssembler::processData (const Message& ci, const EmitMessage& emit)
{
    const CiPeData chunk { ci };
    const Key key { ci.group, chunk.sourceMuid (), chunk.ciType (), chunk.requestId () };
    const int number = chunk.chunkNumber ();
    const int total  = chunk.numberOfChunks ();
    const auto data  = chunk.propertyData ();

    auto it = inProgress.find (key);
    if (number == 1)
    {
        if (it != inProgress.end ())
        {
            emitMessage (key, it->second, true, false, emit);
            inProgress.erase (it);
        }
        auto& ip       = inProgress[key];
        ip.address     = { chunk.ciType (),     chunk.messageFormat (), chunk.deviceId (),
                           chunk.sourceMuid (), chunk.destMuid (),      chunk.requestId () };
        const auto h   = chunk.headerData ();
        ip.header      = { h.begin (), h.end () };
        ip.firstPacket = ci.firstPacket;
        it             = inProgress.find (key);
    }
    else if (it == inProgress.end ())
    {
        return; // no chunk 1 seen: capture started part-way through, or the message was already ended
    }
    else if (number != 0 && number != it->second.lastChunk + 1)
    {
        // a chunk went missing: emit what arrived; the rest of this message has no chunk 1 and is ignored
        emitMessage (key, it->second, true, false, emit);
        inProgress.erase (it);
        return;
    }

    auto& ip = it->second;
    ip.data.insert (ip.data.end (), data.begin (), data.end ());
    ip.lastChunk = number == 0 ? ip.lastChunk + 1 : number;
    ip.packetEnd = ci.firstPacket + ci.packetCount;
    ip.last      = ci;

    if (number == 0 || (total != 0 && number == total))
    {
        emitMessage (key, ip, false, number == 0, emit);
        inProgress.erase (it);
    }
}

void PeAssembler::cutOff (const EmitMessage& emit)
{
    for (const auto& [key, ip] : inProgress)
        emitMessage (key, ip, true, false, emit);
    inProgress.clear ();
}

template <typename Match>
void PeAssembler::terminate (const Message& ci, int requestId, Match matches, const EmitMessage& emit)
{
    const CiMessage m { ci };
    for (auto it = inProgress.begin (); it != inProgress.end ();)
    {
        const auto& k = it->first;
        if (k.group == ci.group && k.requestId == requestId
            && (k.sourceMuid == m.sourceMuid () || k.sourceMuid == m.destMuid ()) && matches (k))
        {
            emitMessage (k, it->second, true, false, emit);
            it = inProgress.erase (it);
        }
        else
            ++it;
    }
}

void PeAssembler::emitMessage (const Key& key, const InProgress& ip, bool incomplete, bool uncertain,
                               const EmitMessage& emit)
{
    const auto payload = PeMessage::makePayload (ip.header, ip.data, ip.lastChunk);
    PeMessage m { key.group, ip.address, payload, uncertain };
    static_cast<RecordInfo&> (m) = ip.last;
    m.sequence                   = 0;
    m.incomplete                 = incomplete;
    m.firstPacket                = ip.firstPacket;
    m.packetCount = ip.packetEnd > ip.firstPacket ? static_cast<uint32_t> (ip.packetEnd - ip.firstPacket) : 0;
    emit (m);
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ci/management.h"
#include "test/test_PeAssembler.inl"
#endif
