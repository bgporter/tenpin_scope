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

#include "eventListViewCiHandler.h"

#include "midi/ci/discovery.h"
#include "midi/ci/management.h"
#include "midi/ci/processInquiry.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"
#include "midi/capture/capture.h"
#include "view/ciFormat.h"
#include "view/recordRenderer.h"
#include "view/eventNameUtils.h"
#include "view/row.h"

using namespace scope;

namespace
{
juce::String formatManufacturerId (int byte0, int byte1, int byte2)
{
    if (byte0 != 0)
        return formatValue (static_cast<uint32_t> (byte0), 8, ValueFormatType::Hex);
    return formatValue (0u, 8, ValueFormatType::Hex) + " " +
           formatValue (static_cast<uint32_t> (byte1), 8, ValueFormatType::Hex) + " " +
           formatValue (static_cast<uint32_t> (byte2), 8, ValueFormatType::Hex);
}

juce::String formatProfileId (const ProfileId& p)
{
    auto hex = [] (uint8_t b) { return formatValue (static_cast<uint32_t> (b), 8, ValueFormatType::Hex); };
    if (p.isStandardDefined ())
        return "(std) bank: " + hex (p.byte2) + " number: " + hex (p.byte3) + " version: " + hex (p.byte4) +
               " level: " + hex (p.byte5);
    return "(mfr) id: " + hex (p.byte1) + " " + hex (p.byte2) + " " + hex (p.byte3) + " info: " + hex (p.byte4) + " " +
           hex (p.byte5);
}

juce::String formatCiCategories (int bitmap)
{
    juce::StringArray names;
    if (bitmap & CiCategory::protocolNegotiation)
        names.add ("Protocol");
    if (bitmap & CiCategory::profileConfiguration)
        names.add ("Profile");
    if (bitmap & CiCategory::propertyExchange)
        names.add ("Property");
    if (bitmap & CiCategory::processInquiry)
        names.add ("Process");
    return names.isEmpty () ? juce::String ("none") : names.joinIntoString (", ");
}

// Adds the fields shared by both Discovery Inquiry and Discovery Reply.
// Works with any struct that has the discovery field members.
template <typename T> void addDiscoveryCommonFields (RowBuilder* view, const T& m, ValueFormatType fmt)
{
    view->addValue ("device ID", formatDeviceId (m.deviceId ()));
    view->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    view->addLine ();
    view->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    view->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    view->addLine ();
    view->addValue ("manufacturer ID", formatManufacturerId (m.identity ().manufacturer[0], m.identity ().manufacturer[1],
                                                             m.identity ().manufacturer[2]));
    view->addLine ();
    view->addValue ("device family", formatValue (static_cast<uint32_t> (((m.identity ().family >> 7) & 0x7F)), 7, fmt) + " " +
                                         formatValue (static_cast<uint32_t> ((m.identity ().family & 0x7F)), 7, fmt));
    view->addValue ("device model", formatValue (static_cast<uint32_t> (((m.identity ().model >> 7) & 0x7F)), 7, fmt) + " " +
                                        formatValue (static_cast<uint32_t> ((m.identity ().model & 0x7F)), 7, fmt));
    view->addValue ("sw revision", juce::String (m.identity ().revision[0]) + "." + juce::String (m.identity ().revision[1]) +
                                       "." + juce::String (m.identity ().revision[2]) + "." +
                                       juce::String (m.identity ().revision[3]));
    view->addLine ();
    view->addValue ("CI categories", formatCiCategories (m.ciCategories ()));
    view->addValue ("maximum size", formatValue (static_cast<uint32_t> (m.maxSysexSize ()), 28, fmt));
}

template <typename T> void addExtraData (RowBuilder* view, const T& m)
{
    if (auto extra = m.extraData (); !extra.empty ())
    {
        view->addValue ("extra", "");
        for (size_t i = 0; i < extra.size (); ++i)
            view->addValue ("", formatValue (extra[i], 8, ValueFormatType::Hex));
    }
}

template <typename T>
void displayAckNak (RowBuilder* view, const juce::String& title, const T& m, ValueFormatType fmt)
{
    view->setEvent (title);
    view->addValue ("device ID", formatDeviceId (m.deviceId ()));
    view->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    view->addLine ();
    view->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    view->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    view->addLine ();
    view->addValue ("orig sub-ID",
                    formatValue (static_cast<uint32_t> (m.originalSubId ()), 8, ValueFormatType::Hex));
    view->addValue ("status", formatValue (static_cast<uint32_t> (m.statusCode ()), 8, fmt));
    view->addValue ("status data", formatValue (static_cast<uint32_t> (m.statusData ()), 8, fmt));
    view->addLine ();
    view->addValue ("details",
                    formatValue (static_cast<uint32_t> (m.detail (0)), 8, ValueFormatType::Hex) + " " +
                        formatValue (static_cast<uint32_t> (m.detail (1)), 8, ValueFormatType::Hex) + " " +
                        formatValue (static_cast<uint32_t> (m.detail (2)), 8, ValueFormatType::Hex) + " " +
                        formatValue (static_cast<uint32_t> (m.detail (3)), 8, ValueFormatType::Hex) + " " +
                        formatValue (static_cast<uint32_t> (m.detail (4)), 8, ValueFormatType::Hex));
    const auto text = juce::String (m.messageText ());
    if (text.isNotEmpty ())
    {
        view->addLine ();
        view->addValue ("message", text);
    }
}
struct BitName
{
    int bit;
    const char* name;
};

/// The names of the set bits in \c bitmap, then any set bits outside \c definedBits as "reserved 0xNN".
juce::String formatBitmap (int bitmap, std::initializer_list<BitName> names, int definedBits)
{
    juce::StringArray parts;
    for (const auto& n : names)
        if (bitmap & n.bit)
            parts.add (n.name);
    if (const int reserved = bitmap & ~definedBits; reserved != 0)
        parts.add ("reserved " + formatValue (static_cast<uint32_t> (reserved), 8, ValueFormatType::Hex));
    return parts.isEmpty () ? juce::String ("none") : parts.joinIntoString (", ");
}

juce::String formatPiFeatures (int bitmap)
{
    return formatBitmap (bitmap, { { CiPiFeature::messageReport, "Message Report" } }, CiPiFeature::definedBits);
}

juce::String formatDataControl (int value)
{
    const auto hex = formatValue (static_cast<uint32_t> (value), 8, ValueFormatType::Hex);
    switch (value)
    {
        case CiPiDataControl::none: return hex + " none (begin/end only)";
        case CiPiDataControl::nonDefault: return hex + " non-default";
        case CiPiDataControl::full: return hex + " full";
        default: return "reserved " + hex;
    }
}

/// One row per MIDI Message Report bitmap; the reserved byte only when it is non-zero.
void addPiBitmaps (RowBuilder* view, const CiPiMessageBitmaps& b)
{
    view->addLine ();
    view->addValue ("system", formatBitmap (b.system,
                                            { { CiPiSystem::mtcQuarterFrame, "MTC Quarter Frame" },
                                              { CiPiSystem::songPosition, "Song Position" },
                                              { CiPiSystem::songSelect, "Song Select" } },
                                            CiPiSystem::definedBits));
    if (b.systemReserved != 0)
    {
        view->addLine ();
        view->addValue ("reserved",
                        formatValue (static_cast<uint32_t> (b.systemReserved), 8, ValueFormatType::Hex));
    }
    view->addLine ();
    view->addValue ("channel", formatBitmap (b.channel,
                                             { { CiPiChannel::pitchBend, "Pitch Bend" },
                                               { CiPiChannel::controlChange, "CC" },
                                               { CiPiChannel::registeredController, "RPN" },
                                               { CiPiChannel::assignableController, "NRPN" },
                                               { CiPiChannel::programChange, "Program Change" },
                                               { CiPiChannel::channelPressure, "Channel Pressure" } },
                                             CiPiChannel::definedBits));
    view->addLine ();
    view->addValue ("note", formatBitmap (b.note,
                                          { { CiPiNote::notes, "Notes" },
                                            { CiPiNote::polyPressure, "Poly Pressure" },
                                            { CiPiNote::perNotePitchBend, "Per-Note Pitch Bend" },
                                            { CiPiNote::registeredPerNoteController, "Registered Per-Note" },
                                            { CiPiNote::assignablePerNoteController, "Assignable Per-Note" } },
                                          CiPiNote::definedBits));
}

/// The rows every CI message starts with: device ID, group, and both MUIDs.
void addCiHeader (RowBuilder* view, const CiMessage& m, ValueFormatType fmt)
{
    view->addValue ("device ID", formatDeviceId (m.deviceId ()));
    view->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    view->addLine ();
    view->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    view->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
}

} // namespace


