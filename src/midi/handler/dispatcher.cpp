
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

#include <JuceHeader.h>

#include "dispatcher.h"

namespace scope
{

namespace
{
using Result = Handler::Result;
}

Result MessageHandler::handle (const Message& m)
{
    Result result = preDispatch (m);
    if (result == Result::ok)
    {
        result = defaultResult;
        switch (m.type)
        {
            case MessageType::sysex7: result = onSysex7Message (Sysex7Message (m)); break;
            case MessageType::sysex8: result = onSysex8Message (Sysex8Message (m)); break;
            case MessageType::mixedDataSet: result = onMixedDataSetMessage (MixedDataSetMessage (m)); break;
            case MessageType::flexDataText:
                result = onFlexDataTextMessage (TextMessage (m));
                if (result == Result::notHandled)
                    result = onTextMessage (TextMessage (m));
                break;
            case MessageType::streamText:
                result = onStreamTextMessage (TextMessage (m));
                if (result == Result::notHandled)
                    result = onTextMessage (TextMessage (m));
                break;
            case MessageType::propertyExchange: result = onPeMessage (PeMessage (m)); break;
            case MessageType::ci:
            default: break;
        }
        if (result == Result::notHandled)
            result = onMessage (m);
    }
    return postDispatch (m, result);
}

Result CiHandler::handle (const Message& m)
{
    const CiMessage ci { m };
    Result result = preDispatch (ci);
    if (result == Result::ok)
    {
        result = defaultResult;
        switch (ci.ciType ())
        {
            case CiType::discoveryInquiry: result = onCiDiscoveryInquiry (CiDiscoveryInquiry (m)); break;
            case CiType::discoveryReply: result = onCiDiscoveryReply (CiDiscoveryReply (m)); break;
            case CiType::endpointInquiry: result = onCiEndpointInquiry (CiEndpointInquiry (m)); break;
            case CiType::endpointReply: result = onCiEndpointReply (CiEndpointReply (m)); break;
            case CiType::invalidateMuid: result = onCiInvalidateMuid (CiInvalidateMuid (m)); break;
            case CiType::ack: result = onCiAck (CiAck (m)); break;
            case CiType::nak: result = onCiNak (CiNak (m)); break;
            case CiType::profileInquiry: result = onCiProfileInquiry (CiProfileInquiry (m)); break;
            case CiType::profileInquiryReply: result = onCiProfileInquiryReply (CiProfileInquiryReply (m)); break;
            case CiType::profileSetOn: result = onCiProfileSetOn (CiProfileSetOn (m)); break;
            case CiType::profileSetOff: result = onCiProfileSetOff (CiProfileSetOff (m)); break;
            case CiType::profileEnabled: result = onCiProfileEnabled (CiProfileEnabled (m)); break;
            case CiType::profileDisabled: result = onCiProfileDisabled (CiProfileDisabled (m)); break;
            case CiType::profileAdded: result = onCiProfileAdded (CiProfileAdded (m)); break;
            case CiType::profileRemoved: result = onCiProfileRemoved (CiProfileRemoved (m)); break;
            case CiType::profileDetailsInquiry: result = onCiProfileDetailsInquiry (CiProfileDetailsInquiry (m)); break;
            case CiType::profileDetailsInquiryReply:
                result = onCiProfileDetailsInquiryReply (CiProfileDetailsInquiryReply (m));
                break;
            case CiType::profileSpecificData: result = onCiProfileSpecificData (CiProfileSpecificData (m)); break;
            case CiType::peCapabilitiesInquiry: result = onCiPeCapabilitiesInquiry (CiPeCapabilitiesInquiry (m)); break;
            case CiType::peCapabilitiesReply: result = onCiPeCapabilitiesReply (CiPeCapabilitiesReply (m)); break;
            case CiType::peGetPropertyDataInquiry:
                result = onCiPeGetPropertyDataInquiry (CiPeGetPropertyDataInquiry (m));
                break;
            case CiType::peGetPropertyDataReply:
                result = onCiPeGetPropertyDataReply (CiPeGetPropertyDataReply (m));
                break;
            case CiType::peSetPropertyDataInquiry:
                result = onCiPeSetPropertyDataInquiry (CiPeSetPropertyDataInquiry (m));
                break;
            case CiType::peSetPropertyDataReply:
                result = onCiPeSetPropertyDataReply (CiPeSetPropertyDataReply (m));
                break;
            case CiType::peSubscriptionInquiry: result = onCiPeSubscriptionInquiry (CiPeSubscriptionInquiry (m)); break;
            case CiType::peSubscriptionReply: result = onCiPeSubscriptionReply (CiPeSubscriptionReply (m)); break;
            case CiType::peNotify: result = onCiPeNotify (CiPeNotify (m)); break;
            case CiType::piCapabilitiesInquiry: result = onCiPiCapabilitiesInquiry (CiPiCapabilitiesInquiry (m)); break;
            case CiType::piCapabilitiesReply: result = onCiPiCapabilitiesReply (CiPiCapabilitiesReply (m)); break;
            case CiType::piMessageReportInquiry:
                result = onCiPiMessageReportInquiry (CiPiMessageReportInquiry (m));
                break;
            case CiType::piMessageReportReply: result = onCiPiMessageReportReply (CiPiMessageReportReply (m)); break;
            case CiType::piMessageReportEnd: result = onCiPiMessageReportEnd (CiPiMessageReportEnd (m)); break;
            default: break;
        }
        if (result == Result::notHandled)
            result = dispatchFamily (ci);
        if (result == Result::notHandled)
            result = onCiMessage (ci);
    }
    return postDispatch (ci, result);
}

Result CiHandler::dispatchFamily (const CiMessage& ci)
{
    const int type = ci.ciType ();
    switch (type)
    {
        case CiType::discoveryInquiry:
        case CiType::discoveryReply:
        case CiType::endpointInquiry:
        case CiType::endpointReply:
        case CiType::invalidateMuid:
        case CiType::ack:
        case CiType::nak: return onCiManagement (ci);

        case CiType::peCapabilitiesInquiry:
        case CiType::peCapabilitiesReply: return onCiPeCapabilities (CiPeCapabilities (ci));

        case CiType::peGetPropertyDataInquiry:
        case CiType::peGetPropertyDataReply:
        case CiType::peSetPropertyDataInquiry:
        case CiType::peSetPropertyDataReply:
        case CiType::peSubscriptionInquiry:
        case CiType::peSubscriptionReply:
        case CiType::peNotify: return onCiPeData (CiPeData (ci));

        case CiType::piCapabilitiesInquiry:
        case CiType::piCapabilitiesReply:
        case CiType::piMessageReportInquiry:
        case CiType::piMessageReportReply:
        case CiType::piMessageReportEnd: return onCiProcessInquiry (ci);

        default: break;
    }
    if (type >= CiType::profileInquiry && type <= CiType::profileSpecificData)
        return onCiProfile (ci);
    return Result::notHandled;
}

Dispatcher::Dispatcher (std::unique_ptr<PacketHandler> packets, std::unique_ptr<MessageHandler> messages,
                        std::unique_ptr<CiHandler> ci)
: packetHandler { std::move (packets) }
, messageHandler { std::move (messages) }
, ciHandler { std::move (ci) }
{
}

Result Dispatcher::dispatch (const CaptureLog& log, uint64_t sequence, void* ctx)
{
    if (log.kind (sequence) == RecordKind::packet)
        return dispatch (log.packet (sequence), ctx);
    return dispatch (log.message (sequence), ctx);
}

Result Dispatcher::dispatch (const Packet& packet, void* ctx)
{
    return packetHandler ? packetHandler->handle (packet, ctx) : Result::notHandled;
}

Result Dispatcher::dispatch (const Message& message, void* ctx)
{
    if (message.type == MessageType::ci)
        return ciHandler ? ciHandler->handle (message, ctx) : Result::notHandled;
    return messageHandler ? messageHandler->handle (message, ctx) : Result::notHandled;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ci/ciParser.h"
#include "test/test_Dispatcher.inl"
#endif
