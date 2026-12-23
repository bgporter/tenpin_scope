// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <functional>
#include <vector>

#include "controller/announcer.h"
#include "controller/endpointSolo.h"
#include "controller/eventFilter.h"
#include "model/midiEndpointProperties.h"

/**
 * @brief The mutes and solos of the endpoints listed: hears their M and S buttons, and tells each endpoint, the event
 * filter and a screen reader what came of it.
 */
class EndpointMutes
{
public:
    /// \c onChange is called when what the filter leaves out has changed.
    EndpointMutes (EventFilter& filter, Announcer& announcer, std::function<void ()> onChange);

    /// Follows an endpoint that has been listed, until startOver (); it is not muted, unless by a solo. The properties
    /// must last as long.
    void add (MidiEndpointProperties& properties);
    /// Unmutes every endpoint and ends every solo.
    void showAll ();
    /// Unmutes every endpoint and ends every solo, unannounced, then follows no endpoint: others are about to be
    /// listed.
    void startOver ();

private:
    void toFilter (MidiEndpointProperties& properties);
    void soloRequested (MidiEndpointProperties& properties, bool only);
    /// Tells every endpoint where it stands in the solo, and a screen reader what changed.
    void soloChanged (EndpointSolo::Event event, MidiEndpointProperties& properties);
    /// Tells every endpoint whether it is soloed, or muted by another's solo.
    void showSolo ();

    EventFilter& eventFilter;
    Announcer& announcer;
    std::function<void ()> onChange;
    EndpointSolo solo;
    std::vector<MidiEndpointProperties*> endpoints;
};