// ============================================================================

EventListViewCiHandler::EventListViewCiHandler (const scope::Capture& theCapture)
: capture { theCapture }
{
}

EventListViewCiHandler::~EventListViewCiHandler () = default;

Handler::Result EventListViewCiHandler::handle (const scope::Message& e, void* ctx)
{
    if (ctx == nullptr)
        return Handler::Result::notHandled;

    auto* target = static_cast<RecordRenderer::Target*> (ctx);
    row          = &target->row;
    settings     = &target->settings;
    row->setStyle (RowStyle::midiCi, true);

    const auto result = scope::CiHandler::handle (e);

    row      = nullptr;
    settings = nullptr;
    return result;
}

ValueFormatType EventListViewCiHandler::valueFormat () const
{
    const auto fmt = settings->valueFormatType;
    return (fmt == ValueFormatType::Decimal) ? ValueFormatType::Decimal : ValueFormatType::Hex;
}

Handler::Result EventListViewCiHandler::preDispatch (const scope::CiMessage& e)
{
    row->setTime (formatTime (e.timestamp));
    row->setEndpoint (formatEndpoint (capture, e));
    return Handler::Result::ok;
}


Handler::Result EventListViewCiHandler::onCiEndpointInquiry (const scope::CiEndpointInquiry& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Endpoint Inquiry");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("status", formatValue (static_cast<uint32_t> (m.status ()), 8, fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiEndpointReply (const scope::CiEndpointReply& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Endpoint Reply");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("status", formatValue (static_cast<uint32_t> (m.status ()), 8, fmt));
    row->addValue ("prod ID", static_cast<juce::String> (juce::String (m.productInstanceId ())));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiInvalidateMuid (const scope::CiInvalidateMuid& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Invalidate MUID");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("target MUID", formatMuid (m.targetMuid (), fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiNak (const scope::CiNak& m)
{
    displayAckNak (row, "CI NAK", m, valueFormat ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiAck (const scope::CiAck& m)
{
    displayAckNak (row, "CI ACK", m, valueFormat ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeCapabilitiesInquiry (const scope::CiPeCapabilitiesInquiry& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI PE Capabilities Inquiry");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("simultaneous requests", juce::String (m.simultaneousRequests ()));
    if (m.messageFormat () >= 2)
    {
        row->addValue ("PE major version", juce::String (m.majorVersion ()));
        row->addValue ("PE minor version", juce::String (m.minorVersion ()));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeCapabilitiesReply (const scope::CiPeCapabilitiesReply& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI PE Capabilities Reply");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("simultaneous requests", juce::String (m.simultaneousRequests ()));
    if (m.messageFormat () >= 2)
    {
        row->addValue ("PE major version", juce::String (m.majorVersion ()));
        row->addValue ("PE minor version", juce::String (m.minorVersion ()));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeGetPropertyDataInquiry (const scope::CiPeGetPropertyDataInquiry& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI PE Get Property Data");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID",   formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID",   formatMuid (m.destMuid (), fmt));
    row->addValue ("request ID", formatValue (static_cast<uint32_t> (m.requestId ()), 8, fmt));
    row->addLine ();
    if (auto hdr { m.headerData () }; !hdr.empty ())
        row->addValue ("header", juce::String::fromUTF8 (
      reinterpret_cast<const char*> (hdr.data ()), static_cast<int> (hdr.size ())));
    else
        row->addValue ("header", "(empty)");
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeGetPropertyDataReply (const scope::CiPeGetPropertyDataReply& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI PE Get Property Data Reply");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID",   formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID",   formatMuid (m.destMuid (), fmt));
    row->addValue ("request ID", formatValue (static_cast<uint32_t> (m.requestId ()), 8, fmt));
    row->addLine ();
    if (auto hdr { m.headerData () }; !hdr.empty ())
        row->addValue ("header", juce::String::fromUTF8 (
      reinterpret_cast<const char*> (hdr.data ()), static_cast<int> (hdr.size ())));
    else
        row->addValue ("header", "(empty)");
    row->addLine ();
    const int nc = m.numberOfChunks ();
    row->addValue ("chunk", juce::String (m.chunkNumber ()) + " of "
                            + (nc == 0 ? "?" : juce::String (nc)));
    if (auto prop { m.propertyData () }; !prop.empty ())
    {
        row->addValue ("data", juce::String (static_cast<int> (prop.size ())) + " bytes");
        row->addLine ();
        row->addValue ("  value", juce::String::fromUTF8 (
      reinterpret_cast<const char*> (prop.data ()), static_cast<int> (prop.size ())));
    }
    else
    {
        row->addValue ("data", "(empty)");
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeSetPropertyDataInquiry (const scope::CiPeSetPropertyDataInquiry& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI PE Set Property Data");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID",   formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID",   formatMuid (m.destMuid (), fmt));
    row->addValue ("request ID", formatValue (static_cast<uint32_t> (m.requestId ()), 8, fmt));
    row->addLine ();
    if (auto hdr { m.headerData () }; !hdr.empty ())
        row->addValue ("header", juce::String::fromUTF8 (
      reinterpret_cast<const char*> (hdr.data ()), static_cast<int> (hdr.size ())));
    else
        row->addValue ("header", "(empty)");
    row->addLine ();
    const int nc = m.numberOfChunks ();
    row->addValue ("chunk", juce::String (m.chunkNumber ()) + " of "
                            + (nc == 0 ? "?" : juce::String (nc)));
    if (auto prop { m.propertyData () }; !prop.empty ())
    {
        row->addValue ("data", juce::String (static_cast<int> (prop.size ())) + " bytes");
        row->addLine ();
        row->addValue ("  value", juce::String::fromUTF8 (
      reinterpret_cast<const char*> (prop.data ()), static_cast<int> (prop.size ())));
    }
    else
    {
        row->addValue ("data", "(empty)");
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeSetPropertyDataReply (const scope::CiPeSetPropertyDataReply& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI PE Set Property Data Reply");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID",   formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID",   formatMuid (m.destMuid (), fmt));
    row->addValue ("request ID", formatValue (static_cast<uint32_t> (m.requestId ()), 8, fmt));
    row->addLine ();
    if (auto hdr { m.headerData () }; !hdr.empty ())
        row->addValue ("header", juce::String::fromUTF8 (
      reinterpret_cast<const char*> (hdr.data ()), static_cast<int> (hdr.size ())));
    else
        row->addValue ("header", "(empty)");
    return Handler::Result::ok;
}

static Handler::Result displayPeSubscription (RowBuilder* row, const juce::String& eventName,
                                              int deviceId, int userGroup,
                                              int sourceMuid, int destMuid, int reqId,
                                              std::span<const uint8_t> headerData, int numChunks, int chunkNum,
                                              std::span<const uint8_t> propData, ValueFormatType fmt)
{
    row->setEvent (eventName);
    row->addValue ("device ID", formatDeviceId (deviceId));
    row->addValue ("grp", juce::String (userGroup));
    row->addLine ();
    row->addValue ("src MUID",   formatMuid (sourceMuid, fmt));
    row->addValue ("dst MUID",   formatMuid (destMuid, fmt));
    row->addValue ("request ID", formatValue (static_cast<uint32_t> (reqId), 8, fmt));
    row->addLine ();
    if (auto hdr { headerData }; !hdr.empty ())
        row->addValue ("header", juce::String::fromUTF8 (
      reinterpret_cast<const char*> (hdr.data ()), static_cast<int> (hdr.size ())));
    else
        row->addValue ("header", "(empty)");
    row->addLine ();
    row->addValue ("chunk", juce::String (chunkNum) + " of "
                            + (numChunks == 0 ? "?" : juce::String (numChunks)));
    if (auto prop { propData }; !prop.empty ())
    {
        row->addValue ("data", juce::String (static_cast<int> (prop.size ())) + " bytes");
        row->addLine ();
        row->addValue ("  value", juce::String::fromUTF8 (
      reinterpret_cast<const char*> (prop.data ()), static_cast<int> (prop.size ())));
    }
    else
    {
        row->addValue ("data", "(empty)");
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeSubscriptionInquiry (const scope::CiPeSubscriptionInquiry& m)
{
    const auto fmt = valueFormat ();
    return displayPeSubscription (row, "CI PE Subscription",
                                  m.deviceId (), static_cast<int> (m.userGroup ()),
                                  m.sourceMuid (), m.destMuid (), m.requestId (),
                                  m.headerData (), m.numberOfChunks (),
                                  m.chunkNumber (), m.propertyData (), fmt);
}

Handler::Result EventListViewCiHandler::onCiPeSubscriptionReply (const scope::CiPeSubscriptionReply& m)
{
    const auto fmt = valueFormat ();
    return displayPeSubscription (row, "CI PE Subscription Reply",
                                  m.deviceId (), static_cast<int> (m.userGroup ()),
                                  m.sourceMuid (), m.destMuid (), m.requestId (),
                                  m.headerData (), m.numberOfChunks (),
                                  m.chunkNumber (), m.propertyData (), fmt);
}

Handler::Result EventListViewCiHandler::onCiPeNotify (const scope::CiPeNotify& m)
{
    // Notify (0x3F) is deprecated in MIDI-CI v1.1; ACK/NAK should be used instead.
    // Displayed for backward compatibility with legacy devices.
    const auto fmt = valueFormat ();
    return displayPeSubscription (row, "CI PE Notify (deprecated)",
                                  m.deviceId (), static_cast<int> (m.userGroup ()),
                                  m.sourceMuid (), m.destMuid (), m.requestId (),
                                  m.headerData (), m.numberOfChunks (),
                                  m.chunkNumber (), m.propertyData (), fmt);
}

Handler::Result EventListViewCiHandler::onCiPiCapabilitiesInquiry (const scope::CiPiCapabilitiesInquiry& m)
{
    row->setEvent ("CI PI Capabilities Inquiry");
    addCiHeader (row, m, valueFormat ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiCapabilitiesReply (const scope::CiPiCapabilitiesReply& m)
{
    row->setEvent ("CI PI Capabilities Reply");
    addCiHeader (row, m, valueFormat ());
    row->addLine ();
    row->addValue ("features", formatPiFeatures (m.features ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiMessageReportInquiry (const scope::CiPiMessageReportInquiry& m)
{
    row->setEvent ("CI PI Message Report Inquiry");
    addCiHeader (row, m, valueFormat ());
    row->addLine ();
    row->addValue ("data control", formatDataControl (m.dataControl ()));
    addPiBitmaps (row, m.bitmaps ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiMessageReportReply (const scope::CiPiMessageReportReply& m)
{
    row->setEvent ("CI PI Message Report Reply");
    addCiHeader (row, m, valueFormat ());
    addPiBitmaps (row, m.bitmaps ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiMessageReportEnd (const scope::CiPiMessageReportEnd& m)
{
    row->setEvent ("CI PI Message Report End");
    addCiHeader (row, m, valueFormat ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileInquiry (const scope::CiProfileInquiry& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Profile Inquiry");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileInquiryReply (const scope::CiProfileInquiryReply& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Profile Inquiry Reply");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();

    const int cep = m.enabledCount ();
    row->addValue ("enabled", juce::String (cep));
    const juce::String indent ("   ");
    for (int i = 0; i < cep; ++i)
    {
        row->addLine ();
        row->addValue (indent + juce::String (i + 1) + ".", formatProfileId (m.enabled (i)));
    }

    row->addLine ();
    const int cdp = m.disabledCount ();
    row->addValue ("disabled", juce::String (cdp));
    for (int i = 0; i < cdp; ++i)
    {
        row->addLine ();
        row->addValue (indent + juce::String (i + 1) + ".", formatProfileId (m.disabled (i)));
    }

    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileSetOn (const scope::CiProfileSetOn& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Set Profile On");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("profile",   formatProfileId (m.profile ()));
    if (m.messageFormat () >= 2)
        row->addValue ("channels", formatValue (static_cast<uint32_t> (m.numChannels ()), 14, fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileSetOff (const scope::CiProfileSetOff& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Set Profile Off");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("profile", formatProfileId (m.profile ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileEnabled (const scope::CiProfileEnabled& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Profile Enabled");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("profile", formatProfileId (m.profile ()));
    if (m.messageFormat () >= 2)
        row->addValue ("channels", formatValue (static_cast<uint32_t> (m.numChannels ()), 14, fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileDisabled (const scope::CiProfileDisabled& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Profile Disabled");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("profile",  formatProfileId (m.profile ()));
    if (m.messageFormat () >= 2)
        row->addValue ("channels", formatValue (static_cast<uint32_t> (m.numChannels ()), 14, fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileAdded (const scope::CiProfileAdded& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Profile Added");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("profile", formatProfileId (m.profile ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileRemoved (const scope::CiProfileRemoved& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Profile Removed");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("profile", formatProfileId (m.profile ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileDetailsInquiry (const scope::CiProfileDetailsInquiry& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Profile Details Inquiry");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("profile", formatProfileId (m.profile ()));
    row->addValue ("target",  formatValue (static_cast<uint32_t> (m.inquiryTarget ()), 8, ValueFormatType::Hex) +
                                  (m.isRegisteredTarget () ? "  (registered)" : "  (profile-specific)"));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileDetailsInquiryReply (const scope::CiProfileDetailsInquiryReply& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Profile Details Reply");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("profile", formatProfileId (m.profile ()));
    row->addValue ("target",  formatValue (static_cast<uint32_t> (m.inquiryTarget ()), 8, ValueFormatType::Hex) +
                                  (m.isRegisteredTarget () ? "  (registered)" : "  (profile-specific)"));

    if (auto data = m.targetData (); !data.empty ())
    {
        row->addLine ();
        row->addValue ("data", "");
        for (size_t i = 0; i < data.size (); ++i)
            row->addValue ("", formatValue (data[i], 8, ValueFormatType::Hex));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileSpecificData (const scope::CiProfileSpecificData& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Profile Specific Data");
    row->addValue ("device ID", formatDeviceId (m.deviceId ()));
    row->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    row->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    row->addLine ();
    row->addValue ("profile", formatProfileId (m.profile ()));

    if (auto data = m.profileData (); !data.empty ())
    {
        row->addLine ();
        row->addValue ("data", juce::String (static_cast<int> (data.size ())) + " bytes");
        for (size_t i = 0; i < data.size (); ++i)
            row->addValue ("", formatValue (data[i], 8, ValueFormatType::Hex));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiDiscoveryInquiry (const scope::CiDiscoveryInquiry& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Discovery Inquiry");
    addDiscoveryCommonFields (row, m, fmt);

    if (m.messageFormat () >= 2)
        row->addValue ("path", juce::String (m.outputPathId ()));

    addExtraData (row, m);
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiDiscoveryReply (const scope::CiDiscoveryReply& m)
{
    const auto fmt = valueFormat ();

    row->setEvent ("CI Discovery Reply");
    addDiscoveryCommonFields (row, m, fmt);

    if (m.messageFormat () >= 2)
    {
        row->addValue ("path", juce::String (m.outputPathId ()));
        row->addValue ("fb", juce::String (m.functionBlock ()));
    }

    addExtraData (row, m);
    return Handler::Result::ok;
}
