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

#include "controller/pendingPackets.h"
#include "controller/sendPath.h"
#include "model/appContext.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"
#include "midi/packet.h"

struct TestEvent
{
    uint32_t deltaTimeMs;
    scope::Packet packet;
};

class TestEventList
{
public:
    void addEvent (uint32_t deltaTimeMs, const scope::Packet& packet) { eventList.push_back ({ deltaTimeMs, packet }); }

    std::vector<TestEvent> eventList;
};

class SyntheticEndpointController
{
public:
    SyntheticEndpointController (const MidiProperties& midiProperties, const juce::String& name,
                                 AppContext& appContext, CaptureClock& clock,
                                 std::function<void ()> flushReceived);
    ~SyntheticEndpointController () = default;

    /** Called by MidiController::timerCallback() at ~30 Hz on the message thread. */
    void processPackets ();

    /// Copies this endpoint's record counts from the capture into its properties.
    void updateCounts ();

    /// The index this endpoint's records carry in the capture.
    int getEndpointIndex () const { return endpointIndex; }

    MidiEndpointProperties& getMidiEndpointProperties () { return midiEndpointProperties; }

    /// Records a sent message as TX, then drops it. Message thread only.
    bool send (const scope::Message& message) { return sendPath.send (message); }
    /// Records sent packets as TX, then drops them. Message thread only.
    bool send (std::span<const scope::Packet> packets) { return sendPath.send (packets); }
    /// Sends a Property Exchange message in chunks; see SendPath::send. Message thread only.
    bool send (const scope::PeMessage& message, int maxChunkBytes) { return sendPath.send (message, maxChunkBytes); }

private:
    void buildDefaultEventList ();
    template <typename PacketRange> void addPackets (const PacketRange& packets)
    {
        for (const auto& p : packets)
            eventList.addEvent (100, p);
    }
    void addCiMessage (const std::vector<uint8_t>& bytes);
    void addUtilityEvents ();
    void addSystemCommonEvents ();
    void addSysex7Events ();
    void addSysex8Events ();
    void addMixedDataSetEvents ();
    void addFlexDataEvents ();
    void addFlexDataTextEvents ();
    void addMidi1Events ();
    void addMidi2Events ();
    void addStreamEvents ();
    void addCiPeCapabilitiesEvents ();
    void addCiPeGetPropertyDataEvents ();
    void addCiPeSetPropertyDataEvents ();
    void addCiPeSubscriptionEvents ();
    void addCiPeChunkedEvents ();
    void addCiPeNotifyEvent ();
    void addCiProcessInquiryEvents ();
    void addCiProfileEvents ();
    void addCiProfileReportEvents ();
    void addCiProfileDetailsEvents ();
    void addCiProfileSetEvents ();
    void addCiProfileEnabledDisabledEvents ();
    void addCiProfileSpecificDataEvent ();
    void addCiDiscoveryEvents ();
    void addCiEndpointEvents ();
    void addCiInvalidateMuidEvent ();
    void addCiNakEvent ();
    void addCiAckEvent ();
    void startPlayback ();

    MidiProperties         midiProperties;
    MidiEndpointProperties midiEndpointProperties;
    RuntimeContext         runtimeContext;
    std::shared_ptr<scope::Capture> capture;
    int endpointIndex { -1 };
    TestEventList          eventList;

    size_t      nextEventIndex { 0 };
    juce::int64 nextFireTimeMs { 0 };
    bool        playing        { false };
    /// Shared with the real endpoints so their timestamps line up.
    CaptureClock& clock;
    SendPath sendPath;
    /// True while processPackets () is running, so a send made from inside it does not play events again.
    bool processing { false };
};
