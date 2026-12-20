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

#include "ciResponder.h"

#include <algorithm>

#include "midi/ci/management.h"
#include "midi/ci/peHeader.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"

namespace
{
/// The bits of the Message Format Version reserved for future major revisions (bits 7 to 5; bit 7 is never set in
/// a sysex data byte).
constexpr int kReservedFormatBits { 0x60 };

/// The MIDI-CI message types that answer or report something, never to be answered themselves.
bool isReplyOrReport (int ciType)
{
    using namespace scope::CiType;
    switch (ciType)
    {
        // protocol negotiation, deprecated in MIDI-CI 1.2: its reply, its test toward the initiator, and the
        // confirmation
        case 0x11:
        case 0x14:
        case 0x15:
        case profileInquiryReply:
        case profileEnabled:
        case profileDisabled:
        case profileAdded:
        case profileRemoved:
        case profileDetailsInquiryReply:
        case peCapabilitiesReply:
        case peGetPropertyDataReply:
        case peSetPropertyDataReply:
        case peSubscriptionReply:
        case peNotify:
        case piCapabilitiesReply:
        case piMessageReportReply:
        case piMessageReportEnd:
        case discoveryReply:
        case endpointReply:
        case ack:
        case nak: return true;
        default: return false;
    }
}

/// True for a type in one of the categories MIDI-CI defines (0x10 to 0x4F, and the management messages 0x70 up).
bool isDefinedCategory (int ciType)
{
    return (ciType >= 0x10 && ciType <= 0x4F) || ciType >= 0x70;
}

/// The command of a Property Exchange Subscription message, from its header; nothing if the header is not a JSON
/// object.
std::optional<scope::PeCommand> subscriptionCommand (const scope::Message& message)
{
    const auto header = scope::CiPeData { message }.headerData ();
    const juce::String text { reinterpret_cast<const char*> (header.data ()), header.size () };
    const auto parsed = juce::JSON::parse (text);
    if (!parsed.isObject ())
        return std::nullopt;
    return scope::PeSubscription::parse (parsed).value.command;
}

bool isProfileMessage (int ciType)
{
    return ciType >= 0x20 && ciType <= 0x2F;
}

bool isPeDataMessage (int ciType)
{
    return ciType >= scope::CiType::peGetPropertyDataInquiry && ciType <= scope::CiType::peNotify;
}

/// The fewest bytes a message of this type needs for the app to answer it: those of its fields the answer reads
/// (MIDI-CI 1.1, the oldest format, for Discovery). A Property Exchange message is checked on its own header length.
size_t leastSize (int ciType)
{
    using namespace scope::CiType;
    switch (ciType)
    {
        case discoveryInquiry: return 29;
        case profileSetOn:
        case profileSetOff:
        case profileDetailsInquiry:
        case profileSpecificData: return 18;
        case peCapabilitiesInquiry:
        case piMessageReportInquiry:
        case endpointInquiry: return 14;
        default: return scope::ciHeaderSize;
    }
}

/// The app's MUID; 0 until it is first asked for.
int currentMuid { 0 };
} // namespace

int appMuid ()
{
    if (currentMuid == 0)
        currentMuid = scope::randomMuid ();
    return currentMuid;
}

int renewAppMuid ()
{
    const int old = appMuid ();
    do
        currentMuid = scope::randomMuid ();
    while (currentMuid == old);
    return currentMuid;
}

#if RUN_UNIT_TESTS
void setAppMuid (int muid)
{
    currentMuid = muid;
}
#endif

scope::CiDeviceIdentity appIdentity (const juce::String& version)
{
    scope::CiDeviceIdentity identity;
    identity.manufacturer = { 0x00, 0x03, 0x06 };
    identity.family       = 1;
    identity.model        = 1;
    const auto parts      = juce::StringArray::fromTokens (version, ".", {});
    for (int i = 0; i < 3; ++i)
        identity.revision[static_cast<size_t> (i)] = static_cast<uint8_t> (std::clamp (parts[i].getIntValue (), 0, 127));
    return identity;
}

CiDescription appDescription ()
{
    return { appIdentity (), 0, 512, scope::ciMessageFormatLatest };
}

CiResponder::CiResponder (CiDescription theSelf)
: self { std::move (theSelf) }
{
}

bool CiResponder::isEcho (const scope::CiDiscoveryInquiry& discovery) const
{
    const auto identity = discovery.identity ();
    return identity.manufacturer == self.identity.manufacturer && identity.family == self.identity.family
           && identity.model == self.identity.model && identity.revision == self.identity.revision
           && discovery.ciCategories () == self.categories && discovery.maxSysexSize () == self.maxSysex;
}

