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

#include <optional>
#include <vector>

#include <JuceHeader.h>

#include "midi/ci/discovery.h"
#include "midi/message/message.h"

/**
 * @brief The app's MUID: random, picked the first time it is asked for, and the same for every connection until
 * something invalidates it (renewAppMuid). Never the broadcast MUID or one of the reserved ones above 0x0FFFFEFF.
 */
int appMuid ();
/// Replaces the app's MUID with a new random one, never the one it had; returns it. For an Invalidate MUID that
/// targets the app, or a MUID collision.
int renewAppMuid ();
#if RUN_UNIT_TESTS
/// Sets the app's MUID: for tests, which put back the one they found.
void setAppMuid (int muid);
#endif

/**
 * @brief What a device says about itself to MIDI-CI, when it answers: its identity, the categories it supports, the
 * largest sysex message it takes and the message format it sends everything in. The responder is driven by one, so
 * a device the user describes can take the app's place without the replies changing.
 */
struct CiDescription
{
    scope::CiDeviceIdentity identity;
    /// The CiCategory bits it supports.
    int categories { 0 };
    int maxSysex { 512 };
    int format { scope::ciMessageFormatLatest };
    /// What a Reply to Endpoint Information carries (MIDI-CI §5.8); empty for none, and the inquiry gets a NAK.
    juce::String productInstanceId;
};

/// The app's Device Identity: manufacturer 00 03 06, family 1, model 1 (10-Pin Scope), and the software revision
/// major, minor, patch, 0 from \c version ("0.0.1"), each byte 0 to 127.
scope::CiDeviceIdentity appIdentity (const juce::String& version = JUCE_APPLICATION_VERSION_STRING);

/**
 * @brief What the app is to MIDI-CI: its identity, no Profile Configuration, Property Exchange or Process Inquiry,
 * a 512 byte sysex limit (it starts Profile and PE transactions, which need that much) and message format 2. No
 * Product Instance ID: the app's own endpoint chooses one (see AppEndpoint).
 */
CiDescription appDescription ();

/**
 * @brief The app as a MIDI-CI Responder: the answer to one MIDI-CI message another device sent.
 *
 * It answers Discovery and Invalidate MUID sent to the broadcast MUID, and every inquiry sent to the app's MUID:
 * a Reply to Discovery, an empty Reply to Profile Inquiry, a Reply to Endpoint Information with the Product Instance
 * ID if it has one, and a NAK for anything else it does not support. It never
 * answers replies, reports, ACKs or NAKs, messages to another MUID, other broadcasts, or a device's Subscription
 * message about one of the app's own subscriptions (the DeviceInfoUpdater's). It also says what the message means
 * for the app's MUID and the devices it knows; doing that is the caller's. It holds no state, so it answers the same
 * way while recording is paused.
 */
class CiResponder
{
public:
    explicit CiResponder (CiDescription self = appDescription ());

    /// One MIDI-CI message to send back, on a group.
    struct Reply
    {
        int group { 0 };
        std::vector<uint8_t> bytes;
    };

    struct Answer
    {
        /// What goes back to the device the message came from, in order.
        std::vector<Reply> replies;
        /// The app's MUID is no longer good: it was invalidated, or another device has it too. The app takes a new
        /// one and asks every device again.
        bool renewMuid { false };
        /// A device's MUID that the message invalidated (not the app's): the device has left MIDI-CI.
        std::optional<int> deviceLeft;
        /// The message is a device's own Discovery, to everyone: it may be a device the app knows coming back with a
        /// new MUID.
        bool deviceDiscovery { false };
    };

    /**
     * @param message A complete MIDI-CI message as it arrived (its group is the one replies go out on).
     * @param ourMuid The app's MUID now.
     * @param functionBlock The Function Block the message reached, named in a Reply to Discovery: 0 on the app's own
     * endpoint, or 0x7F (none) where the app only opened another device's endpoint.
     */
    Answer answer (const scope::Message& message, int ourMuid, int functionBlock = scope::CiDeviceId::functionBlock) const;

    const CiDescription& description () const { return self; }
    /// Sets what a Reply to Endpoint Information carries; empty for none.
    void setProductInstanceId (const juce::String& id) { self.productInstanceId = id; }

private:
    /// True if a Discovery with our MUID says what ours says about us: our own, handed back.
    bool isEcho (const scope::CiDiscoveryInquiry& discovery) const;
    /// A NAK for a message whose format has reserved bits set, or that is too short to answer; nothing if it can be
    /// answered.
    std::optional<std::vector<uint8_t>> refuse (const scope::Message& message, int ourMuid) const;
    /// A NAK for this message with this status, carrying back its Device ID, and in its details what it was about.
    std::vector<uint8_t> nak (const scope::Message& message, int status, int ourMuid) const;

    CiDescription self;
};
