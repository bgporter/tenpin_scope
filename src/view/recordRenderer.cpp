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

#include "recordRenderer.h"

#include "eventListViewCiHandler.h"
#include "eventListViewHandler.h"
#include "eventListViewMsgHandler.h"
#include "midi/capture/capture.h"
#include "midi/handler/dispatcher.h"
#include "midi/message/messageName.h"
#include "midi/ump/packetName.h"
#include "model/persistentContext.h"

RenderSettings RenderSettings::from (const PersistentContext& pc)
{
    const auto& evc = pc.eventViewContext;
    RenderSettings s;
    s.format.value        = evc.valueFormatType.get ();
    s.format.data         = evc.dataFormat.get ();
    s.format.precision    = evc.precision.get ();
    s.format.octave       = evc.octaveType.get ();
    s.format.maxDataBytes = evc.maxDataBytes.get ();
    s.umpShowParsedData   = evc.umpShowParsedData.get ();
    s.umpShowRawData      = evc.umpShowRawData.get ();
    return s;
}

std::vector<Field> Row::fields () const
{
    std::vector<Field> out;
    for (const auto& line : lines)
        out.insert (out.end (), line.begin (), line.end ());
    return out;
}

juce::StringArray Row::valuesOf (const juce::String& label) const
{
    juce::StringArray out;
    for (const auto& line : lines)
        for (const auto& field : line)
            if (field.label == label)
                out.add (field.value);
    return out;
}

juce::String Row::text (const juce::String& label) const
{
    for (const auto& line : lines)
    {
        for (auto it = line.begin (); it != line.end (); ++it)
        {
            if (it->label != label)
                continue;
            juce::StringArray parts { it->value };
            for (auto next = it + 1; next != line.end () && next->label.isEmpty (); ++next)
                parts.add (next->value);
            return parts.joinIntoString (" ");
        }
    }
    return {};
}

void RowBuilder::addWords (const juce::String& label, const juce::String& value)
{
    auto words      = value;
    juce::String tail;
    if (const auto paren = value.indexOf ("("); paren >= 0)
    {
        words = value.substring (0, paren).trimEnd ();
        tail  = value.substring (paren);
    }

    juce::StringArray pieces;
    pieces.addTokens (words, " ", "");
    pieces.removeEmptyStrings ();
    if (tail.isNotEmpty ())
        pieces.add (tail);
    if (pieces.isEmpty ())
        pieces.add ({});

    for (int i = 0; i < pieces.size (); ++i)
        row.lines.back ().push_back ({ i == 0 ? label : juce::String (), pieces[i] });
}

void RowBuilder::addValue (const juce::String& label, const juce::String& value)
{
    // An empty label and value is the old line-break marker: keep honouring it.
    if (label.isEmpty () && value.isEmpty ())
        addLine ();
    else
        row.lines.back ().push_back ({ label, value });
}

juce::String rawWords (const scope::Packet& packet)
{
    uint32_t words[4] {};
    const int count = std::clamp (packet.size (), 0, 4);
    for (int i = 0; i < count; ++i)
        words[i] = packet.word (i);
    return fmt::words ({ words, static_cast<size_t> (count) });
}

RowStyle rowStyleFor (const scope::Packet& packet)
{
    switch (packet.messageType ())
    {
        case MessageTypes::utility: return RowStyle::utility;
        case MessageTypes::systemCommon: return RowStyle::systemCommon;
        case MessageTypes::midi1ChannelVoice: return RowStyle::midi1;
        case MessageTypes::sysex7: return RowStyle::sysex7;
        case MessageTypes::midi2ChannelVoice: return RowStyle::midi2;
        case MessageTypes::sysex8: return RowStyle::sysex8;
        case MessageTypes::flexData: return RowStyle::flexData;
        case MessageTypes::stream: return RowStyle::stream;
        default: return RowStyle::undefined;
    }
}

RowStyle rowStyleFor (const scope::Message& message)
{
    switch (message.type)
    {
        case scope::MessageType::sysex7: return RowStyle::sysex7;
        case scope::MessageType::sysex8:
        case scope::MessageType::mixedDataSet: return RowStyle::sysex8;
        case scope::MessageType::flexDataText: return RowStyle::flexData;
        case scope::MessageType::streamText: return RowStyle::stream;
        case scope::MessageType::ci: return RowStyle::midiCi;
        case scope::MessageType::propertyExchange: return RowStyle::propertyExchange;
    }
    return RowStyle::undefined;
}

RecordRenderer::RecordRenderer (const scope::Capture& theCapture)
: capture { theCapture }
, dispatcher { std::make_unique<scope::Dispatcher> (std::make_unique<EventListViewHandler> (theCapture),
                                                   std::make_unique<EventListViewMsgHandler> (theCapture),
                                                   std::make_unique<EventListViewCiHandler> (theCapture)) }
{
}

RecordRenderer::~RecordRenderer () = default;

Row RecordRenderer::render (uint64_t sequence, const RenderSettings& settings) const
{
    Row row;
    RowBuilder builder { row };
    Target target { builder, settings };

    if (dispatcher->dispatch (capture.log, sequence, &target) != Handler::Result::ok)
        return fallback (sequence, settings);
    return row;
}

Row RecordRenderer::fallback (uint64_t sequence, const RenderSettings& settings) const
{
    Row row;
    RowBuilder builder { row };
    builder.markFallback ();

    if (capture.log.kind (sequence) == scope::RecordKind::packet)
    {
        const auto packet = capture.log.packet (sequence);
        builder.setStyle (rowStyleFor (packet), false);
        builder.setTime (fmt::time (packet.timestamp));
        builder.setEndpoint (fmt::endpoint (capture, packet));
        builder.setEvent (scope::packetName (packet));

        builder.addValue ("ump", rawWords (packet));
        return row;
    }

    const auto message = capture.log.message (sequence);
    builder.setStyle (rowStyleFor (message), true);
    builder.setTime (fmt::time (message.timestamp));
    builder.setEndpoint (fmt::endpoint (capture, message));
    builder.setEvent (scope::messageName (message));
    if (message.incomplete)
        builder.addValue ("", "(incomplete)");
    builder.addWords ("data", fmt::data (message.payload, settings.format));
    return row;
}

#if RUN_UNIT_TESTS
#include "test/test_RecordRenderer.inl"
#endif
