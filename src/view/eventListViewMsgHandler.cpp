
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
#include "palette.h"
#include "view/ciFormat.h"
#include "view/dispatchContext.h"
#include "view/eventNameUtils.h"
#include "view/eventView.h"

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
    return text.substring (0, maxPeBodyChars) + juce::String::fromUTF8 ("\u2026 (") + juce::String (byteCount)
           + " bytes)";
}

/**
 * Adds text as a run of values the row can wrap between: one value cannot wrap, so the text is broken after
 * each ", " (JSON's separator) or, failing that, every 40 characters.
 */
void addWrappable (EventView* view, const juce::String& label, const juce::String& text)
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
    juce::String txt = juce::String (n) + (n == 1 ? " chunk" : " chunks");
    if (m.incomplete)
        txt += juce::String::fromUTF8 (" \u2014 incomplete");
    else if (m.isUncertain ())
        txt += juce::String::fromUTF8 (" \u2014 uncertain end");
    return txt;
}
} // namespace

EventListViewMsgHandler::EventListViewMsgHandler (AppContext& theAppContext)
: appContext { theAppContext }
, pc { theAppContext }
{
}

EventListViewMsgHandler::~EventListViewMsgHandler () {}

Handler::Result EventListViewMsgHandler::handle (const scope::Message& m, void* ctx)
{
    if (ctx)
    {
        auto* dispCtx = static_cast<DispatchContext*> (ctx);
        eventView     = dispCtx->view;
        currentWidth  = dispCtx->width;
    }

    if (eventView)
    {
        Palette pal { pc };
        juce::Colour labelColor, valueColor;

        switch (m.type)
        {
            case scope::MessageType::sysex7:
                labelColor = pal.sysex7Label.get ();
                valueColor = pal.sysex7Value.get ();
                break;
            case scope::MessageType::sysex8:
            case scope::MessageType::mixedDataSet:
                labelColor = pal.sysex8Label.get ();
                valueColor = pal.sysex8Value.get ();
                break;
            case scope::MessageType::flexDataText:
                labelColor = pal.flexDataLabel.get ();
                valueColor = pal.flexDataValue.get ();
                break;
            case scope::MessageType::streamText:
            case scope::MessageType::ci:
                labelColor = pal.streamLabel.get ();
                valueColor = pal.streamValue.get ();
                break;
            case scope::MessageType::propertyExchange:
                labelColor = pal.peLabel.get ();
                valueColor = pal.peValue.get ();
                break;
        }

        eventView->setColors (static_cast<juce::Colour> (pal.umpBackground.get ()).brighter (0.1f), labelColor,
                              valueColor, pal.outline.get ());
    }

    return scope::MessageHandler::handle (m);
}

