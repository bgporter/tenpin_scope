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
#include "midi/ci/peHeader.h"
#include "midi/ci/peSet.h"
#include "midi/ci/propertyExchange.h"

namespace
{
/// The sysex ID for educational or development use: this app has no manufacturer ID of its own.
constexpr uint8_t kDevelopmentManufacturerId { 0x7D };
/// The largest sysex message the app says it can take. Profiles and Property Exchange need at least 512.
constexpr int kMaxSysexSize { 512 };

/// What a queued message does if the send path cannot send it: its request reads as not sent.
std::function<void ()> notSent (Request request)
{
    return [request] () mutable { request.notSent (); };
}
} // namespace

int appMuid ()
{
    static const int muid = scope::randomMuid ();
    return muid;
}

CiInitiator::CiInitiator (DeviceInfo theInfo, int muid)
: info { theInfo }
, sourceMuid { muid }
{
}

void CiInitiator::queue (int group, std::vector<uint8_t> bytes, std::function<void ()> notSent)
{
    outgoing.push_back ({ .group = group, .bytes = std::move (bytes), .notSent = std::move (notSent) });
}

std::vector<CiOutgoing> CiInitiator::due (double now, std::span<const SubscriptionReply> replies)
{
    // wait until the user wants this device's info: the panel's inquiries are what start it
    if (!info.queried.get ())
        return {};

    queueSubscriptionReplies (replies);

    for (auto& block : info.functionBlocks ())
    {
        if (!block.hasInfo.get () || !block.active.get () || !block.claimsCi ())
            continue;
        // each inquiry is sent once: one the send path refused reads as not sent and is not sent again
        if (Request::isNotAsked (block.discoveryRequest ()))
            ask (block, now);
        // once it has answered Discovery, and said it does Profiles
        else
        {
            if (block.supportsProfiles () && Request::isNotAsked (block.profileRequest ()))
                askProfiles (block, now);
            if (block.supportsProfiles ())
                queueProfileSwitches (block, now);
            if (block.supportsPropertyExchange ())
                askProperties (block, now);
        }
    }
    return std::exchange (outgoing, {});
}

void CiInitiator::queueProfileSwitches (FunctionBlockInfo& block, double now)
{
    for (auto& profile : block.profiles ())
    {
        auto request = profile.switchRequest ();
        // one that timed out before it could go out is given up, not sent late
        if (request.status (now) != RequestStatus::pending)
            continue;
        const bool on = request.on ();
        request.sent (now);

        // where the profile is (a channel, a group or the whole block) is the CI device ID it is addressed to. A
        // multi-channel profile asks for the channels it was last reported on, at least 1; negotiating a number
        // with the device (Profile Details) is not done here.
        const int address = profile.address.get ();
        const int fmt     = format (block);
        const auto bytes  = on ? scope::CiProfileSetOn::make (fmt, sourceMuid, block.ciMuid.get (), profile.id (),
                                                              std::max (1, profile.channels.get ()), address)
                               : scope::CiProfileSetOff::make (fmt, sourceMuid, block.ciMuid.get (), profile.id (), address);
        queue (block.firstGroup.get (), bytes, notSent (request));
    }
}

int CiInitiator::format (FunctionBlockInfo& block) const
{
    // in the format it answered Discovery in, which is one it understands
    return std::clamp (block.ciFormat.get (), scope::ciMessageFormatMin, scope::ciMessageFormatLatest);
}

void CiInitiator::askProperties (FunctionBlockInfo& block, double now)
{
    if (Request::isNotAsked (block.capabilitiesRequest ()))
    {
        auto request = block.capabilitiesRequest ();
        request.sent (now);
        // we work on one request at a time, and say PE 1.0
        const auto bytes = scope::CiPeCapabilitiesInquiry::make (format (block), sourceMuid, block.ciMuid.get (), 1, 1, 0);
        queue (block.firstGroup.get (), bytes, notSent (request));
        return;
    }
    if (!block.hasPeReply.get ())
        return;

    // the list of resources is what says what to ask for; if someone else's request got it first, ours is not needed
    auto requests = block.peRequests ();
    if (Request::isNotAsked (block.listRequest ()) && !block.hasResourceList.get ())
    {
        const int id = requests.takeRequestId ();
        auto request = block.listRequest ();
        request.sent (now, id);
        queueGet (block, "ResourceList", {}, id, std::nullopt, notSent (request));
        return;
    }

    // what the user asked for goes ahead of what the panel reads by itself
    queueSets (block, now);
    queueSubscriptions (block, now);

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
        if (inFlight >= most)
            return;
        const int id = requests.takeRequestId ();
        resource.ask (now, id);
        queueGet (block, resource.resource.get (), resource.resId.get (), id, resource.askedPage (),
                  notSent (resource.getRequest ()));
        ++inFlight;
    }
}

