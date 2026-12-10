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

#include "ciInitiator.h"

#include <algorithm>
#include <vector>

#include "midi/ci/discovery.h"
#include "midi/ci/profile.h"
#include "midi/ci/peSet.h"
#include "midi/ci/propertyExchange.h"

namespace
{
/// The sysex ID for educational or development use: this app has no manufacturer ID of its own.
constexpr uint8_t kDevelopmentManufacturerId { 0x7D };
/// The largest sysex message the app says it can take. Profiles and Property Exchange need at least 512.
constexpr int kMaxSysexSize { 512 };
/// What a Property Exchange chunk carries besides its header and property data, counting the sysex F0 and F7:
/// the MIDI-CI header (universal sysex ID, device ID, sub-IDs, version, two MUIDs), the request ID, and the
/// header length, chunk count, chunk number and data length.
constexpr int kPeChunkOverhead { 24 };
/// The MUIDs above this are reserved (0x0FFFFF00 to 0x0FFFFFFF, which includes the broadcast MUID).
constexpr int kFirstReservedMuid { 0x0FFFFF00 };
} // namespace

int appMuid ()
{
    // 1 to the first reserved MUID, exclusive
    static const int muid = 1 + juce::Random::getSystemRandom ().nextInt (kFirstReservedMuid - 1);
    return muid;
}

CiInitiator::CiInitiator (DeviceInfo theInfo, int muid, Sender theSend, PeSender theSendPe, CanSend theCanSend)
: info { theInfo }
, sourceMuid { muid }
, send { std::move (theSend) }
, sendPe { std::move (theSendPe) }
, canSend { std::move (theCanSend) }
{
}

void CiInitiator::update (double now)
{
    // wait until the user wants this device's info: the panel's inquiries are what start it
    if (!info.queried.get ())
        return;
    if (canSend && !canSend ())
        return;

    sendSubscriptionReplies ();

    for (auto& block : info.functionBlocks ())
    {
        if (!block.hasInfo.get () || !block.active.get () || !block.claimsCi ())
            continue;
        if (!block.discoveryRequest ().wentOut ())
            ask (block, now);
        // once it has answered Discovery, and said it does Profiles
        else
        {
            if (block.supportsProfiles () && !block.profileRequest ().wentOut ())
                askProfiles (block, now);
            if (block.supportsProfiles ())
                sendProfileSwitches (block, now);
            if (block.supportsPropertyExchange ())
                askProperties (block, now);
        }
    }
}

void CiInitiator::sendProfileSwitches (FunctionBlockInfo& block, double now)
{
    for (auto& profile : block.profiles ())
    {
        auto request = profile.switchRequest ();
        // one asked for so long ago that it reads as no reply is not sent late
        if (request.status (now) != RequestStatus::pending)
            continue;
        const bool on = request.on ();
        // marked first: sending can run the endpoints' receive paths, which must not find it unsent and send again
        request.sent (now);

        // where the profile is (a channel, a group or the whole block) is the CI device ID it is addressed to. A
        // multi-channel profile asks for the channels it was last reported on, at least 1; negotiating a number
        // with the device (Profile Details) is not done here.
        const int address = profile.address.get ();
        const int fmt     = format (block);
        const auto bytes  = on ? scope::CiProfileSetOn::make (fmt, sourceMuid, block.ciMuid.get (), profile.id (),
                                                              std::max (1, profile.channels.get ()), address)
                               : scope::CiProfileSetOff::make (fmt, sourceMuid, block.ciMuid.get (), profile.id (), address);
        if (!send ({ scope::MessageType::ci, block.firstGroup.get (), bytes }))
            request.failed ("Could not be sent");
    }
}

int CiInitiator::format (FunctionBlockInfo& block) const
{
    // in the format it answered Discovery in, which is one it understands
    return std::clamp (block.ciFormat.get (), scope::ciMessageFormatMin, scope::ciMessageFormatLatest);
}

