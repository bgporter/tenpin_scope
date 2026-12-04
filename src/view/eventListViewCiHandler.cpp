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
#include "palette.h"
#include "view/dispatchContext.h"
#include "view/eventNameUtils.h"
#include "view/eventView.h"

using namespace scope;

namespace
{
juce::String formatMuid (int muid, ValueFormatType fmt)
{
    if (muid == ciBroadcastMuid)
        return "broadcast";
    return formatValue (static_cast<uint32_t> (muid), 28, fmt);
}

juce::String formatDeviceId (int deviceId)
{
    if (deviceId == CiDeviceId::functionBlock)
        return "function block";
    if (deviceId == CiDeviceId::group)
        return "group";
    if (deviceId >= 0 && deviceId <= 0x0F)
        return "ch " + juce::String (deviceId + 1);
    return juce::String::toHexString (deviceId);
}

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
template <typename T> void addDiscoveryCommonFields (EventView* view, const T& m, ValueFormatType fmt)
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

template <typename T> void addExtraData (EventView* view, const T& m)
{
    if (auto extra = m.extraData (); !extra.empty ())
    {
        view->addValue ("extra", "");
        for (size_t i = 0; i < extra.size (); ++i)
            view->addValue ("", formatValue (extra[i], 8, ValueFormatType::Hex));
    }
}

template <typename T>
void displayAckNak (EventView* view, const juce::String& title, const T& m, ValueFormatType fmt)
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
void addPiBitmaps (EventView* view, const CiPiMessageBitmaps& b)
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
void addCiHeader (EventView* view, const CiMessage& m, ValueFormatType fmt)
{
    view->addValue ("device ID", formatDeviceId (m.deviceId ()));
    view->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    view->addLine ();
    view->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    view->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
}

} // namespace


// ============================================================================

EventListViewCiHandler::EventListViewCiHandler (AppContext& theAppContext)
: appContext { theAppContext }
, pc { theAppContext }
{
}

EventListViewCiHandler::~EventListViewCiHandler () {}

Handler::Result EventListViewCiHandler::handle (const scope::Message& e, void* ctx)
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
        eventView->setColors (static_cast<juce::Colour> (pal.umpBackground.get ()).brighter (0.1f),
                              pal.midiCiLabel.get (), pal.midiCiValue.get (), pal.outline.get ());
    }

    return scope::CiHandler::handle (e);
}

ValueFormatType EventListViewCiHandler::valueFormat () const
{
    const auto fmt = pc.eventViewContext.valueFormatType.get ();
    return (fmt == ValueFormatType::Decimal) ? ValueFormatType::Decimal : ValueFormatType::Hex;
}