Handler::Result EventListViewMsgHandler::preDispatch (const scope::Message& m)
{
    if (!eventView)
        return Handler::Result::notHandled;
    eventView->setTime (formatTime (m.timestamp));
    eventView->setEndpoint (formatEndpoint (*appContext.capture, m));
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::postDispatch (const scope::Message& /*m*/, Handler::Result pendingResult)
{
    if (pendingResult == Handler::Result::ok)
        eventView->sizeToWidth (currentWidth);
    return pendingResult;
}

void EventListViewMsgHandler::addData (std::span<const uint8_t> bytes)
{
    const auto rawFormat  = pc.eventViewContext.valueFormatType.get ();
    const auto formatType = (rawFormat == ValueFormatType::Decimal) ? ValueFormatType::Decimal : ValueFormatType::Hex;

    eventView->addValue ("data", "");
    const size_t maxBytes     = static_cast<size_t> (pc.eventViewContext.maxDataBytes.get ());
    const size_t displayCount = std::min (bytes.size (), maxBytes);
    for (size_t i = 0; i < displayCount; ++i)
    {
        auto val { formatValue (bytes[i], 8, formatType, 2, 0.f, 1.f, i > 0) };
        if (i > 0)
            val = " " + val;
        eventView->addValue ("", val);
    }
    if (bytes.size () > maxBytes)
    {
        const auto remaining = static_cast<int> (bytes.size () - maxBytes);
        eventView->addValue ("", juce::String::formatted ("(+%d bytes...)", remaining));
    }
}

Handler::Result EventListViewMsgHandler::onSysex7Message (const scope::Sysex7Message& m)
{
    eventView->setEvent (scope::messageName (m));
    eventView->addValue ("grp", juce::String (m.userGroup ()));
    if (m.incomplete)
        eventView->addValue ("", "(incomplete)");
    addData (m.payload);
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onSysex8Message (const scope::Sysex8Message& m)
{
    eventView->setEvent (scope::messageName (m));
    eventView->addValue ("grp", juce::String (m.userGroup ()));
    eventView->addValue ("sid", juce::String (m.streamId ()));
    if (m.incomplete)
        eventView->addValue ("", "(incomplete)");
    addData (m.payload);
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onMixedDataSetMessage (const scope::MixedDataSetMessage& m)
{
    eventView->setEvent (scope::messageName (m));
    eventView->addValue ("grp", juce::String (m.userGroup ()));
    eventView->addValue ("id", juce::String (m.mdsId ()));
    eventView->addValue ("mfr", juce::String::toHexString (m.manufacturerId ()));
    eventView->addValue ("dev", juce::String::toHexString (m.deviceId ()));
    eventView->addValue ("sub1", juce::String::toHexString (m.subId1 ()));
    eventView->addValue ("sub2", juce::String::toHexString (m.subId2 ()));
    if (m.incomplete)
        eventView->addValue ("", "(incomplete)");
    addData (m.payload);
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onFlexDataTextMessage (const scope::TextMessage& m)
{
    eventView->setEvent (scope::messageName (m));
    eventView->addValue ("grp", juce::String (m.userGroup ()));
    eventView->addValue ("ch", juce::String (m.channel () + 1));
    eventView->addValue ("text", textOf (m));
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onStreamTextMessage (const scope::TextMessage& m)
{
    eventView->setEvent (scope::messageName (m));
    if (m.status () == StreamStatus::functionBlockNameNotification)
        eventView->addValue ("fb", juce::String (m.functionBlockNumber ()));
    eventView->addValue ("text", textOf (m));
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onPeMessage (const scope::PeMessage& m)
{
    const auto rawFormat = pc.eventViewContext.valueFormatType.get ();
    const auto fmt       = (rawFormat == ValueFormatType::Decimal) ? ValueFormatType::Decimal : ValueFormatType::Hex;

    eventView->setEvent (scope::messageName (m));
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (m.userGroup ()));
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addValue ("request ID", formatValue (static_cast<uint32_t> (m.requestId ()), 8, fmt));
    eventView->addValue ("", peChunkInfo (m));

    // header: one value per top-level property
    if (!m.headerData ().empty ())
    {
        eventView->addLine ();
        const auto header = m.header ();
        if (auto* obj = header.getDynamicObject ())
        {
            for (const auto& prop : obj->getProperties ())
                eventView->addValue (prop.name.toString (), prop.value.isString ()
                                                                ? prop.value.toString ()
                                                                : juce::JSON::toString (prop.value, true));
        }
        else
        {
            eventView->addValue ("header", textOf (m.headerData ()) + " (not a JSON object)");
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
    eventView->addLine ();

    const auto decoded = m.decodedData ();
    if (decoded.error.isNotEmpty ())
    {
        eventView->addValue ("data", decoded.error + ", " + juce::String (raw.size ()) + " bytes");
        return;
    }

    if (m.isJson ())
    {
        const auto body = m.body ();
        if (body.isVoid ())
            addWrappable (eventView, "data", cutToLine (textOf (decoded.bytes), decoded.bytes.size ()) + " (not JSON)");
        else
            addWrappable (eventView, "data", cutToLine (juce::JSON::toString (body, true), decoded.bytes.size ()));
        return;
    }

    // other media types: what it is, how big, and how it starts
    constexpr size_t previewBytes = 16;
    juce::String preview;
    for (size_t i = 0; i < std::min (previewBytes, decoded.bytes.size ()); ++i)
        preview += (i > 0 ? " " : "") + formatValue (decoded.bytes[i], 8, ValueFormatType::Hex);
    if (decoded.bytes.size () > previewBytes)
        preview += juce::String::fromUTF8 (" \u2026");
    eventView->addValue ("data", m.mediaType () + ", " + juce::String (decoded.bytes.size ()) + " bytes");
    eventView->addValue ("", preview);
}