void CiInitiator::askProperties (FunctionBlockInfo& block, double now)
{
    if (!block.capabilitiesRequest ().wentOut ())
    {
        block.capabilitiesRequest ().sent (now);
        // we work on one request at a time, and say PE 1.0
        const auto bytes = scope::CiPeCapabilitiesInquiry::make (format (block), sourceMuid, block.ciMuid.get (), 1, 1, 0);
        send ({ scope::MessageType::ci, block.firstGroup.get (), bytes });
        return;
    }
    if (!block.hasPeReply.get ())
        return;

    // the list of resources is what says what to ask for; if someone else's request got it first, ours is not needed
    auto requests = block.peRequests ();
    if (!block.listRequest ().wentOut () && !block.hasResourceList.get ())
    {
        const int id = requests.takeRequestId ();
        block.listRequest ().sent (now, id);
        sendGet (block, "ResourceList", {}, id);
        return;
    }

    // what the user asked for goes ahead of what the panel reads by itself
    sendSets (block, now);
    sendSubscriptions (block, now);

    // one that needs a resId is asked for through its resIds, each once the user wants it; a block with hundreds of
    // resIds cannot afford a look at each of them on every tick, so only those to read are
    auto toRead = block.resourcesToRead ();
    if (toRead.empty ())
        return;
    // counted once, then as each Get goes out
    int inFlight   = requests.inFlight (now);
    const int most = std::max (1, block.peSimultaneous.get ());
    for (auto& resource : toRead)
    {
        // sending can run the endpoints' receive paths, which may have asked for it already
        if (!resource.wantsRead ())
            continue;
        if (inFlight >= most)
            return;
        // marked first: sending can run the endpoints' receive paths
        const int id = requests.takeRequestId ();
        resource.ask (now, id);
        sendGet (block, resource.resource.get (), resource.resId.get (), id, resource.askedPage ());
        ++inFlight;
    }
}

void CiInitiator::sendSets (FunctionBlockInfo& block, double now)
{
    auto requests = block.peRequests ();
    for (auto& resource : block.resourcesToSet ())
    {
        // sending can run the endpoints' receive paths; and one asked for too long ago is not sent late
        if (resource.setStatus (now) != SetStatus::pending)
            continue;
        if (requests.inFlight (now) >= std::max (1, block.peSimultaneous.get ()))
            return;

        const auto encodingName = resource.setEncoding.get ();
        const auto encoding     = scope::peEncodingNamed (encodingName);
        const auto body         = scope::peSetBody (resource.setBody.get (), encoding);
        if (body.error.isNotEmpty ())
        {
            resource.setFailed (body.error);
            continue;
        }
        const auto header = scope::peSetHeader (resource.resource.get (), resource.setPartial.get (), encodingName,
                                                resource.resId.get ());

        // the first chunk carries the header too, and must still have room for data; a block that did not say how
        // much it takes gets the least MIDI-CI allows for Property Exchange
        const int maxSysex  = block.ciMaxSysex.get () > 0 ? block.ciMaxSysex.get () : kMaxSysexSize;
        const int chunkSize = maxSysex - kPeChunkOverhead - static_cast<int> (header.getNumBytesAsUTF8 ());
        if (chunkSize < 1)
        {
            resource.setFailed ("Header is too large for the device's max sysex size");
            continue;
        }

        // marked first: sending can run the endpoints' receive paths
        const int id = requests.takeRequestId ();
        resource.setSent (now, id);
        const auto payload = scope::PeMessage::make (header.toStdString (), body.bytes, encoding);
        const scope::PeMessage message { block.firstGroup.get (),
                                         { scope::CiType::peSetPropertyDataInquiry, format (block),
                                           scope::CiDeviceId::functionBlock, sourceMuid, block.ciMuid.get (), id },
                                         payload };

        if (!sendPe || !sendPe (message, chunkSize))
            resource.setFailed ("Could not be sent");
    }
}

void CiInitiator::sendSubscriptions (FunctionBlockInfo& block, double now)
{
    auto requests = block.peRequests ();
    for (auto& sub : block.subscriptions ())
    {
        auto request = sub.subscribeRequest ();
        // one asked for so long ago that it reads as no reply is not sent late
        if (request.status (now) != RequestStatus::pending)
            continue;
        if (requests.inFlight (now) >= std::max (1, block.peSimultaneous.get ()))
            return;

        const bool start = request.on ();
        // marked first: sending can run the endpoints' receive paths
        sub.sent (now, requests.takeRequestId ());
        sub.group  = block.firstGroup.get ();
        sub.format = format (block);
        if (!sendSubscription (sub, start))
            sub.failed ("Could not be sent");
        // its resource is gone: once the end is out there is nothing left to show
        else if (!start && sub.dropWhenEnded.get ())
            info.removeSubscription (sub);
    }
}

