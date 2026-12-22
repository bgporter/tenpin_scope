// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "midi/handler/ciHandler.h"
#include "view/valueFormat.h"

namespace scope
{
struct Capture;
}
class RowBuilder;
struct RenderSettings;

class EventListViewCiHandler : public scope::CiHandler
{
public:
    explicit EventListViewCiHandler (const scope::Capture& theCapture);
    ~EventListViewCiHandler () override;

    using scope::CiHandler::handle;
    Handler::Result handle (const scope::Message& e, void* ctx) override;

private:
    Handler::Result preDispatch  (const scope::CiMessage& e) override;

    Handler::Result onCiPeCapabilitiesInquiry    (const scope::CiPeCapabilitiesInquiry& m) override;
    Handler::Result onCiPeCapabilitiesReply      (const scope::CiPeCapabilitiesReply& m) override;
    /// Every PE data chunk (0x34-0x39, 0x3F), through the shared PE field renderer.
    Handler::Result onCiPeData                   (const scope::CiPeData& m) override;
    Handler::Result onCiPiCapabilitiesInquiry  (const scope::CiPiCapabilitiesInquiry& m) override;
    Handler::Result onCiPiCapabilitiesReply    (const scope::CiPiCapabilitiesReply& m) override;
    Handler::Result onCiPiMessageReportInquiry (const scope::CiPiMessageReportInquiry& m) override;
    Handler::Result onCiPiMessageReportReply   (const scope::CiPiMessageReportReply& m) override;
    Handler::Result onCiPiMessageReportEnd     (const scope::CiPiMessageReportEnd& m) override;
    Handler::Result onCiProfileInquiry        (const scope::CiProfileInquiry& m) override;
    Handler::Result onCiProfileInquiryReply (const scope::CiProfileInquiryReply& m) override;
    Handler::Result onCiProfileSetOn               (const scope::CiProfileSetOn& m) override;
    Handler::Result onCiProfileSetOff              (const scope::CiProfileSetOff& m) override;
    Handler::Result onCiProfileEnabled             (const scope::CiProfileEnabled& m) override;
    Handler::Result onCiProfileDisabled            (const scope::CiProfileDisabled& m) override;
    Handler::Result onCiProfileAdded               (const scope::CiProfileAdded& m) override;
    Handler::Result onCiProfileRemoved             (const scope::CiProfileRemoved& m) override;
    Handler::Result onCiProfileDetailsInquiry      (const scope::CiProfileDetailsInquiry& m) override;
    Handler::Result onCiProfileDetailsInquiryReply (const scope::CiProfileDetailsInquiryReply& m) override;
    Handler::Result onCiProfileSpecificData        (const scope::CiProfileSpecificData& m) override;
    Handler::Result onCiDiscoveryInquiry    (const scope::CiDiscoveryInquiry& m) override;
    Handler::Result onCiDiscoveryReply      (const scope::CiDiscoveryReply& m) override;
    Handler::Result onCiEndpointInquiry   (const scope::CiEndpointInquiry& m) override;
    Handler::Result onCiEndpointReply     (const scope::CiEndpointReply& m) override;
    Handler::Result onCiInvalidateMuid    (const scope::CiInvalidateMuid& m) override;
    Handler::Result onCiNak              (const scope::CiNak& m) override;
    Handler::Result onCiAck              (const scope::CiAck& m) override;
    /// A CI type with no rendering of its own: its name, address and the rest of its payload as data.
    Handler::Result onCiMessage          (const scope::CiMessage& m) override;

    const scope::Capture& capture;
    // Set only while handle () runs.
    RowBuilder* row { nullptr };
    const RenderSettings* settings { nullptr };
};
