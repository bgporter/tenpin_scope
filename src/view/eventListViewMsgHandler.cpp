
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

#include "eventListViewMsgHandler.h"

#include "midi/message/messageName.h"
#include "midi/capture/capture.h"
#include "view/recordRenderer.h"
#include "view/valueFormat.h"
#include "view/row.h"

namespace
{
juce::String textOf (const scope::TextMessage& m)
{
    const auto text = m.text ();
    return juce::String::fromUTF8 (text.data (), static_cast<int> (text.size ()));
}

juce::String textOf (std::span<const uint8_t> bytes)
{
    return juce::String::fromUTF8 (reinterpret_cast<const char*> (bytes.data ()), static_cast<int> (bytes.size ()));
}

/// Longest body text shown in a row; the full body is for a detail view.
constexpr int maxPeBodyChars = 200;

juce::String cutToLine (const juce::String& text, size_t byteCount)
{
    if (text.length () <= maxPeBodyChars)
        return text;
    return text.substring (0, maxPeBodyChars) + juce::String::fromUTF8 ("\u2026 (")
           + fmt::number (static_cast<int> (byteCount)) + " bytes)";
}

/**
 * Adds text as a run of values the row can wrap between: one value cannot wrap, so the text is broken after
 * each ", " (JSON's separator) or, failing that, every 40 characters.
 */
void addWrappable (RowBuilder* view, const juce::String& label, const juce::String& text)
{
    constexpr int maxPiece = 40;
    juce::String rest = text;
    bool first        = true;
    while (rest.isNotEmpty ())
    {
        auto cut = rest.indexOf (", ");
        cut      = (cut < 0 || cut + 2 > maxPiece) ? std::min (maxPiece, rest.length ()) : cut + 2;
        view->addValue (first ? label : juce::String (), rest.substring (0, cut));
        rest  = rest.substring (cut);
        first = false;
    }
}

juce::String peChunkInfo (const scope::PeMessage& m)
{
    const auto n     = m.chunkCount ();
    juce::String txt = fmt::number (static_cast<int> (n)) + (n == 1 ? " chunk" : " chunks");
    if (m.incomplete)
        txt += juce::String::fromUTF8 (" \u2014 incomplete");
    else if (m.isUncertain ())
        txt += juce::String::fromUTF8 (" \u2014 uncertain end");
    return txt;
}
} // namespace

EventListViewMsgHandler::EventListViewMsgHandler (const scope::Capture& theCapture)
: capture { theCapture }
{
}

EventListViewMsgHandler::~EventListViewMsgHandler () = default;

Handler::Result EventListViewMsgHandler::handle (const scope::Message& m, void* ctx)
{
    if (ctx == nullptr)
        return Handler::Result::notHandled;

    auto* target = static_cast<RecordRenderer::Target*> (ctx);
    row          = &target->row;
    settings     = &target->settings;
    row->setStyle (rowStyleFor (m), true);

    const auto result = scope::MessageHandler::handle (m);

    row      = nullptr;
    settings = nullptr;
    return result;
}

Handler::Result EventListViewMsgHandler::preDispatch (const scope::Message& m)
{
    row->setTime (fmt::time (m.timestamp));
    row->setEndpoint (fmt::endpoint (capture, m));
    return Handler::Result::ok;
}


void EventListViewMsgHandler::addData (std::span<const uint8_t> bytes)
{
    row->addWords ("data", fmt::data (bytes, settings->format));
}

