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
#include <memory>
#include <vector>

#include "controller/ciConversation.h"
#include "midi/ci/discovery.h"
#include "model/device.h"

/**
 * @brief The MIDI-CI conversation with each device there is, one per device: MidiController owns it and tells it
 * when the devices, the pause or a connection change, and ticks every conversation.
 *
 * A device is one with a DeviceInfo, as deviceFor names it: a UMP endpoint, the two ports of a MIDI 1.0 pair, the
 * Synthetic Device, or the script (which is only listened to). Message thread only.
 */
class CiConversations
{
public:
    /// Starts the conversation with a device that has a DeviceInfo.
    using Start = std::function<std::unique_ptr<CiConversation> (const Device&)>;
    /// True while recording is paused for this endpoint (or for every one).
    using IsPaused = std::function<bool (int endpointIndex)>;

    /// Forgets the profiles reported on these groups of an endpoint.
    using ForgetProfiles = std::function<void (int endpointIndex, int firstGroup, int numGroups)>;

    CiConversations (Start start, IsPaused isPaused, ForgetProfiles forgetProfiles);

    /**
     * @brief The devices there are now (one entry per endpoint will do; those without a DeviceInfo are passed over).
     * Each device keeps its conversation if it is still reached the same way; one that has gone, or is asked through
     * another endpoint now, has its conversation closed and dropped; each new one starts a conversation.
     */
    void update (const std::vector<Device>& devices);

    /// Ticks every conversation.
    void tick (const scope::CaptureLog& log, double now);

    /// These endpoints' connections changed: each device they are part of starts over, once however many of its
    /// endpoints are listed.
    void reconnect (const std::vector<int>& endpointIndices);

    /// Recording was paused or resumed, for every endpoint or one: a device whose asking endpoint is paused now
    /// and was not pauses its conversation, and the other way round it resumes.
    void pauseChanged (double now);

    /// Closes every conversation and drops it.
    void close ();
    /// The app is quitting: closes every conversation, then tells each device that can be asked that the app's MUID
    /// is no longer in use (Invalidate MUID, as the path closes), and drops every conversation.
    void quit ();

    /// @name What the app hears as a MIDI-CI Responder (AppResponder)
    ///@{
    /// The app took a new MUID: every transaction with the old one is over, and every device is asked again.
    void muidChanged ();
    /// This MUID was invalidated: whichever device answered with it has left MIDI-CI, and the profiles of the
    /// function blocks that had it are forgotten.
    void deviceLeft (int muid);
    /// A device's own Discovery to everyone arrived at this endpoint: it may be the device coming back. A function
    /// block whose MUID it changes has its profiles forgotten.
    void deviceDiscovered (int endpointIndex, const scope::CiDiscoveryInquiry& discovery);
    ///@}

    /// The conversation with the device this endpoint is part of; null if there is none.
    CiConversation* find (int endpointIndex);

    size_t size () const { return entries.size (); }

private:
    struct Entry
    {
        int infoEndpoint;
        int askingEndpoint;
        std::unique_ptr<CiConversation> conversation;
        /// Whether recording was paused for the device when last looked at.
        bool paused;

        /// True if this endpoint is one of the device's.
        bool has (int endpointIndex) const { return endpointIndex == infoEndpoint || endpointIndex == askingEndpoint; }
    };

    /// The entry of the device this endpoint is part of; null if there is none.
    Entry* entryFor (int endpointIndex);

    /// True while recording is paused for the endpoint that asks this device; never for one nothing asks.
    bool isAskerPaused (int askingEndpoint) const { return askingEndpoint >= 0 && isPaused (askingEndpoint); }

    Start start;
    IsPaused isPaused;
    ForgetProfiles forgetProfiles;
    std::vector<Entry> entries;
};
