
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

#include "textAssembler.h"

#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"

namespace scope
{
namespace
{
// Append a packet's text bytes, stopping at the first null.
template <typename TextPacket> void appendText (MessageInProgress& pm, const TextPacket& p)
{
    for (int i = 0; i < TextPacket::maxBytes; ++i)
    {
        const uint8_t b = p[i];
        if (b == 0)
            break;
        pm.bytes.push_back (b);
    }
}

bool isTextStatus (int bank, int status)
{
    if (bank == static_cast<int> (FlexDataStatusBank::metadataText))
        return status >= static_cast<int> (MetadataTextStatus::projectName)
               && status <= static_cast<int> (MetadataTextStatus::recordingLocation);
    if (bank == static_cast<int> (FlexDataStatusBank::performanceText))
        return status >= static_cast<int> (PerformanceTextStatus::lyrics)
               && status <= static_cast<int> (PerformanceTextStatus::rubyLanguage);
    return false;
}

bool isStreamTextStatus (int status)
{
    return status == StreamStatus::endpointNameNotification || status == StreamStatus::productInstanceId
           || status == StreamStatus::functionBlockNameNotification;
}

/// Shared start / continue / end handling. format is 0 complete, 1 start, 2 continue, 3 end. \c layout is what this
/// packet's header says the message is (its type, group and meta words), kept with the text in progress so that it
/// can be emitted without another packet.
template <typename Map, typename Key, typename TextPacket>
void handle (Map& inProgress, const Key& key, int format, const Packet& packet, const TextPacket& text,
             const TextMessage& layout, const EmitMessage& emit)
{
    const auto add = [&] (MessageInProgress& pm)
    {
        pm.meta = layout.meta;
        appendText (pm, text);
    };
    if (format == 0 || format == 1)
    {
        auto& pm = inProgress[key];
        pm.begin (packet);
        add (pm);
        if (format == 0)
        {
            emit (pm.toMessage (layout.type, layout.group));
            inProgress.erase (key);
        }
        return;
    }
    auto it = inProgress.find (key);
    if (it == inProgress.end ())
        return;
    it->second.add (packet);
    add (it->second);
    if (format == 3)
    {
        emit (it->second.toMessage (layout.type, layout.group));
        inProgress.erase (it);
    }
}
} // namespace

void TextAssembler::process (const Packet& packet, const EmitMessage& emit)
{
    if (packet.messageType () == MessageTypes::flexData)
        processFlex (packet, emit);
    else if (packet.messageType () == MessageTypes::stream)
        processStream (packet, emit);
}

void TextAssembler::processFlex (const Packet& packet, const EmitMessage& emit)
{
    const FlexDataText text { packet };
    const auto bank = static_cast<int> (text.statusBank ());
    if (!isTextStatus (bank, text.status ()))
        return;

    const FlexKey key { text.group (), text.channel (), bank, text.status () };
    const TextMessage layout { text.group (), text.channel (), static_cast<int> (text.address ()),
                               bank,          text.status (),  {} };
    handle (flexInProgress, key, static_cast<int> (text.format ()), packet, text, layout, emit);
}

void TextAssembler::processStream (const Packet& packet, const EmitMessage& emit)
{
    const StreamText text { packet };
    if (!isStreamTextStatus (text.status ()))
        return;

    const StreamKey key { text.status (), text.functionBlockNumber () };
    const TextMessage layout { text.status (), text.functionBlockNumber (), {} };
    handle (streamInProgress, key, static_cast<int> (text.format ()), packet, text, layout, emit);
}

void TextAssembler::cutOff (const EmitMessage& emit)
{
    for (const auto& [key, pm] : flexInProgress)
        emit (pm.toMessage (MessageType::flexDataText, std::get<0> (key), true));
    for (const auto& [key, pm] : streamInProgress)
        emit (pm.toMessage (MessageType::streamText, 0, true));
    reset ();
}
} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex8.h"
#include "test/test_TextAssembler.inl"
#endif
