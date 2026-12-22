// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "midi/handler/handlerResult.h"
#include "midi/ci/discovery.h"
#include "midi/ci/management.h"
#include "midi/ci/processInquiry.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"

namespace scope
{

/**
 * @brief Base class for code that acts on MIDI-CI messages by CI message type.
 *
 * A per-type hook that returns notHandled (the default) falls back to its family hook, and a family hook that
 * returns notHandled falls back to onCiMessage (). The families:
 *  - management: Discovery, Endpoint, Invalidate MUID, ACK, NAK
 *  - profile: 0x20-0x2F
 *  - PE capabilities: 0x30, 0x31
 *  - PE data: 0x34-0x39, 0x3F
 *  - process inquiry: 0x40-0x44
 * Protocol negotiation (0x10-0x15) and unknown types go straight to onCiMessage ().
 */
class CiHandler
{
public:
    virtual ~CiHandler () = default;

    Handler::Result handle (const Message& message);
    virtual Handler::Result handle (const Message& message, void* /*ctx*/) { return handle (message); }

protected:
    Handler::Result defaultResult { Handler::Result::notHandled };

    virtual Handler::Result preDispatch (const CiMessage&) { return Handler::Result::ok; }
    virtual Handler::Result postDispatch (const CiMessage&, Handler::Result pendingResult) { return pendingResult; }

    virtual Handler::Result onCiDiscoveryInquiry (const CiDiscoveryInquiry&) { return defaultResult; }
    virtual Handler::Result onCiDiscoveryReply (const CiDiscoveryReply&) { return defaultResult; }
    virtual Handler::Result onCiEndpointInquiry (const CiEndpointInquiry&) { return defaultResult; }
    virtual Handler::Result onCiEndpointReply (const CiEndpointReply&) { return defaultResult; }
    virtual Handler::Result onCiInvalidateMuid (const CiInvalidateMuid&) { return defaultResult; }
    virtual Handler::Result onCiAck (const CiAck&) { return defaultResult; }
    virtual Handler::Result onCiNak (const CiNak&) { return defaultResult; }

    virtual Handler::Result onCiProfileInquiry (const CiProfileInquiry&) { return defaultResult; }
    virtual Handler::Result onCiProfileInquiryReply (const CiProfileInquiryReply&) { return defaultResult; }
    virtual Handler::Result onCiProfileSetOn (const CiProfileSetOn&) { return defaultResult; }
    virtual Handler::Result onCiProfileSetOff (const CiProfileSetOff&) { return defaultResult; }
    virtual Handler::Result onCiProfileEnabled (const CiProfileEnabled&) { return defaultResult; }
    virtual Handler::Result onCiProfileDisabled (const CiProfileDisabled&) { return defaultResult; }
    virtual Handler::Result onCiProfileAdded (const CiProfileAdded&) { return defaultResult; }
    virtual Handler::Result onCiProfileRemoved (const CiProfileRemoved&) { return defaultResult; }
    virtual Handler::Result onCiProfileDetailsInquiry (const CiProfileDetailsInquiry&) { return defaultResult; }
    virtual Handler::Result onCiProfileDetailsInquiryReply (const CiProfileDetailsInquiryReply&)
    {
        return defaultResult;
    }
    virtual Handler::Result onCiProfileSpecificData (const CiProfileSpecificData&) { return defaultResult; }

    virtual Handler::Result onCiPeCapabilitiesInquiry (const CiPeCapabilitiesInquiry&) { return defaultResult; }
    virtual Handler::Result onCiPeCapabilitiesReply (const CiPeCapabilitiesReply&) { return defaultResult; }
    virtual Handler::Result onCiPeGetPropertyDataInquiry (const CiPeGetPropertyDataInquiry&) { return defaultResult; }
    virtual Handler::Result onCiPeGetPropertyDataReply (const CiPeGetPropertyDataReply&) { return defaultResult; }
    virtual Handler::Result onCiPeSetPropertyDataInquiry (const CiPeSetPropertyDataInquiry&) { return defaultResult; }
    virtual Handler::Result onCiPeSetPropertyDataReply (const CiPeSetPropertyDataReply&) { return defaultResult; }
    virtual Handler::Result onCiPeSubscriptionInquiry (const CiPeSubscriptionInquiry&) { return defaultResult; }
    virtual Handler::Result onCiPeSubscriptionReply (const CiPeSubscriptionReply&) { return defaultResult; }
    virtual Handler::Result onCiPeNotify (const CiPeNotify&) { return defaultResult; }

    virtual Handler::Result onCiPiCapabilitiesInquiry (const CiPiCapabilitiesInquiry&) { return defaultResult; }
    virtual Handler::Result onCiPiCapabilitiesReply (const CiPiCapabilitiesReply&) { return defaultResult; }
    virtual Handler::Result onCiPiMessageReportInquiry (const CiPiMessageReportInquiry&) { return defaultResult; }
    virtual Handler::Result onCiPiMessageReportReply (const CiPiMessageReportReply&) { return defaultResult; }
    virtual Handler::Result onCiPiMessageReportEnd (const CiPiMessageReportEnd&) { return defaultResult; }

    /// @name Family hooks: called when the per-type hook returns notHandled
    ///@{
    virtual Handler::Result onCiManagement (const CiMessage&) { return defaultResult; }
    virtual Handler::Result onCiProfile (const CiMessage&) { return defaultResult; }
    virtual Handler::Result onCiPeCapabilities (const CiPeCapabilities&) { return defaultResult; }
    virtual Handler::Result onCiPeData (const CiPeData&) { return defaultResult; }
    virtual Handler::Result onCiProcessInquiry (const CiMessage&) { return defaultResult; }
    ///@}

    virtual Handler::Result onCiMessage (const CiMessage&) { return defaultResult; }

private:
    /// The family hook for a CI type, or notHandled when it belongs to no family.
    Handler::Result dispatchFamily (const CiMessage& ci);
};

} // namespace scope
