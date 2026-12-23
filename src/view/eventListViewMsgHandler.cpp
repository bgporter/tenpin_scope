// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "eventListViewMsgHandler.h"

#include "midi/address.h"
#include "midi/message/messageName.h"
#include "midi/capture/capture.h"
#include "view/peFields.h"
#include "view/recordRenderer.h"
#include "view/valueFormat.h"
#include "view/row.h"

namespace
{
/// \c text without a last character that stops part way through, as the text of a cut-off message may.
std::string_view wholeCharacters (std::string_view text)
{
    // back over the continuation bytes to the byte that starts the last character
    auto start = text.size ();
    while (start > 0 && (static_cast<uint8_t> (text[start - 1]) & 0xC0) == 0x80)
        --start;
    if (start == 0)
        return text;
    const auto first  = static_cast<uint8_t> (text[--start]);
    const size_t size = first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : first >= 0xC0 ? 2 : 1;
    return start + size > text.size () ? text.substr (0, start) : text;
}

juce::String textOf (const scope::TextMessage& m)
{
    const auto text = m.incomplete ? wholeCharacters (m.text ()) : m.text ();
    return juce::String::fromUTF8 (text.data (), static_cast<int> (text.size ()));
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
    row->addData ("data", bytes, settings->format);
}

Handler::Result EventListViewMsgHandler::onSysex7Message (const scope::Sysex7Message& m)
{
    row->setEvent (scope::messageName (m));
    row->addValue ("grp", fmt::number (m.userGroup ()));
    if (!m.payload.empty ())
    {
        const auto& p = m.payload;
        row->addValue ("manufacturer", fmt::manufacturerId (p[0], p.size () > 1 ? p[1] : 0, p.size () > 2 ? p[2] : 0));
    }
    addData (m.payload);
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onSysex8Message (const scope::Sysex8Message& m)
{
    row->setEvent (scope::messageName (m));
    row->addValue ("grp", fmt::number (m.userGroup ()));
    row->addValue ("stream ID", fmt::number (m.streamId ()));
    // the first two bytes, high byte first (M2-104 7.8)
    if (m.payload.size () >= 2)
        row->addValue ("manufacturer", fmt::manufacturerId16 ((m.payload[0] << 8) | m.payload[1]));
    addData (m.payload);
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onMixedDataSetMessage (const scope::MixedDataSetMessage& m)
{
    row->setEvent (scope::messageName (m));
    row->addValue ("grp", fmt::number (m.userGroup ()));
    row->addValue ("MDS ID", fmt::number (m.mdsId ()));
    row->addValue ("manufacturer", fmt::manufacturerId16 (m.manufacturerId ()));
    row->addValue ("device ID", fmt::identifier (static_cast<uint32_t> (m.deviceId ()), 16));
    row->addValue ("sub ID 1", fmt::identifier (static_cast<uint32_t> (m.subId1 ()), 16));
    row->addValue ("sub ID 2", fmt::identifier (static_cast<uint32_t> (m.subId2 ()), 16));
    // three lines: what the set is, the size of the whole, then the data, which may be only the start of it
    row->addLine ();
    row->addValue ("bytes", fmt::number (static_cast<int> (m.payload.size ())));
    row->addValue ("chunks", fmt::number (m.numChunks ()));
    row->addLine ();
    row->addData ("data", m.payload, settings->format, RowBuilder::Wrap::columns);
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onFlexDataTextMessage (const scope::TextMessage& m)
{
    row->setEvent (scope::messageName (m));
    row->addValue ("grp", fmt::number (m.userGroup ()));
    if (const auto channel = scope::channelOf (m))
        row->addValue ("ch", fmt::number (*channel + 1));
    row->addValue ("text", textOf (m));
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onStreamTextMessage (const scope::TextMessage& m)
{
    row->setEvent (scope::messageName (m));
    if (m.status () == StreamStatus::functionBlockNameNotification)
        row->addValue ("function block", fmt::number (m.functionBlockNumber ()));
    row->addValue ("text", textOf (m));
    return Handler::Result::ok;
}

Handler::Result EventListViewMsgHandler::onPeMessage (const scope::PeMessage& m)
{
    row->setEvent (scope::messageName (m));
    peFields::renderPeMessage (*row, m, *settings);
    return Handler::Result::ok;
}
