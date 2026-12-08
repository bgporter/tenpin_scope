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

#include "midi/ci/peMessage.h"
#include "midi/message/message.h"
#include "model/deviceInfo.h"

/**
 * @brief This run of the app's MUID: random, picked the first time it is asked for, and the same for every
 * endpoint after that. Never the broadcast MUID or one of the reserved ones above 0x0FFFFEFF.
 */
int appMuid ();

/**
 * @brief Sends the app's MIDI-CI requests to one endpoint.
 *
 * It does not read replies: the DeviceInfoUpdater records them in the DeviceInfo, and the initiator looks at the
 * DeviceInfo to see what to ask next. So it asks the same questions however the answers got there. It asks each
 * function block that claims MIDI-CI for Discovery, each one that answers that it does Profiles for its profiles,
 * and each one that does Property Exchange for its capabilities, then its ResourceList, then each resource in the
 * list. A list the ResourceList marks canPaginate is asked for a page at a time (ResourceInfo::pageToRead ()), each
 * page an ordinary Get. A resource that needs a resId is never asked for itself; each of its resIds is, once the user wants it, with
 * the resId in the header of its Get, Set and Subscription start. Message thread only.
 */
class CiInitiator
{
public:
    /// Sends a message on the endpoint; false if it did not go out.
    using Sender = std::function<bool (const scope::Message&)>;
    /// Sends a Property Exchange message in chunks of at most this many bytes of property data; false if it did not
    /// go out.
    using PeSender = std::function<bool (const scope::PeMessage&, int maxChunkBytes)>;
    /// True when the endpoint may send now (recording is not paused).
    using CanSend = std::function<bool ()>;

    /**
     * @param info The DeviceInfo to read the function blocks from and record the questions in.
     * @param muid The MUID the requests come from.
     * @param send Sends a message to the device.
     * @param sendPe Sends a Property Exchange message that may need more than one chunk (a Set).
     * @param canSend Whether sending is allowed right now; null means always.
     */
    CiInitiator (DeviceInfo info, int muid, Sender send, PeSender sendPe, CanSend canSend = nullptr);

    /**
     * @brief Sends a Discovery Inquiry for each active function block that claims MIDI-CI and has not been asked,
     * on that block's first group, and a Profile Inquiry for each that has answered that it supports Profiles.
     * Nothing goes out until the endpoint's own inquiries have (the DeviceInfo has been queried), and nothing while
     * sending is not allowed. A profile the user asked to switch on or off (ProfileInfo::requestSwitch) is sent
     * its Set Profile On or Off to the CI device ID it is at, and a resource the user asked to set
     * (ResourceInfo::requestSet) its Set Property Data, in chunks that fit the block's largest sysex message, and a
     * subscription the user asked to start or end (ResourceInfo::requestSubscribe) its Subscription message. The
     * replies to the device's own Subscription messages go out first, whatever the block is busy with.
     */
    void update (double now = DeviceInfo::now ());

    /**
     * @brief Sends "end" at once for every subscription the device has accepted, however busy its block is, and
     * waits for no reply. With \c suspend each is kept, suspended, to be started again
     * (DeviceInfo::resumeSubscriptions); otherwise each is forgotten. For a pause in recording, the endpoint going
     * away, and quitting; it does not look at whether sending is allowed.
     */
    void endSubscriptions (bool suspend);

    int muid () const { return sourceMuid; }

private:
    void ask (FunctionBlockInfo& block, double now);
    void askProfiles (FunctionBlockInfo& block, double now);
    void askProperties (FunctionBlockInfo& block, double now);
    /// Sends the Set Profile On/Off messages the user asked for since the last update.
    void sendProfileSwitches (FunctionBlockInfo& block, double now);
    /// Sends the Set Property Data messages the user asked for, as far as the block takes requests at once.
    void sendSets (FunctionBlockInfo& block, double now);
    /// Sends the subscription starts and ends the user asked for, as far as the block takes requests at once.
    void sendSubscriptions (FunctionBlockInfo& block, double now);
    /// Sends a subscription's "start" or "end" with its request ID, on its group; false if it did not go out.
    bool sendSubscription (SubscriptionInfo& sub, bool start);
    /// Sends the replies to the device's Subscription messages that the DeviceInfoUpdater queued.
    void sendSubscriptionReplies ();
    /// Sends a Get Property Data for this resource (the header's "resource", and "resId" if it is not empty) with
    /// this request ID, and the part of a list to read ("offset" and "limit") if \c page is given.
    void sendGet (FunctionBlockInfo& block, const juce::String& resource, const juce::String& resId, int requestId,
                  std::optional<PageRange> page = std::nullopt);
    int format (FunctionBlockInfo& block) const;

    DeviceInfo info;
    int sourceMuid;
    Sender send;
    PeSender sendPe;
    CanSend canSend;
};
