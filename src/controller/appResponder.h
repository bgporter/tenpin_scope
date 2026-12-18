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
#include <map>
#include <vector>

#include "controller/ciResponder.h"
#include "midi/assembly/sysex7Assembler.h"
#include "midi/ci/discovery.h"
#include "midi/packet.h"

/**
 * @brief The app as a MIDI-CI Responder on every endpoint: hears each packet an endpoint receives (whether or not
 * recording is paused), joins MIDI-CI messages out of them, and each tick answers each with a CiResponder.
 *
 * Replies go back through the device the message came from; what an answer means for the app's MUID and for the
 * devices it knows is passed on through the hooks. A new MUID for the app is taken here. Message thread only.
 */
class AppResponder
{
public:
    struct Hooks
    {
        /// Sends a reply to the device the endpoint is part of, through its asking endpoint; false if it can't.
        std::function<bool (int endpointIndex, const scope::Message&)> reply;
        /// The app has taken a new MUID: every MIDI-CI conversation starts over.
        std::function<void ()> muidChanged;
        /// A device's MUID was invalidated: it has left MIDI-CI.
        std::function<void (int muid)> deviceLeft;
        /// A device sent its own Discovery to everyone; it arrived at this endpoint.
        std::function<void (int endpointIndex, const scope::CiDiscoveryInquiry&)> deviceDiscovered;
    };

    explicit AppResponder (Hooks hooks, CiResponder responder = CiResponder {});

    /// Hears a packet an endpoint received (see Endpoint::setTap).
    void receive (int endpointIndex, const scope::Packet& packet);
    /// Packets from this endpoint were not heard (it was away): a message begun before them is not continued.
    void missed (int endpointIndex) { assemblers.erase (endpointIndex); }

    /// Answers each MIDI-CI message that has arrived since the last call, oldest first.
    void answerAll ();

    /// The endpoint index of the app's own endpoint, whose one Function Block (block 0) is the app; -1 for none.
    void setOwnEndpoint (int endpointIndex) { ownEndpoint = endpointIndex; }
    /// What a Reply to Endpoint Information carries; empty for none (the inquiry gets a NAK).
    void setProductInstanceId (const juce::String& id) { responder.setProductInstanceId (id); }

private:
    struct Arrived
    {
        int endpointIndex;
        int group;
        std::vector<uint8_t> bytes;
    };

    Hooks hooks;
    CiResponder responder;
    /// One per endpoint, as each endpoint's sysex comes on its own.
    std::map<int, scope::Sysex7Assembler> assemblers;
    std::vector<Arrived> arrived;
    int ownEndpoint { -1 };
};
