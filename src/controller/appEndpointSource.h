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

#include <JuceHeader.h>

#include "controller/appEndpoint.h"
#include "controller/pendingPackets.h"
#include "controller/trafficSource.h"

/**
 * @brief The app's own endpoint on the system: the juce::ump::VirtualEndpoint that publishes it, and the row's
 * TrafficSource, which hears what other apps send to it and sends the app's answers back. While unpublished it hears
 * nothing and refuses every send.
 *
 * Packets arrive on the MIDI thread and wait in a queue until poll () hands them over on the message thread.
 */
class AppEndpointSource : public TrafficSource,
                          public AppEndpoint::Publisher,
                          private juce::ump::Consumer
{
public:
    explicit AppEndpointSource (juce::ump::Session& session);
    ~AppEndpointSource () override;

    /// The system's ID for the published endpoint, as the endpoint list shows it; empty while unpublished.
    juce::ump::EndpointId getEndpointId () const;
    /// True if the system lists this endpoint ID as the one published, or either half of it, by the IDs alone: on
    /// macOS JUCE prefixes the virtual endpoint's source and destination IDs with "VIRTUAL", and lists them
    /// unprefixed. Never by identity: another instance may have the same identity and Product Instance ID.
    bool isOwn (juce::ump::EndpointId endpointId) const;
    /// True while it is published and connected both ways.
    bool isConnected () const { return input.isAlive () && output.isAlive (); }

    PublishReason availability () const override;
    bool publish (const StreamDescription& description) override;
    void unpublish () override;
    /// Takes the lock the app's instances share, and keeps it until the app quits.
    bool claimSavedProductInstanceId () override;
    bool isTaken (const scope::CiDeviceIdentity& identity, const juce::String& productInstanceId) const override;

    void poll (const Receive& receive) override;
    bool send (std::span<const scope::Packet> packets) override;
    void clear () override { pending.clear (); }

private:
    /// MIDI thread: queues the packets for poll ().
    void consume (juce::ump::Iterator b, juce::ump::Iterator e, double time) override;

    juce::ump::Session& session;
    juce::ump::VirtualEndpoint endpoint;
    /// Taken by the first instance on this machine to publish, and held until it quits: only it uses the saved
    /// Product Instance ID.
    juce::InterProcessLock savedIdLock { "10-Pin Scope saved Product Instance ID" };
    bool holdsSavedId { false };
    juce::ump::Input input;
    juce::ump::Output output;
    PendingPackets pending;
};
