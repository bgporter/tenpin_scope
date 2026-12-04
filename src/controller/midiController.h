/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to so, subject to the following conditions:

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

#include "eventFilter.h"
#include "controller/pendingPackets.h"
#include "midi/message/message.h"
#include "model/appContext.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

class EndpointController;
#if JUCE_DEBUG
class SyntheticEndpointController;
#endif
class MidiController : public juce::ump::EndpointsListener,
                       public juce::Timer
{
public:
    MidiController (juce::StringRef sessionName, AppContext& appContext);

    ~MidiController () override;

    /**
     * @brief This controller owns the one Session object that
     * manages all MIDI connections for the lifetime of the app.
     *
     * @return juce::ump::Session*
     */
    juce::ump::Session* getSession () { return &session; }

    void endpointsChanged () override;

    void virtualMidiServiceActiveChanged () override {}

    void timerCallback () override;

    /**
     * @brief Sends a message to an endpoint: it is split into packets by type, and recorded as TX (the message,
     * then its packets) unless the capture is paused. Message thread only.
     *
     * @param endpointIndex The endpoint index records carry, so an answer can go to `record.endpointIndex`.
     * @return false if there is no such endpoint, the message is incomplete, or the output did not take it.
     */
    bool send (int endpointIndex, const scope::Message& message);

    /// A raw send: the packets go out unchanged and are recorded as TX packets only.
    bool send (int endpointIndex, std::span<const scope::Packet> packets);

    /**
     * @brief Sends a Property Exchange message as MIDI-CI chunks of at most \c maxChunkBytes property data bytes.
     * Recorded as the PE message, then each chunk's CI message and its packets. False as for send (message).
     */
    bool send (int endpointIndex, const scope::PeMessage& message, int maxChunkBytes);

private:
    void addEndpointController (juce::ump::EndpointId endpointId);
    void updateEndpointController (juce::ump::EndpointId endpointId);
    /// Records the waiting received packets of every endpoint.
    void processPackets ();
    /// Calls `fn` with the controller for an endpoint index; false if there is none.
    template <typename Fn> bool withEndpoint (int endpointIndex, Fn&& fn);
    /// Rebuilds the filtered view from the whole capture log with the current filter settings.
    void refilter ();
    /// Refilters on the next tick, so a burst of setting changes (such as "show all") rebuilds the view once.
    void refilterSoon () { refilterPending = true; }
    /// Keeps the filter's hidden endpoints in step with this endpoint's hide flag.
    void watchHide (MidiEndpointProperties& properties, int endpointIndex);


    AppContext appContext;
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    MidiProperties midiProperties;
    EventFilter eventFilter;
    bool refilterPending { false };
    std::shared_ptr<scope::Capture> capture;
    /// Every endpoint times its records on this clock; restarted by a clear. Message thread only.
    CaptureClock clock;
    juce::ump::Endpoints* endpoints;
    juce::ump::Session session;
    std::vector<std::unique_ptr<EndpointController>> endpointControllers;
#if JUCE_DEBUG
    std::unique_ptr<SyntheticEndpointController> syntheticController;
#endif
};