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
#include "view/peFields.h"
#include "view/recordRenderer.h"
#include "midi/message/messageName.h"
#include "midi/profile/profileRegistry.h"
#include "view/valueFormat.h"
#include "view/row.h"

using namespace scope;

namespace
{
/// A Profile ID in the pieces a row may wrap between: the words of its name if the app knows it, then each of its
/// parts with what it is.
juce::StringArray formatProfileId (const ProfileId& p)
{
    auto id = [] (uint8_t b) { return fmt::identifier (b, 7); };
    if (!p.isStandardDefined ())
        return { "(mfr) id: " + id (p.byte1) + " " + id (p.byte2) + " " + id (p.byte3),
                 "info: " + id (p.byte4) + " " + id (p.byte5) };

    juce::StringArray pieces;
    pieces.addTokens (juce::String (ProfileRegistry::standard ().name (p)), " ", "");
    pieces.removeEmptyStrings ();
    // on the name's last word, so a screen reader does not pause before it
    if (pieces.isEmpty ())
        pieces.add ("(std)");
    else
        pieces.getReference (pieces.size () - 1) << " (std)";
    pieces.addArray ({ "bank: " + id (p.byte2), "number: " + id (p.byte3), "version: " + id (p.byte4),
                       "level: " + id (p.byte5) });
    return pieces;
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
template <typename T> void addDiscoveryCommonFields (RowBuilder* view, const T& m)
{
    const auto& identity = m.identity ();
    peFields::addCiAddress (*view, m);
    view->addLine ();
    view->addValue ("manufacturer ID",
                    fmt::manufacturerId (identity.manufacturer[0], identity.manufacturer[1], identity.manufacturer[2]));
    view->addLine ();
    view->addValue ("device family", fmt::identifier (static_cast<uint32_t> (identity.family), 14));
    view->addValue ("device model", fmt::identifier (static_cast<uint32_t> (identity.model), 14));
    const uint8_t revision[] { static_cast<uint8_t> (identity.revision[0]), static_cast<uint8_t> (identity.revision[1]),
                               static_cast<uint8_t> (identity.revision[2]), static_cast<uint8_t> (identity.revision[3]) };
    view->addValue ("sw revision", fmt::identifierBytes (revision));
    view->addLine ();
    view->addValue ("CI categories", formatCiCategories (m.ciCategories ()));
    view->addValue ("maximum size", fmt::number (m.maxSysexSize ()));
}

template <typename T> void addExtraData (RowBuilder* view, const T& m, const fmt::Settings& settings)
{
    if (auto extra = m.extraData (); !extra.empty ())
        view->addData ("extra", extra, settings);
}

template <typename T> void displayAckNak (RowBuilder* view, const T& m, const fmt::Settings& settings)
{
    view->setEvent (scope::messageName (m));
    peFields::addCiAddress (*view, m);
    view->addLine ();
    view->addValue ("orig sub-ID", fmt::identifier (static_cast<uint32_t> (m.originalSubId ()), 7));
    view->addValue ("status", fmt::identifier (static_cast<uint32_t> (m.statusCode ()), 7));
    view->addValue ("status data", fmt::number (m.statusData ()));
    view->addLine ();
    const uint8_t details[] { static_cast<uint8_t> (m.detail (0)), static_cast<uint8_t> (m.detail (1)),
                              static_cast<uint8_t> (m.detail (2)), static_cast<uint8_t> (m.detail (3)),
                              static_cast<uint8_t> (m.detail (4)) };
    view->addData ("details", details, settings);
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

/// The names of the set bits in \c bitmap, then any set bits outside \c definedBits as "Reserved (0xNN)".
juce::String formatBitmap (int bitmap, std::initializer_list<BitName> names, int definedBits)
{
    juce::StringArray parts;
    for (const auto& n : names)
        if (bitmap & n.bit)
            parts.add (n.name);
    if (const int reserved = bitmap & ~definedBits; reserved != 0)
        parts.add ("Reserved (" + fmt::identifier (static_cast<uint32_t> (reserved), 8) + ")");
    return parts.isEmpty () ? juce::String ("none") : parts.joinIntoString (", ");
}

juce::String formatPiFeatures (int bitmap)
{
    return formatBitmap (bitmap, { { CiPiFeature::messageReport, "Message Report" } }, CiPiFeature::definedBits);
}

juce::String formatDataControl (int value)
{
    const auto n = " (" + fmt::identifier (static_cast<uint32_t> (value), 7) + ")";
    switch (value)
    {
        case CiPiDataControl::none: return "begin/end only" + n;
        case CiPiDataControl::nonDefault: return "non-default" + n;
        case CiPiDataControl::full: return "full" + n;
        default: return "Reserved" + n;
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
        view->addValue ("reserved", fmt::identifier (static_cast<uint32_t> (b.systemReserved), 8));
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

Handler::Result EventListViewCiHandler::preDispatch (const scope::CiMessage& e)
{
    row->setTime (fmt::time (e.timestamp));
    row->setEndpoint (fmt::endpoint (capture, e));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiEndpointInquiry (const scope::CiEndpointInquiry& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addValue ("status", fmt::identifier (static_cast<uint32_t> (m.status ()), 7));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiEndpointReply (const scope::CiEndpointReply& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addValue ("status", fmt::identifier (static_cast<uint32_t> (m.status ()), 7));
    row->addValue ("prod ID", juce::String (m.productInstanceId ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiInvalidateMuid (const scope::CiInvalidateMuid& m)
{
    row->setEvent (scope::messageName (m));
    row->addValue ("device ID", fmt::deviceId (m.deviceId ()));
    row->addValue ("grp", fmt::number (static_cast<int> (m.userGroup ())));
    row->addLine ();
    row->addValue ("src MUID", fmt::muid (m.sourceMuid ()));
    row->addValue ("target MUID", fmt::muid (m.targetMuid ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiNak (const scope::CiNak& m)
{
    displayAckNak (row, m, settings->format);
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiAck (const scope::CiAck& m)
{
    displayAckNak (row, m, settings->format);
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeCapabilitiesInquiry (const scope::CiPeCapabilitiesInquiry& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addValue ("simultaneous requests", fmt::number (m.simultaneousRequests ()));
    if (m.messageFormat () >= 2)
    {
        row->addValue ("PE major version", fmt::number (m.majorVersion ()));
        row->addValue ("PE minor version", fmt::number (m.minorVersion ()));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeCapabilitiesReply (const scope::CiPeCapabilitiesReply& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addValue ("simultaneous requests", fmt::number (m.simultaneousRequests ()));
    if (m.messageFormat () >= 2)
    {
        row->addValue ("PE major version", fmt::number (m.majorVersion ()));
        row->addValue ("PE minor version", fmt::number (m.minorVersion ()));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPeData (const scope::CiPeData& m)
{
    row->setEvent (scope::messageName (m));
    peFields::renderPeChunk (*row, m, settings->format);
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiCapabilitiesInquiry (const scope::CiPiCapabilitiesInquiry& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiCapabilitiesReply (const scope::CiPiCapabilitiesReply& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addValue ("features", formatPiFeatures (m.features ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiMessageReportInquiry (const scope::CiPiMessageReportInquiry& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addValue ("data control", formatDataControl (m.dataControl ()));
    addPiBitmaps (row, m.bitmaps ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiMessageReportReply (const scope::CiPiMessageReportReply& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    addPiBitmaps (row, m.bitmaps ());
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiPiMessageReportEnd (const scope::CiPiMessageReportEnd& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileInquiry (const scope::CiProfileInquiry& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileInquiryReply (const scope::CiProfileInquiryReply& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();

    const int cep = m.enabledCount ();
    row->addValue ("enabled", fmt::number (cep));
    const juce::String indent ("   ");
    for (int i = 0; i < cep; ++i)
    {
        row->addLine ();
        row->addPieces (indent + fmt::number (i + 1) + ".", formatProfileId (m.enabled (i)));
    }

    row->addLine ();
    const int cdp = m.disabledCount ();
    row->addValue ("disabled", fmt::number (cdp));
    for (int i = 0; i < cdp; ++i)
    {
        row->addLine ();
        row->addPieces (indent + fmt::number (i + 1) + ".", formatProfileId (m.disabled (i)));
    }

    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileSetOn (const scope::CiProfileSetOn& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addPieces ("profile", formatProfileId (m.profile ()));
    if (m.messageFormat () >= 2)
        row->addValue ("channels", fmt::number (m.numChannels ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileSetOff (const scope::CiProfileSetOff& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addPieces ("profile", formatProfileId (m.profile ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileEnabled (const scope::CiProfileEnabled& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addPieces ("profile", formatProfileId (m.profile ()));
    if (m.messageFormat () >= 2)
        row->addValue ("channels", fmt::number (m.numChannels ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileDisabled (const scope::CiProfileDisabled& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addPieces ("profile", formatProfileId (m.profile ()));
    if (m.messageFormat () >= 2)
        row->addValue ("channels", fmt::number (m.numChannels ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileAdded (const scope::CiProfileAdded& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addPieces ("profile", formatProfileId (m.profile ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileRemoved (const scope::CiProfileRemoved& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addPieces ("profile", formatProfileId (m.profile ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileDetailsInquiry (const scope::CiProfileDetailsInquiry& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addPieces ("profile", formatProfileId (m.profile ()));
    row->addValue ("target", (m.isRegisteredTarget () ? "registered (" : "profile-specific (")
                                 + fmt::identifier (static_cast<uint32_t> (m.inquiryTarget ()), 7) + ")");
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileDetailsInquiryReply (const scope::CiProfileDetailsInquiryReply& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addPieces ("profile", formatProfileId (m.profile ()));
    row->addValue ("target", (m.isRegisteredTarget () ? "registered (" : "profile-specific (")
                                 + fmt::identifier (static_cast<uint32_t> (m.inquiryTarget ()), 7) + ")");

    if (auto data = m.targetData (); !data.empty ())
    {
        row->addLine ();
        row->addData ("data", data, settings->format);
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiProfileSpecificData (const scope::CiProfileSpecificData& m)
{
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    row->addLine ();
    row->addPieces ("profile", formatProfileId (m.profile ()));

    if (auto data = m.profileData (); !data.empty ())
    {
        row->addLine ();
        row->addValue ("bytes", fmt::number (static_cast<int> (data.size ())));
        row->addData ("data", data, settings->format);
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiDiscoveryInquiry (const scope::CiDiscoveryInquiry& m)
{
    row->setEvent (scope::messageName (m));
    addDiscoveryCommonFields (row, m);

    if (m.messageFormat () >= 2)
        row->addValue ("path", fmt::number (m.outputPathId ()));

    addExtraData (row, m, settings->format);
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiDiscoveryReply (const scope::CiDiscoveryReply& m)
{
    row->setEvent (scope::messageName (m));
    addDiscoveryCommonFields (row, m);

    if (m.messageFormat () >= 2)
    {
        row->addValue ("path", fmt::number (m.outputPathId ()));
        row->addValue ("fb", fmt::number (m.functionBlock ()));
    }

    addExtraData (row, m, settings->format);
    return Handler::Result::ok;
}

Handler::Result EventListViewCiHandler::onCiMessage (const scope::CiMessage& m)
{
    // a type with no rendering of its own: what every CI message has, then the rest as data
    row->markFallback ();
    row->setEvent (scope::messageName (m));
    peFields::addCiAddress (*row, m);
    if (m.payload.size () > scope::ciHeaderSize)
    {
        row->addLine ();
        row->addData ("data", std::span { m.payload }.subspan (scope::ciHeaderSize), settings->format);
    }
    return Handler::Result::ok;
}
