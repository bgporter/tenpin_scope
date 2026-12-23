// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "endpointMutes.h"

EndpointMutes::EndpointMutes (EventFilter& filter, Announcer& theAnnouncer, std::function<void ()> theOnChange)
: eventFilter { filter }
, announcer { theAnnouncer }
, onChange { std::move (theOnChange) }
{
}

void EndpointMutes::add (MidiEndpointProperties& properties)
{
    // an endpoint that has just been listed is never muted by its own button
    properties.mute  = false;
    const auto apply = [this, &properties] (const juce::Identifier&) { toFilter (properties); };
    properties.onPropertyChange (properties.mute,
                                 [this, &properties] (const juce::Identifier&)
                                 {
                                     // muting a soloed endpoint takes it out of the solo
                                     if (properties.mute.get ())
                                         if (const auto event = solo.endpointMuted (properties.endpointIndex.get ()))
                                             soloChanged (*event, properties);
                                     toFilter (properties);
                                 });
    properties.onPropertyChange (properties.solo, apply);
    properties.onPropertyChange (properties.mutedBySolo, apply);
    properties.onPropertyChange (properties.soloRequested,
                                 [this, &properties] (const juce::Identifier&)
                                 {
                                     if (!properties.soloRequested.get ())
                                         return;
                                     properties.soloRequested = false;
                                     soloRequested (properties, false);
                                 });
    properties.onPropertyChange (properties.soloOnlyRequested,
                                 [this, &properties] (const juce::Identifier&)
                                 {
                                     if (!properties.soloOnlyRequested.get ())
                                         return;
                                     properties.soloOnlyRequested = false;
                                     soloRequested (properties, true);
                                 });
    endpoints.push_back (&properties);
    // during a solo a new endpoint is listed like any other, but muted by it
    showSolo ();
}

void EndpointMutes::toFilter (MidiEndpointProperties& properties)
{
    eventFilter.setEndpointMuted (properties.endpointIndex.get (), properties.isMuted ());
    onChange ();
}

void EndpointMutes::soloRequested (MidiEndpointProperties& properties, bool only)
{
    const int index  = properties.endpointIndex.get ();
    const auto event = only ? solo.only (index) : solo.toggle (index);
    // soloing a muted endpoint unmutes it
    if (solo.isSoloed (index))
        properties.mute = false;
    soloChanged (event, properties);
}

void EndpointMutes::showAll ()
{
    const bool endedSolo = solo.clear ();
    for (auto* endpoint : endpoints)
        endpoint->mute = false;
    showSolo ();
    if (endedSolo)
        announcer.soloChanged (EndpointSolo::Event::ended, {});
}

void EndpointMutes::startOver ()
{
    solo.clear ();
    for (auto* endpoint : endpoints)
        endpoint->mute = false;
    showSolo ();
    endpoints.clear ();
}

void EndpointMutes::soloChanged (EndpointSolo::Event event, MidiEndpointProperties& properties)
{
    showSolo ();
    announcer.soloChanged (event, properties.name.get ());
}

void EndpointMutes::showSolo ()
{
    for (auto* endpoint : endpoints)
    {
        const int index       = endpoint->endpointIndex.get ();
        endpoint->solo        = solo.isSoloed (index);
        endpoint->mutedBySolo = solo.mutedBySolo (index);
    }
}

#if RUN_UNIT_TESTS
#include "midi/capture/capture.h"
#include "midi/ump/channelVoice2.h"
#include "test/test_EndpointMutes.inl"
#endif