bool CiInitiator::sendSubscription (SubscriptionInfo& sub, bool start)
{
    auto* header = new juce::DynamicObject ();
    if (start)
    {
        header->setProperty ("command", "start");
        header->setProperty ("resource", sub.resource.get ());
        if (sub.resId.get ().isNotEmpty ())
            header->setProperty ("resId", sub.resId.get ());
    }
    else
    {
        header->setProperty ("command", "end");
        header->setProperty ("subscribeId", sub.subscribeId.get ());
    }
    const auto text  = juce::JSON::toString (juce::var { header }, true).toStdString ();
    const int fmt    = std::clamp (sub.format.get (), scope::ciMessageFormatMin, scope::ciMessageFormatLatest);
    const auto bytes = scope::CiPeSubscriptionInquiry::make (fmt, sourceMuid, sub.muid.get (),
                                                             std::max (0, sub.subscribeRequest ().requestId ()), text,
                                                             1, 1, {});
    return send ({ scope::MessageType::ci, sub.group.get (), bytes });
}

void CiInitiator::endSubscriptions (bool suspend)
{
    // from the DeviceInfo's list, not its blocks: during a Refresh the blocks are being learned again
    for (auto& sub : info.subscriptions ())
    {
        if (sub.active.get ())
        {
            // no wait for the reply, so the request ID it last used will do
            sendSubscription (sub, false);
            if (suspend)
                sub.suspend ();
            else
                info.removeSubscription (sub);
        }
        // a start the device has not answered, or not been sent: nothing it knows to end, but it starts again after
        else if (suspend && sub.isStart () && sub.subscribeRequest ().isOpen ())
            sub.suspend ();
    }
}

void CiInitiator::sendSubscriptionReplies ()
{
    // taken off the queue first: sending can run the endpoints' receive paths. They answer the device's requests,
    // so they do not wait for room among ours.
    for (const auto& reply : info.takeSubscriptionReplies ())
    {
        auto* header = new juce::DynamicObject ();
        header->setProperty ("status", reply.status);
        if (reply.message.isNotEmpty ())
            header->setProperty ("message", reply.message);
        if (reply.subscribeId.isNotEmpty ())
            header->setProperty ("subscribeId", reply.subscribeId);
        const auto text  = juce::JSON::toString (juce::var { header }, true).toStdString ();
        const int fmt    = std::clamp (reply.format, scope::ciMessageFormatMin, scope::ciMessageFormatLatest);
        const auto bytes = scope::CiPeSubscriptionReply::make (fmt, sourceMuid, reply.muid, reply.requestId, text, 1, 1, {});
        send ({ scope::MessageType::ci, reply.group, bytes });
    }
}

void CiInitiator::sendGet (FunctionBlockInfo& block, const juce::String& resource, const juce::String& resId,
                           int requestId, std::optional<PageRange> page)
{
    auto* header = new juce::DynamicObject ();
    header->setProperty ("resource", resource);
    if (resId.isNotEmpty ())
        header->setProperty ("resId", resId);
    if (page)
    {
        header->setProperty ("offset", page->offset);
        header->setProperty ("limit", page->limit);
    }
    const auto text  = juce::JSON::toString (juce::var { header }, true).toStdString ();
    const auto bytes = scope::CiPeGetPropertyDataInquiry::make (format (block), sourceMuid, block.ciMuid.get (), requestId, text);
    send ({ scope::MessageType::ci, block.firstGroup.get (), bytes });
}

void CiInitiator::askProfiles (FunctionBlockInfo& block, double now)
{
    block.profileRequest ().sent (now);

    const auto bytes = scope::CiProfileInquiry::make (format (block), sourceMuid, block.ciMuid.get ());
    const scope::Message message { scope::MessageType::ci, block.firstGroup.get (), bytes };
    send (message);
}

void CiInitiator::ask (FunctionBlockInfo& block, double now)
{
    // marked first: sending can run the endpoints' receive paths, which must not find it unasked and ask again
    block.discoveryRequest ().sent (now);
    // a failed send is not asked again: the block reads as not answering, which is what it is doing

    scope::CiDeviceIdentity identity;
    identity.manufacturer = { kDevelopmentManufacturerId, 0, 0 };
    // nothing yet that the app answers, so it claims no categories
    const auto bytes = scope::CiDiscoveryInquiry::make (scope::ciMessageFormatLatest, sourceMuid, identity, 0,
                                                        kMaxSysexSize);
    const scope::Message message { scope::MessageType::ci, block.firstGroup.get (), bytes };
    send (message);
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_CiInitiator.inl"
#endif