Handler::Result EventListViewCiHandler::preDispatch (const scope::CiMessage& e)
{
    if (!eventView)
        return Handler::Result::notHandled;
    eventView->setTime (formatTime (e.timestamp));
    eventView->setEndpoint (formatEndpoint (*appContext.capture, e));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::postDispatch (const scope::CiMessage& /*e*/, Handler::Result pendingResult)
{
    if (pendingResult == Handler::Result::ok)
        eventView->sizeToWidth (currentWidth);
    return pendingResult;
}

Handler::Result EventListViewCiHandler::onCiEndpointInquiry (const scope::CiEndpointInquiry& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Endpoint Inquiry");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("status", formatValue (static_cast<uint32_t> (m.status ()), 8, fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiEndpointReply (const scope::CiEndpointReply& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Endpoint Reply");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("status", formatValue (static_cast<uint32_t> (m.status ()), 8, fmt));
    eventView->addValue ("prod ID", static_cast<juce::String> (juce::String (m.productInstanceId ())));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiInvalidateMuid (const scope::CiInvalidateMuid& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Invalidate MUID");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("target MUID", formatMuid (m.targetMuid (), fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiNak (const scope::CiNak& m)
{
    displayAckNak (eventView, "CI NAK", m, valueFormat ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiAck (const scope::CiAck& m)
{
    displayAckNak (eventView, "CI ACK", m, valueFormat ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeCapabilitiesInquiry (const scope::CiPeCapabilitiesInquiry& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI PE Capabilities Inquiry");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("simultaneous requests", juce::String (m.simultaneousRequests ()));
    if (m.messageFormat () >= 2)
    {
        eventView->addValue ("PE major version", juce::String (m.majorVersion ()));
        eventView->addValue ("PE minor version", juce::String (m.minorVersion ()));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeCapabilitiesReply (const scope::CiPeCapabilitiesReply& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI PE Capabilities Reply");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("simultaneous requests", juce::String (m.simultaneousRequests ()));
    if (m.messageFormat () >= 2)
    {
        eventView->addValue ("PE major version", juce::String (m.majorVersion ()));
        eventView->addValue ("PE minor version", juce::String (m.minorVersion ()));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeGetPropertyDataInquiry (const scope::CiPeGetPropertyDataInquiry& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI PE Get Property Data");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID",   formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID",   formatMuid (m.destMuid (), fmt));
    eventView->addValue ("request ID", formatValue (static_cast<uint32_t> (m.requestId ()), 8, fmt));
    eventView->addLine ();
    if (auto hdr { m.headerData () }; !hdr.empty ())
        eventView->addValue ("header", juce::String::fromUTF8 (
            reinterpret_cast<const char*> (hdr.data ()), static_cast<int> (hdr.size ())));
    else
        eventView->addValue ("header", "(empty)");
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeGetPropertyDataReply (const scope::CiPeGetPropertyDataReply& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI PE Get Property Data Reply");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID",   formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID",   formatMuid (m.destMuid (), fmt));
    eventView->addValue ("request ID", formatValue (static_cast<uint32_t> (m.requestId ()), 8, fmt));
    eventView->addLine ();
    if (auto hdr { m.headerData () }; !hdr.empty ())
        eventView->addValue ("header", juce::String::fromUTF8 (
            reinterpret_cast<const char*> (hdr.data ()), static_cast<int> (hdr.size ())));
    else
        eventView->addValue ("header", "(empty)");
    eventView->addLine ();
    const int nc = m.numberOfChunks ();
    eventView->addValue ("chunk", juce::String (m.chunkNumber ()) + " of "
                                  + (nc == 0 ? "?" : juce::String (nc)));
    if (auto prop { m.propertyData () }; !prop.empty ())
    {
        eventView->addValue ("data", juce::String (static_cast<int> (prop.size ())) + " bytes");
        eventView->addLine ();
        eventView->addValue ("  value", juce::String::fromUTF8 (
            reinterpret_cast<const char*> (prop.data ()), static_cast<int> (prop.size ())));
    }
    else
    {
        eventView->addValue ("data", "(empty)");
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeSetPropertyDataInquiry (const scope::CiPeSetPropertyDataInquiry& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI PE Set Property Data");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID",   formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID",   formatMuid (m.destMuid (), fmt));
    eventView->addValue ("request ID", formatValue (static_cast<uint32_t> (m.requestId ()), 8, fmt));
    eventView->addLine ();
    if (auto hdr { m.headerData () }; !hdr.empty ())
        eventView->addValue ("header", juce::String::fromUTF8 (
            reinterpret_cast<const char*> (hdr.data ()), static_cast<int> (hdr.size ())));
    else
        eventView->addValue ("header", "(empty)");
    eventView->addLine ();
    const int nc = m.numberOfChunks ();
    eventView->addValue ("chunk", juce::String (m.chunkNumber ()) + " of "
                                  + (nc == 0 ? "?" : juce::String (nc)));
    if (auto prop { m.propertyData () }; !prop.empty ())
    {
        eventView->addValue ("data", juce::String (static_cast<int> (prop.size ())) + " bytes");
        eventView->addLine ();
        eventView->addValue ("  value", juce::String::fromUTF8 (
            reinterpret_cast<const char*> (prop.data ()), static_cast<int> (prop.size ())));
    }
    else
    {
        eventView->addValue ("data", "(empty)");
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeSetPropertyDataReply (const scope::CiPeSetPropertyDataReply& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI PE Set Property Data Reply");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID",   formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID",   formatMuid (m.destMuid (), fmt));
    eventView->addValue ("request ID", formatValue (static_cast<uint32_t> (m.requestId ()), 8, fmt));
    eventView->addLine ();
    if (auto hdr { m.headerData () }; !hdr.empty ())
        eventView->addValue ("header", juce::String::fromUTF8 (
            reinterpret_cast<const char*> (hdr.data ()), static_cast<int> (hdr.size ())));
    else
        eventView->addValue ("header", "(empty)");
    return Handler::Result::ok;
}

static Handler::Result displayPeSubscription (EventView* eventView, const juce::String& eventName,
                                              int deviceId, int userGroup,
                                              int sourceMuid, int destMuid, int reqId,
                                              std::span<const uint8_t> headerData, int numChunks, int chunkNum,
                                              std::span<const uint8_t> propData, ValueFormatType fmt)
{
    eventView->setEvent (eventName);
    eventView->addValue ("device ID", formatDeviceId (deviceId));
    eventView->addValue ("grp", juce::String (userGroup));
    eventView->addLine ();
    eventView->addValue ("src MUID",   formatMuid (sourceMuid, fmt));
    eventView->addValue ("dst MUID",   formatMuid (destMuid, fmt));
    eventView->addValue ("request ID", formatValue (static_cast<uint32_t> (reqId), 8, fmt));
    eventView->addLine ();
    if (auto hdr { headerData }; !hdr.empty ())
        eventView->addValue ("header", juce::String::fromUTF8 (
            reinterpret_cast<const char*> (hdr.data ()), static_cast<int> (hdr.size ())));
    else
        eventView->addValue ("header", "(empty)");
    eventView->addLine ();
    eventView->addValue ("chunk", juce::String (chunkNum) + " of "
                                  + (numChunks == 0 ? "?" : juce::String (numChunks)));
    if (auto prop { propData }; !prop.empty ())
    {
        eventView->addValue ("data", juce::String (static_cast<int> (prop.size ())) + " bytes");
        eventView->addLine ();
        eventView->addValue ("  value", juce::String::fromUTF8 (
            reinterpret_cast<const char*> (prop.data ()), static_cast<int> (prop.size ())));
    }
    else
    {
        eventView->addValue ("data", "(empty)");
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeSubscriptionInquiry (const scope::CiPeSubscriptionInquiry& m)
{
    const auto fmt = valueFormat ();
    return displayPeSubscription (eventView, "CI PE Subscription",
                                  m.deviceId (), static_cast<int> (m.userGroup ()),
                                  m.sourceMuid (), m.destMuid (), m.requestId (),
                                  m.headerData (), m.numberOfChunks (),
                                  m.chunkNumber (), m.propertyData (), fmt);
}

Handler::Result EventListViewCiHandler::onCiPeSubscriptionReply (const scope::CiPeSubscriptionReply& m)
{
    const auto fmt = valueFormat ();
    return displayPeSubscription (eventView, "CI PE Subscription Reply",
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
    return displayPeSubscription (eventView, "CI PE Notify (deprecated)",
                                  m.deviceId (), static_cast<int> (m.userGroup ()),
                                  m.sourceMuid (), m.destMuid (), m.requestId (),
                                  m.headerData (), m.numberOfChunks (),
                                  m.chunkNumber (), m.propertyData (), fmt);
}

Handler::Result EventListViewCiHandler::onCiPiCapabilitiesInquiry (const scope::CiPiCapabilitiesInquiry& m)
{
    eventView->setEvent ("CI PI Capabilities Inquiry");
    addCiHeader (eventView, m, valueFormat ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiCapabilitiesReply (const scope::CiPiCapabilitiesReply& m)
{
    eventView->setEvent ("CI PI Capabilities Reply");
    addCiHeader (eventView, m, valueFormat ());
    eventView->addLine ();
    eventView->addValue ("features", formatPiFeatures (m.features ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiMessageReportInquiry (const scope::CiPiMessageReportInquiry& m)
{
    eventView->setEvent ("CI PI Message Report Inquiry");
    addCiHeader (eventView, m, valueFormat ());
    eventView->addLine ();
    eventView->addValue ("data control", formatDataControl (m.dataControl ()));
    addPiBitmaps (eventView, m.bitmaps ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiMessageReportReply (const scope::CiPiMessageReportReply& m)
{
    eventView->setEvent ("CI PI Message Report Reply");
    addCiHeader (eventView, m, valueFormat ());
    addPiBitmaps (eventView, m.bitmaps ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiMessageReportEnd (const scope::CiPiMessageReportEnd& m)
{
    eventView->setEvent ("CI PI Message Report End");
    addCiHeader (eventView, m, valueFormat ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileInquiry (const scope::CiProfileInquiry& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Profile Inquiry");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileInquiryReply (const scope::CiProfileInquiryReply& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Profile Inquiry Reply");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp", juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();

    const int cep = m.enabledCount ();
    eventView->addValue ("enabled", juce::String (cep));
    const juce::String indent ("   ");
    for (int i = 0; i < cep; ++i)
    {
        eventView->addLine ();
        eventView->addValue (indent + juce::String (i + 1) + ".", formatProfileId (m.enabled (i)));
    }

    eventView->addLine ();
    const int cdp = m.disabledCount ();
    eventView->addValue ("disabled", juce::String (cdp));
    for (int i = 0; i < cdp; ++i)
    {
        eventView->addLine ();
        eventView->addValue (indent + juce::String (i + 1) + ".", formatProfileId (m.disabled (i)));
    }

    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileSetOn (const scope::CiProfileSetOn& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Set Profile On");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("profile",   formatProfileId (m.profile ()));
    if (m.messageFormat () >= 2)
        eventView->addValue ("channels", formatValue (static_cast<uint32_t> (m.numChannels ()), 14, fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileSetOff (const scope::CiProfileSetOff& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Set Profile Off");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("profile", formatProfileId (m.profile ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileEnabled (const scope::CiProfileEnabled& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Profile Enabled");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("profile", formatProfileId (m.profile ()));
    if (m.messageFormat () >= 2)
        eventView->addValue ("channels", formatValue (static_cast<uint32_t> (m.numChannels ()), 14, fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileDisabled (const scope::CiProfileDisabled& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Profile Disabled");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("profile",  formatProfileId (m.profile ()));
    if (m.messageFormat () >= 2)
        eventView->addValue ("channels", formatValue (static_cast<uint32_t> (m.numChannels ()), 14, fmt));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileAdded (const scope::CiProfileAdded& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Profile Added");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("profile", formatProfileId (m.profile ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileRemoved (const scope::CiProfileRemoved& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Profile Removed");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("profile", formatProfileId (m.profile ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileDetailsInquiry (const scope::CiProfileDetailsInquiry& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Profile Details Inquiry");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("profile", formatProfileId (m.profile ()));
    eventView->addValue ("target",  formatValue (static_cast<uint32_t> (m.inquiryTarget ()), 8, ValueFormatType::Hex) +
                                        (m.isRegisteredTarget () ? "  (registered)" : "  (profile-specific)"));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileDetailsInquiryReply (const scope::CiProfileDetailsInquiryReply& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Profile Details Reply");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("profile", formatProfileId (m.profile ()));
    eventView->addValue ("target",  formatValue (static_cast<uint32_t> (m.inquiryTarget ()), 8, ValueFormatType::Hex) +
                                        (m.isRegisteredTarget () ? "  (registered)" : "  (profile-specific)"));

    if (auto data = m.targetData (); !data.empty ())
    {
        eventView->addLine ();
        eventView->addValue ("data", "");
        for (size_t i = 0; i < data.size (); ++i)
            eventView->addValue ("", formatValue (data[i], 8, ValueFormatType::Hex));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileSpecificData (const scope::CiProfileSpecificData& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Profile Specific Data");
    eventView->addValue ("device ID", formatDeviceId (m.deviceId ()));
    eventView->addValue ("grp",       juce::String (static_cast<int> (m.userGroup ())));
    eventView->addLine ();
    eventView->addValue ("src MUID", formatMuid (m.sourceMuid (), fmt));
    eventView->addValue ("dst MUID", formatMuid (m.destMuid (), fmt));
    eventView->addLine ();
    eventView->addValue ("profile", formatProfileId (m.profile ()));

    if (auto data = m.profileData (); !data.empty ())
    {
        eventView->addLine ();
        eventView->addValue ("data", juce::String (static_cast<int> (data.size ())) + " bytes");
        for (size_t i = 0; i < data.size (); ++i)
            eventView->addValue ("", formatValue (data[i], 8, ValueFormatType::Hex));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiDiscoveryInquiry (const scope::CiDiscoveryInquiry& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Discovery Inquiry");
    addDiscoveryCommonFields (eventView, m, fmt);

    if (m.messageFormat () >= 2)
        eventView->addValue ("path", juce::String (m.outputPathId ()));

    addExtraData (eventView, m);
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiDiscoveryReply (const scope::CiDiscoveryReply& m)
{
    const auto fmt = valueFormat ();

    eventView->setEvent ("CI Discovery Reply");
    addDiscoveryCommonFields (eventView, m, fmt);

    if (m.messageFormat () >= 2)
    {
        eventView->addValue ("path", juce::String (m.outputPathId ()));
        eventView->addValue ("fb", juce::String (m.functionBlock ()));
    }

    addExtraData (eventView, m);
    return Handler::Result::ok;
}
