// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "endpoint.h"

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
               [this] { return isPaused (); }, std::move (flushReceived), nullptr,
               [this] { return midiProperties.isViewing (); } } }
{
    properties.name          = identity.name;
#if JUCE_DEBUG
    properties.isSynthetic   = identity.synthetic;
#endif
    properties.isAppEndpoint = identity.appEndpoint;
    properties.endpointIndex = endpointIndex;
    // last, so whatever is built from the list sees the whole identity
    midiProperties.endpoints.append (&properties);

    // Packets still waiting when the capture is cleared belong to the old capture: drop them.
    runtimeContext.clearEvents.onPropertyChange ([this] (const juce::Identifier&) { source->clear (); });
}

void Endpoint::setName (const juce::String& name)
{
    properties.name = name;
    capture->setEndpointName (endpointIndex, name.toStdString ());
}

bool Endpoint::isPaused () const
{
    return midiProperties.isViewing () || midiProperties.pause.get () || properties.pause.get ();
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
            if (tap)
                tap (endpointIndex, received);
            // dropped before it is timed, so packets that arrive while paused do not start the capture clock
            if (isPaused ())
            {
                capture->ingest.missed (endpointIndex);
                return;
            }
            auto packet          = received;
            packet.timestamp     = clock.elapsed (arrivalTime);
            packet.endpointIndex = endpointIndex;
            packet.direction     = scope::Direction::rx;
            capture->ingest.receive (packet);
        });
}

void Endpoint::missed ()
{
    processPackets ();
    capture->ingest.missed (endpointIndex);
}

void Endpoint::updateCounts ()
{
    const auto counts  = capture->ingest.counts (endpointIndex);
    properties.rxCount = static_cast<int> (counts.received);
    properties.txCount = static_cast<int> (counts.transmitted);
}

#if RUN_UNIT_TESTS
#include "controller/appResponder.h"
#include "midi/ci/discovery.h"
#include "midi/ump/sysex7.h"
#include "test/test_Endpoint.inl"
#endif
