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

#include <cstdint>
#include <memory>
#include <vector>

#include "midi/capture/captureLog.h"
#include "midi/handler/dispatcher.h"
#include "model/deviceInfo.h"

/// A reply to one of the device's Subscription messages, waiting for the CiInitiator to send it.
struct SubscriptionReply
{
    /// The group the device's message came on, and its message format.
    int group { 0 };
    int format { 0 };
    /// The device's MUID, which the reply goes to.
    int muid { 0 };
    /// The request ID of the device's message, which the reply carries back.
    int requestId { 0 };
    int status { 200 };
    juce::String message;
    juce::String subscribeId;
};

/**
 * @brief Keeps a DeviceInfo up to date from the records an endpoint receives.
 *
 * It looks at every RX record of its endpoint in the capture log, from where it stopped last time, whoever the
 * inquiry it answers came from. It never looks at records it has already seen, so the log can roll over
 * without losing what was learned from it. Message thread only.
 */
class DeviceInfoUpdater
{
public:
    DeviceInfoUpdater (DeviceInfo theInfo, int theEndpointIndex);

    /// Applies the new RX records of this endpoint to the DeviceInfo.
    void update (const scope::CaptureLog& log);

    /// Applies one record, if it is an RX record of this endpoint. Returns true if it told us something.
    bool apply (const scope::Packet& packet);
    bool apply (const scope::Message& message);

    /// The replies owed to the device's own Subscription messages (an update, a notify or an end), oldest first;
    /// taking them empties the queue.
    std::vector<SubscriptionReply> takeSubscriptionReplies ();

private:
    DeviceInfo info;
    int endpointIndex;
    uint64_t next { 0 };
    std::vector<SubscriptionReply> replies;
    scope::Dispatcher dispatcher;
};