CiResponder::Answer CiResponder::answer (const scope::Message& message, int ourMuid, int functionBlock) const
{
    Answer result;
    if (!scope::CiMessage::isCi (message.payload))
        return result;
    const scope::CiMessage ci { message };
    const auto reply = [&] (std::vector<uint8_t> bytes) { result.replies.push_back ({ message.group, std::move (bytes) }); };
    // another device has our MUID: it is invalidated (from it, as we still hold it), and we take a new one
    const auto collision = [&]
    {
        reply (scope::CiInvalidateMuid::make (self.format, ourMuid, ourMuid));
        result.renewMuid = true;
    };

    if (ci.ciType () == scope::CiType::discoveryInquiry)
    {
        if (!ci.isBroadcast () && ci.destMuid () != ourMuid)
            return result;
        if (auto refusal = refuse (message, ourMuid))
        {
            reply (std::move (*refusal));
            return result;
        }
        const scope::CiDiscoveryInquiry discovery { message };
        if (discovery.sourceMuid () == ourMuid)
        {
            // a loopback hands our own Discovery back: that is no collision, and must not make us drop our MUID
            if (isEcho (discovery))
                return result;
            // §5.9.1 Option B: we have used our MUID since we first sent Discovery
            collision ();
            return result;
        }
        reply (scope::CiDiscoveryReply::make (self.format, ourMuid, discovery.sourceMuid (), self.identity,
                                              self.categories, self.maxSysex, discovery.outputPathId (),
                                              functionBlock));
        result.deviceDiscovery = ci.isBroadcast ();
        return result;
    }

    // §5.9.2: a device answering our Discovery with our own MUID
    if (ci.ciType () == scope::CiType::discoveryReply)
    {
        if (ci.destMuid () == ourMuid && ci.sourceMuid () == ourMuid)
            collision ();
        return result;
    }

    if (ci.ciType () == scope::CiType::invalidateMuid)
    {
        const scope::CiInvalidateMuid invalidate { message };
        // §5.9: no reply. One from our own MUID is a device that collided with us (§5.9.1 Option B): ours handed
        // back would carry the MUID we dropped as we sent it.
        if ((!ci.isBroadcast () && ci.destMuid () != ourMuid) || invalidate.size () < 17)
            return result;
        if (invalidate.targetMuid () == ourMuid)
            result.renewMuid = true;
        else
            result.deviceLeft = invalidate.targetMuid ();
        return result;
    }

    // everything else is answered only when it is to us, and is not itself an answer
    if (ci.destMuid () != ourMuid || isReplyOrReport (ci.ciType ()) || !isDefinedCategory (ci.ciType ()))
        return result;
    if (auto refusal = refuse (message, ourMuid))
    {
        reply (std::move (*refusal));
        return result;
    }
    switch (ci.ciType ())
    {
        case scope::CiType::profileInquiry:
            // no profiles, at whatever address it asked about (§7.13)
            reply (scope::CiProfileInquiryReply::make (self.format, ourMuid, ci.sourceMuid (), {}, {}, ci.deviceId ()));
            break;
        case scope::CiType::endpointInquiry:
            // status 0 asks for the Product Instance ID, the only status MIDI-CI defines (§5.8)
            if (const scope::CiEndpointInquiry inquiry { message };
                inquiry.status () == 0 && self.productInstanceId.isNotEmpty ())
                reply (scope::CiEndpointReply::make (self.format, ourMuid, ci.sourceMuid (), 0,
                                                     self.productInstanceId.toStdString ()));
            else
                reply (nak (message, scope::CiNakStatus::messageNotSupported, ourMuid));
            break;
        case scope::CiType::peSubscriptionInquiry:
            // only a "start" asks us for something; the rest are about our own subscriptions
            if (const auto command = subscriptionCommand (message); !command)
                reply (nak (message, scope::CiNakStatus::malformed, ourMuid));
            else if (*command == scope::PeCommand::start)
                reply (nak (message, scope::CiNakStatus::messageNotSupported, ourMuid));
            break;
        default: reply (nak (message, scope::CiNakStatus::messageNotSupported, ourMuid)); break;
    }
    return result;
}

std::optional<std::vector<uint8_t>> CiResponder::refuse (const scope::Message& message, int ourMuid) const
{
    const scope::CiMessage ci { message };
    if ((ci.messageFormat () & kReservedFormatBits) != 0)
        return nak (message, scope::CiNakStatus::versionNotSupported, ourMuid);
    bool malformed = message.size () < leastSize (ci.ciType ());
    if (isPeDataMessage (ci.ciType ()))
    {
        // the header, then the number of chunks and the chunk number
        const size_t declared = message.size () >= 16 ? static_cast<size_t> (message[14] | (message[15] << 7)) : 0;
        malformed             = message.size () < 16 + declared + 4;
    }
    if (malformed)
        return nak (message, scope::CiNakStatus::malformed, ourMuid);
    return std::nullopt;
}

std::vector<uint8_t> CiResponder::nak (const scope::Message& message, int status, int ourMuid) const
{
    const scope::CiMessage ci { message };
    const int type = ci.ciType ();
    // §5.11.3: what the message was about
    scope::CiAckNak::Details details {};
    if (isProfileMessage (type) && message.size () >= 18)
        details = { message[13], message[14], message[15], message[16], message[17] };
    else if (isPeDataMessage (type) && message.size () > 13)
    {
        const scope::CiPeData pe { message };
        const int chunk = pe.chunkNumber ();
        details = { message[13], static_cast<uint8_t> (chunk & 0x7F), static_cast<uint8_t> ((chunk >> 7) & 0x7F), 0, 0 };
    }

    const char* text = "MIDI-CI message not supported";
    if (status == scope::CiNakStatus::versionNotSupported)
        text = "MIDI-CI version not supported";
    else if (status == scope::CiNakStatus::malformed)
        text = "Message was malformed";
    return scope::CiNak::make (self.format, ourMuid,
                               ci.sourceMuid (), type, status, 0, details, text, ci.deviceId ());
}

#if RUN_UNIT_TESTS
#include "test/test_CiResponder.inl"
#endif