void CiInitiator::queueSets (FunctionBlockInfo& block, double now)
{
    auto requests = block.peRequests ();
    for (auto& resource : block.resourcesToSet ())
    {
        // one asked for too long ago is not sent late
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
        const auto header = scope::PeSetInquiry { resource.resource.get (), resource.resId.get (),
                                                  resource.setPartial.get (), encodingName }
                                .encode ();

        // the first chunk carries the header too, and must still have room for data; a block that did not say how
        // much it takes gets the least MIDI-CI allows for Property Exchange
        const int maxSysex  = block.ciMaxSysex.get () > 0 ? block.ciMaxSysex.get () : kMaxSysexSize;
        const int chunkSize = maxSysex - scope::kPeChunkOverhead - static_cast<int> (header.getNumBytesAsUTF8 ());
        if (chunkSize < 1)
        {
            resource.setFailed ("Header is too large for the device's max sysex size");
            continue;
        }

        const int id = requests.takeRequestId ();
        resource.setSent (now, id);
        const auto payload = scope::PeMessage::make (header.toStdString (), body.bytes, encoding);
        const scope::PeMessage message { block.firstGroup.get (),
                                         { scope::CiType::peSetPropertyDataInquiry, format (block),
                                           scope::CiDeviceId::functionBlock, sourceMuid, block.ciMuid.get (), id },
                                         payload };

        outgoing.push_back ({ .group   = message.group,
                              .bytes   = payload,
                              .chunked = CiOutgoing::Chunked { message.address (), chunkSize },
                              .notSent = notSent (resource.setRequest ()) });
    }
}

void CiInitiator::queueSubscriptions (FunctionBlockInfo& block, double now)
{
    auto requests = block.peRequests ();
    for (auto& sub : block.subscriptions ())
    {
        auto request = sub.subscribeRequest ();
        // one that timed out before it could go out is given up, not sent late
        if (request.status (now) != RequestStatus::pending)
            continue;
        if (requests.inFlight (now) >= std::max (1, block.peSimultaneous.get ()))
            return;

        const bool start = request.on ();
        sub.sent (now, requests.takeRequestId ());
        sub.group  = block.firstGroup.get ();
        sub.format = format (block);
        auto message    = subscriptionMessage (sub, start);
        message.notSent = notSent (request);
        // its resource is gone: once the end is out there is nothing left to show
        if (!start && sub.dropWhenEnded.get ())
            message.wentOut = [this, sub] () mutable { info.removeSubscription (sub); };
        outgoing.push_back (std::move (message));
    }
}

CiOutgoing CiInitiator::subscriptionMessage (SubscriptionInfo& sub, bool start) const
{
    const auto header = start ? scope::PeSubscription::start (sub.resource.get (), sub.resId.get ())
                              : scope::PeSubscription::end (sub.subscribeId.get ());
    const auto text   = header.encode ().toStdString ();
    const int fmt    = std::clamp (sub.format.get (), scope::ciMessageFormatMin, scope::ciMessageFormatLatest);
    const auto bytes = scope::CiPeSubscriptionInquiry::make (fmt, sourceMuid, sub.muid.get (),
                                                             std::max (0, sub.subscribeRequest ().requestId ()), text,
                                                             1, 1, {});
    return { .group = sub.group.get (), .bytes = bytes };
}

std::vector<CiOutgoing> CiInitiator::endSubscriptions (bool suspend)
{
    std::vector<CiOutgoing> ends;
    // from the DeviceInfo's list, not its blocks: during a Refresh the blocks are being learned again
    for (auto& sub : info.subscriptions ())
    {
        if (sub.active.get ())
        {
            // no wait for the reply, so the request ID it last used will do
            ends.push_back (subscriptionMessage (sub, false));
            if (suspend)
                sub.suspend ();
            else
                info.removeSubscription (sub);
        }
        // a start the device has not answered, or not been sent: nothing it knows to end, but it starts again after
        else if (suspend && sub.isStart () && sub.subscribeRequest ().isOpen ())
            sub.suspend ();
    }
    return ends;
}

void CiInitiator::queueSubscriptionReplies (std::span<const SubscriptionReply> replies)
{
    // they answer the device's requests, so they do not wait for room among ours
    for (const auto& reply : replies)
    {
        scope::PeReply header;
        header.status      = reply.status;
        header.message     = reply.message;
        header.subscribeId = reply.subscribeId;
        const auto text    = header.encode ().toStdString ();
        const int fmt    = std::clamp (reply.format, scope::ciMessageFormatMin, scope::ciMessageFormatLatest);
        queue (reply.group, scope::CiPeSubscriptionReply::make (fmt, sourceMuid, reply.muid, reply.requestId, text, 1, 1, {}));
    }
}

void CiInitiator::queueGet (FunctionBlockInfo& block, const juce::String& resource, const juce::String& resId,
                           int requestId, std::optional<PageRange> page, std::function<void ()> notSent)
{
    scope::PeGetInquiry header { resource, resId };
    if (page)
        header.page = scope::PePage { page->offset, page->limit };
    const auto text = header.encode ().toStdString ();
    queue (block.firstGroup.get (),
           scope::CiPeGetPropertyDataInquiry::make (format (block), sourceMuid, block.ciMuid.get (), requestId, text),
           std::move (notSent));
}

void CiInitiator::askProfiles (FunctionBlockInfo& block, double now)
{
    auto request = block.profileRequest ();
    request.sent (now);

    queue (block.firstGroup.get (), scope::CiProfileInquiry::make (format (block), sourceMuid, block.ciMuid.get ()),
           notSent (request));
}

void CiInitiator::ask (FunctionBlockInfo& block, double now)
{
    auto request = block.discoveryRequest ();
    request.sent (now);

    scope::CiDeviceIdentity identity;
    identity.manufacturer = { kDevelopmentManufacturerId, 0, 0 };
    // nothing yet that the app answers, so it claims no categories
    queue (block.firstGroup.get (),
           scope::CiDiscoveryInquiry::make (scope::ciMessageFormatLatest, sourceMuid, identity, 0, kMaxSysexSize),
           notSent (request));
}
