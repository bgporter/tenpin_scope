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

#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "controller/deviceInfoUpdater.h"
#include "midi/ci/peMessage.h"
#include "midi/message/message.h"
#include "model/deviceInfo.h"

/**
 * @brief This run of the app's MUID: random, picked the first time it is asked for, and the same for every
 * endpoint after that. Never the broadcast MUID or one of the reserved ones above 0x0FFFFEFF.
 */
int appMuid ();

/// One message the CiInitiator has marked as sent in the DeviceInfo, to go out now.
struct CiOutgoing
{
    /// How a Property Exchange message that may need more than one chunk (a Set) goes out.
    struct Chunked
    {
        scope::PeAddress address;
        /// The most property data bytes in one chunk.
        int maxChunkBytes { 0 };
    };

    /// The group it goes out on.
    int group { 0 };
    /// A MIDI-CI message; or, when \c chunked is set, the payload of a Property Exchange message.
    std::vector<uint8_t> bytes;
    std::optional<Chunked> chunked;
    /// Marks its request as not sent, if it does not go out; null if a failed send just reads as no reply.
    std::function<void ()> notSent;
    /// What follows once it has gone out; null for nothing.
    std::function<void ()> wentOut;
};

/**
 * @brief Decides the app's MIDI-CI requests to one device: marks each in the DeviceInfo, and hands back the messages
 * to send.
 *
 * It does not read replies: the DeviceInfoUpdater records them in the DeviceInfo, and the initiator looks at the
 * DeviceInfo to see what to ask next. So it asks the same questions however the answers got there. It asks each
 * function block that claims MIDI-CI for Discovery, each one that answers that it does Profiles for its profiles,
 * and each one that does Property Exchange for its capabilities, then its ResourceList, then each resource in the
 * list. A list the ResourceList marks canPaginate is asked for a page at a time (ResourceInfo::pageToRead ()), each
 * page an ordinary Get. A resource that needs a resId is never asked for itself; each of its resIds is, once the user
 * wants it, with the resId in the header of its Get, Set and Subscription start.
 *
 * Every request is marked before its message is handed back, so whatever runs while the messages go out finds it
 * asked; the limit on requests in flight is counted against the marks. Message thread only.
 */
class CiInitiator
{
public:
    /**
     * @param info The DeviceInfo to read the function blocks from and record the questions in.
     * @param muid The MUID the requests come from.
     */
    CiInitiator (DeviceInfo info, int muid);

    /**
     * @brief The messages due now: the replies to the device's own Subscription messages first, whatever its blocks
     * are busy with; then a Discovery Inquiry for each active function block that claims MIDI-CI and has not been
     * asked, on that block's first group, and a Profile Inquiry for each that has answered that it supports
     * Profiles. Nothing is due until the device has been asked about itself (the DeviceInfo has been queried). A
     * profile the user asked to switch on or off (ProfileInfo::requestSwitch) is sent its Set Profile On or Off to
     * the CI device ID it is at, and a resource the user asked to set (ResourceInfo::requestSet) its Set Property
     * Data, in chunks that fit the block's largest sysex message, and a subscription the user asked to start or end
     * (ResourceInfo::requestSubscribe) its Subscription message.
     */
    std::vector<CiOutgoing> due (double now, std::span<const SubscriptionReply> replies = {});

    /**
     * @brief An "end" for every subscription the device has accepted, however busy its block is, waiting for no
     * reply. With \c suspend each is kept, suspended, to be started again (DeviceInfo::resumeSubscriptions);
     * otherwise each is forgotten. For a pause in recording, the device going away, and quitting.
     */
    std::vector<CiOutgoing> endSubscriptions (bool suspend);

    int muid () const { return sourceMuid; }

private:
    void ask (FunctionBlockInfo& block, double now);
    void askProfiles (FunctionBlockInfo& block, double now);
    void askProperties (FunctionBlockInfo& block, double now);
    /// The Set Profile On/Off messages the user asked for since the last update.
    void queueProfileSwitches (FunctionBlockInfo& block, double now);
    /// The Set Property Data messages the user asked for, as far as the block takes requests at once.
    void queueSets (FunctionBlockInfo& block, double now);
    /// The subscription starts and ends the user asked for, as far as the block takes requests at once.
    void queueSubscriptions (FunctionBlockInfo& block, double now);
    /// A subscription's "start" or "end" with its request ID, on its group.
    CiOutgoing subscriptionMessage (SubscriptionInfo& sub, bool start) const;
    /// The replies to the device's Subscription messages.
    void queueSubscriptionReplies (std::span<const SubscriptionReply> replies);
    /// A Get Property Data for this resource (the header's "resource", and "resId" if it is not empty) with this
    /// request ID, and the part of a list to read ("offset" and "limit") if \c page is given. \c notSent runs if
    /// the send path cannot send it.
    void queueGet (FunctionBlockInfo& block, const juce::String& resource, const juce::String& resId, int requestId,
                  std::optional<PageRange> page = std::nullopt, std::function<void ()> notSent = nullptr);
    /// Queues a MIDI-CI message on a group.
    void queue (int group, std::vector<uint8_t> bytes, std::function<void ()> notSent = nullptr);
    int format (FunctionBlockInfo& block) const;

    DeviceInfo info;
    int sourceMuid;
    /// What this update has queued.
    std::vector<CiOutgoing> outgoing;
};
