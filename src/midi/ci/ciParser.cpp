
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

#include "ciParser.h"

namespace scope
{
std::optional<Message> classifyCi (const Message& sysex7)
{
    if (sysex7.type != MessageType::sysex7 || sysex7.incomplete || !CiMessage::isCi (sysex7.payload))
        return std::nullopt;
    Message ci { sysex7 };
    ci.type = MessageType::ci;
    return ci;
}

const char* ciTypeName (int ciType)
{
    switch (ciType)
    {
        // protocol negotiation: deprecated in MIDI-CI 1.2, named so older traffic still reads
        case 0x10: return "CI Initiate Protocol Negotiation";
        case 0x11: return "CI Protocol Negotiation Reply";
        case 0x12: return "CI Set New Protocol";
        case 0x13: return "CI Test New Protocol (to responder)";
        case 0x14: return "CI Test New Protocol (to initiator)";
        case 0x15: return "CI Confirmation of New Protocol";

        case CiType::profileInquiry: return "CI Profile Inquiry";
        case CiType::profileInquiryReply: return "CI Profile Inquiry Reply";
        case CiType::profileSetOn: return "CI Set Profile On";
        case CiType::profileSetOff: return "CI Set Profile Off";
        case CiType::profileEnabled: return "CI Profile Enabled";
        case CiType::profileDisabled: return "CI Profile Disabled";
        case CiType::profileAdded: return "CI Profile Added";
        case CiType::profileRemoved: return "CI Profile Removed";
        case CiType::profileDetailsInquiry: return "CI Profile Details Inquiry";
        case CiType::profileDetailsInquiryReply: return "CI Profile Details Reply";
        case CiType::profileSpecificData: return "CI Profile Specific Data";

        case CiType::peCapabilitiesInquiry: return "CI PE Capabilities Inquiry";
        case CiType::peCapabilitiesReply: return "CI PE Capabilities Reply";
        case CiType::peGetPropertyDataInquiry: return "CI PE Get Property Data";
        case CiType::peGetPropertyDataReply: return "CI PE Get Property Data Reply";
        case CiType::peSetPropertyDataInquiry: return "CI PE Set Property Data";
        case CiType::peSetPropertyDataReply: return "CI PE Set Property Data Reply";
        case CiType::peSubscriptionInquiry: return "CI PE Subscription";
        case CiType::peSubscriptionReply: return "CI PE Subscription Reply";
        case CiType::peNotify: return "CI PE Notify (deprecated)";

        case CiType::piCapabilitiesInquiry: return "CI PI Capabilities Inquiry";
        case CiType::piCapabilitiesReply: return "CI PI Capabilities Reply";
        case CiType::piMessageReportInquiry: return "CI PI Message Report Inquiry";
        case CiType::piMessageReportReply: return "CI PI Message Report Reply";
        case CiType::piMessageReportEnd: return "CI PI Message Report End";

        case CiType::discoveryInquiry: return "CI Discovery Inquiry";
        case CiType::discoveryReply: return "CI Discovery Reply";
        case CiType::endpointInquiry: return "CI Endpoint Inquiry";
        case CiType::endpointReply: return "CI Endpoint Reply";
        case CiType::ack: return "CI ACK";
        case CiType::invalidateMuid: return "CI Invalidate MUID";
        case CiType::nak: return "CI NAK";
        default: return nullptr;
    }
}
} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/assembly/sysex7Assembler.h"
#include "midi/ump/sysex7.h"
#include "management.h"
#include "profile.h"
#include "test/test_CiParser.inl"
#endif
