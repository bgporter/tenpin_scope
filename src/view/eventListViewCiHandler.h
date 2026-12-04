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

#pragma once

#include "midi/handler/ciHandler.h"
#include "view/eventNameUtils.h"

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
    Handler::Result onCiPeGetPropertyDataInquiry (const scope::CiPeGetPropertyDataInquiry& m) override;
    Handler::Result onCiPeGetPropertyDataReply   (const scope::CiPeGetPropertyDataReply& m) override;
    Handler::Result onCiPeSetPropertyDataInquiry (const scope::CiPeSetPropertyDataInquiry& m) override;
    Handler::Result onCiPeSetPropertyDataReply   (const scope::CiPeSetPropertyDataReply& m) override;
    Handler::Result onCiPeSubscriptionInquiry    (const scope::CiPeSubscriptionInquiry& m) override;
    Handler::Result onCiPeSubscriptionReply      (const scope::CiPeSubscriptionReply& m) override;
    Handler::Result onCiPeNotify                 (const scope::CiPeNotify& m) override;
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

    ValueFormatType valueFormat () const;

    const scope::Capture& capture;
    // Set only while handle () runs.
    RowBuilder* row { nullptr };
    const RenderSettings* settings { nullptr };
};
