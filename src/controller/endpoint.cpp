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

#include "endpoint.h"

#include "midi/ump/stream.h"
#include "utility/logger.h"

Endpoint::Endpoint (std::unique_ptr<TrafficSource> theSource, const Identity& identity, const MidiProperties& mp,
                    AppContext& appContext, CaptureClock& theClock, std::function<void ()> flushReceived)
: source { std::move (theSource) }
, midiProperties { mp }
, properties { identity.id }
, runtimeContext { appContext }
, capture { appContext.capture }
, endpointIndex { capture->addEndpoint (identity.name.toStdString ()) }
, clock { theClock }
, sendPath { capture->ingest, theClock, endpointIndex,
             { [this] (std::span<const scope::Packet> packets) { return source->send (packets); },
               [this] { return isPaused () && !endingSubscriptions; }, std::move (flushReceived), nullptr } }
, deviceInfoUpdater { properties.deviceInfo, endpointIndex }
{
    properties.name          = identity.name;
    properties.isSynthetic   = identity.synthetic;
    properties.endpointIndex = endpointIndex;
    // last, so whatever is built from the list sees the whole identity
    midiProperties.endpoints.append (&properties);

    // Packets still waiting when the capture is cleared belong to the old capture: drop them.
    runtimeContext.clearEvents.onPropertyChange ([this] (const juce::Identifier&) { source->clear (); });

    pairingChanged ();
    wasPaused = isPaused ();
    properties.pause.onPropertyChange ([this] (const juce::Identifier&) { pauseChanged (); });
    midiProperties.pause.onPropertyChange ([this] (const juce::Identifier&) { pauseChanged (); });
}

void Endpoint::pauseChanged ()
{
    const bool paused = isPaused ();
    if (paused != wasPaused && asked)
    {
        // what the device sends while paused is dropped unheard: its subscriptions are ended for the pause, and
        // started again (and their resources read again) after it
        if (paused)
        {
            // the pause is already set: these ends are let through as the send path closes
            const juce::ScopedValueSetter<bool> letEndsThrough { endingSubscriptions, true };
            makeInitiator ().endSubscriptions (true);
        }
        else
            asked->resumeSubscriptions (DeviceInfo::now ());
    }
    wasPaused = paused;
    // recording that was paused can be unpaused with nothing else to say the device needs asking
    askAgainIfWanted ();
}

void Endpoint::endSubscriptions ()
{
    if (!asked)
        return;
    const juce::ScopedValueSetter<bool> letEndsThrough { endingSubscriptions, true };
    makeInitiator ().endSubscriptions (false);
}

CiInitiator Endpoint::makeInitiator ()
{
    jassert (asked);
    return { *asked, appMuid (), [this] (const scope::Message& m) { return send (m); },
             [this] (const scope::PeMessage& m, int maxChunkBytes) { return send (m, maxChunkBytes); },
             [this] { return canSend (); } };
}

void Endpoint::pairingChanged ()
{
    const auto found = device ();
    if (!found || found->askingEndpoint != endpointIndex || !found->info)
    {
        asked.reset ();
        return;
    }
    askedKind = found->kind;
    // still the same device: its handlers are in place
    if (asked && juce::ValueTree (*asked) == juce::ValueTree (*found->info))
        return;
    asked.emplace (*found->info);
    // a view wants the device's info: asked once per connection
    asked->wanted.onPropertyChange ([this] (const juce::Identifier&) { askAgainIfWanted (); });
    // Refresh: asked again now
    asked->refresh.onPropertyChange ([this] (const juce::Identifier&) { queryDeviceInfo (); });
    // the device may have been wanted before this endpoint could ask it
    askAgainIfWanted ();
}

bool Endpoint::canSend ()
{
    const auto found = device ();
    return asked && found && found->askingEndpoint == endpointIndex && found->canSend ();
}

void Endpoint::askAgainIfWanted ()
{
    if (!asked || !asked->wanted.get () || asked->queried.get () || !canSend ())
        return;
    queryDeviceInfo ();
}

void Endpoint::setName (const juce::String& name)
{
    properties.name = name;
    capture->setEndpointName (endpointIndex, name.toStdString ());
}

bool Endpoint::isPaused () const
{
    return midiProperties.pause.get () || properties.pause.get ();
}

void Endpoint::processPackets ()
{
    jassert (juce::MessageManager::getInstanceWithoutCreating () == nullptr
             || juce::MessageManager::getInstance ()->isThisTheMessageThread ());

    if (processing)
        return;
    const juce::ScopedValueSetter<bool> guard { processing, true };

    source->poll (
        [this] (const scope::Packet& received, double arrivalTime)
        {
            // dropped before it is timed, so packets that arrive while paused do not start the capture clock
            if (isPaused ())
                return;
            auto packet          = received;
            packet.timestamp     = clock.elapsed (arrivalTime);
            packet.endpointIndex = endpointIndex;
            packet.direction     = scope::Direction::rx;
            capture->ingest.receive (packet);
        });
    deviceInfoUpdater.update (capture->log);
    updateCi ();
    // a request nothing answers turns into a timed-out one in the model, which tells whoever is showing it
    if (asked)
        asked->recordTimeouts ();
}

void Endpoint::updateCi ()
{
    // only the endpoint that asks sends; for a pair it is the output, and the input records what it hears.
    // Most ticks have nothing to ask: the panel has not asked for this device's info
    if (!asked || !asked->queried.get ())
        return;
    makeInitiator ().update ();
}

bool Endpoint::queryDeviceInfo ()
{
    // the replies would be dropped while recording is paused, and the info would never fill in
    if (!canSend ())
        return false;

    if (askedKind == DeviceKind::midi1Paired)
    {
        // MIDI 1.0: no Stream messages. Make up the one block it has, for MIDI-CI to be tried on.
        auto& info = *asked;
        info.forgetWhatWeKnow ();
        auto block       = info.functionBlock (0);
        block.hasInfo    = true;
        block.active     = true;
        block.direction  = FunctionBlockInfo::directionBidirectional;
        block.midi1      = FunctionBlockInfo::midi1Unrestricted;
        block.firstGroup = 0;
        block.numGroups  = 1;
        block.ciAssumed  = true;
        info.markQueried ();
        return true;
    }

    // every block (0xFF), asking for both its info and its name
    const std::array<scope::Packet, 2> inquiries { scope::EndpointDiscovery (1, 1, true, true, true, true, true),
                                                   scope::FunctionBlockDiscovery (0xFF, true, true) };
    if (!send (inquiries))
        return false;
    // start from nothing: a block that has gone away, or a changed name, must not survive the new answer
    asked->forgetWhatWeKnow ();
    asked->markQueried ();
    return true;
}

void Endpoint::updateCounts ()
{
    const auto counts  = capture->ingest.counts (endpointIndex);
    properties.rxCount = static_cast<int> (counts.received);
    properties.txCount = static_cast<int> (counts.transmitted);
}

#if RUN_UNIT_TESTS
#include "controller/syntheticDeviceSource.h"
#include "test/test_Endpoint.inl"
#endif