Handler::Result EventListViewMsgHandler::onSysex7Message (const scope::Sysex7Message& m)
{
    row->setEvent (scope::messageName (m));
    row->addValue ("grp", fmt::number (m.userGroup ()));
    if (!m.payload.empty ())
    {
        const auto& p = m.payload;
        row->addValue ("mfr", fmt::manufacturerId (p[0], p.size () > 1 ? p[1] : 0, p.size () > 2 ? p[2] : 0));
    }
    if (m.incomplete)
        row->addValue ("", "(incomplete)");
    addData (m.payload);
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onSysex8Message (const scope::Sysex8Message& m)
{
    row->setEvent (scope::messageName (m));
    row->addValue ("grp", fmt::number (m.userGroup ()));
    row->addValue ("sid", fmt::number (m.streamId ()));
    if (m.incomplete)
        row->addValue ("", "(incomplete)");
    addData (m.payload);
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onMixedDataSetMessage (const scope::MixedDataSetMessage& m)
{
    row->setEvent (scope::messageName (m));
    row->addValue ("grp", fmt::number (m.userGroup ()));
    row->addValue ("id", fmt::number (m.mdsId ()));
    row->addValue ("mfr", fmt::identifier (static_cast<uint32_t> (m.manufacturerId ()), 16));
    row->addValue ("dev", fmt::identifier (static_cast<uint32_t> (m.deviceId ()), 16));
    row->addValue ("sub1", fmt::identifier (static_cast<uint32_t> (m.subId1 ()), 16));
    row->addValue ("sub2", fmt::identifier (static_cast<uint32_t> (m.subId2 ()), 16));
    if (m.incomplete)
        row->addValue ("", "(incomplete)");
    addData (m.payload);
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onFlexDataTextMessage (const scope::TextMessage& m)
{
    row->setEvent (scope::messageName (m));
    row->addValue ("grp", fmt::number (m.userGroup ()));
    row->addValue ("ch", fmt::number (m.channel () + 1));
    row->addValue ("text", textOf (m));
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onStreamTextMessage (const scope::TextMessage& m)
{
    row->setEvent (scope::messageName (m));
    if (m.status () == StreamStatus::functionBlockNameNotification)
        row->addValue ("fb", fmt::number (m.functionBlockNumber ()));
    row->addValue ("text", textOf (m));
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onPeMessage (const scope::PeMessage& m)
{
    row->setEvent (scope::messageName (m));
    row->addValue ("device ID", fmt::deviceId (m.deviceId ()));
    row->addValue ("grp", fmt::number (m.userGroup ()));
    row->addValue ("src MUID", fmt::muid (m.sourceMuid ()));
    row->addValue ("dst MUID", fmt::muid (m.destMuid ()));
    row->addValue ("request ID", fmt::number (m.requestId ()));
    row->addValue ("", peChunkInfo (m));

    // header: one value per top-level property
    if (!m.headerData ().empty ())
    {
        row->addLine ();
        const auto header = m.header ();
        if (auto* obj = header.getDynamicObject ())
        {
            for (const auto& prop : obj->getProperties ())
                row->addValue (prop.name.toString (), prop.value.isString ()
                                                          ? prop.value.toString ()
                                                          : juce::JSON::toString (prop.value, true));
        }
        else
        {
            row->addValue ("header", textOf (m.headerData ()) + " (not a JSON object)");
        }
    }

    addPeBody (m);
    return Handler::Result::ok;
}

void EventListViewMsgHandler::addPeBody (const scope::PeMessage& m)
{
    const auto raw = m.propertyData ();
    if (raw.empty ())
        return;
    row->addLine ();

    const auto decoded = m.decodedData ();
    if (decoded.error.isNotEmpty ())
    {
        row->addValue ("data", decoded.error + ", " + fmt::number (static_cast<int> (raw.size ())) + " bytes");
        return;
    }

    if (m.isJson ())
    {
        const auto body = m.body ();
        if (body.isVoid ())
            addWrappable (row, "data", cutToLine (textOf (decoded.bytes), decoded.bytes.size ()) + " (not JSON)");
        else
            addWrappable (row, "data", cutToLine (juce::JSON::toString (body, true), decoded.bytes.size ()));
        return;
    }

    // other media types: what it is, how big, and how it starts
    constexpr int previewBytes = 16;
    auto preview               = settings->format;
    preview.maxDataBytes       = previewBytes;
    row->addValue ("data", m.mediaType () + ", " + fmt::number (static_cast<int> (decoded.bytes.size ())) + " bytes");
    row->addWords ("", fmt::data (decoded.bytes, preview));
}
