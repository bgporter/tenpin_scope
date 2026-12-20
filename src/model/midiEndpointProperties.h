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

#include "model/deviceInfo.h"
#include "model/endpointPairing.h"
#include "utility/variantConverters.h"

namespace
{
juce::String makeEndpointIdString (juce::ump::EndpointId endpointId)
{
    return endpointId.get (juce::ump::IOKind::src) + "-" + endpointId.get (juce::ump::IOKind::dst);
}
} // namespace

/**
 * @brief The app state for one endpoint: its name and ID, connection state, pause, mute and solo flags, and record counts.
 */
class MidiEndpointProperties : public cello::Object
{
public:
    static const inline juce::Identifier type { "MidiEndpointProperties" };
    MidiEndpointProperties (juce::ump::EndpointId theEndpointId)
    : cello::Object { type.toString (), nullptr }
    {
        endpointId = theEndpointId;
    }

    MidiEndpointProperties (const juce::ValueTree& valueTree)
    : cello::Object { type.toString (), valueTree }
    {
    }

    MidiEndpointProperties (const MidiEndpointProperties& other)
    : cello::Object { type.toString (), other }
    {
    }

    ~MidiEndpointProperties () override {}

    /// The name of the endpoint.
    MAKE_VALUE_MEMBER (juce::String, name, "");
    /// The endpoint ID.
    MAKE_VALUE_MEMBER (juce::ump::EndpointId, endpointId, {});
    /// The endpoint ID as a string.
    MAKE_COMPUTED_VALUE_MEMBER (juce::String, endpointIdString,
                                [this] () -> juce::String { return makeEndpointIdString (endpointId.get ()); });
    /// Whether the input is alive.
    MAKE_VALUE_MEMBER (bool, isInputAlive, false);
    /// Whether the output is alive.
    MAKE_VALUE_MEMBER (bool, isOutputAlive, false);
    /// true when either the input or output is alive.
    MAKE_COMPUTED_VALUE_MEMBER (bool, isAlive,
                                [this] () -> bool { return isInputAlive.get () || isOutputAlive.get (); });
    /// True for the app's own endpoint, the one it publishes: it describes no device, and the app never asks it.
    MAKE_VALUE_MEMBER (bool, isAppEndpoint, false);
    /// True for the synthetic test endpoint, false for real hardware endpoints.
    MAKE_VALUE_MEMBER (bool, isSynthetic, false);
    /// Set to true to trigger a one-shot playback of the synthetic event list.
    MAKE_VALUE_MEMBER (bool, playRequested, false);
    /// True for the Synthetic Device endpoint, which can be switched off and on with its Restart button.
    MAKE_VALUE_MEMBER (bool, isRestartable, false);
    /// Set to true to restart the Synthetic Device: a new MUID, its starting values, no subscriptions.
    MAKE_VALUE_MEMBER (bool, restartRequested, false);
    /// Whether MIDI capture is paused for this endpoint.
    MAKE_VALUE_MEMBER (bool, pause, false);
    /// Muted with its M button: its records are left out of the filtered view, unless it is soloed. They are still
    /// recorded.
    MAKE_VALUE_MEMBER (bool, mute, false);
    /// Set to true to add this endpoint to the soloed ones, or take it out.
    MAKE_VALUE_MEMBER (bool, soloRequested, false);
    /// Set to true to solo this endpoint and no other.
    MAKE_VALUE_MEMBER (bool, soloOnlyRequested, false);
    /// True while this endpoint is soloed.
    MAKE_VALUE_MEMBER (bool, solo, false);
    /// True while other endpoints are soloed and this one isn't.
    MAKE_VALUE_MEMBER (bool, mutedBySolo, false);
    /// Its sidebar card is condensed to one line. Kept for this run only.
    MAKE_VALUE_MEMBER (bool, condensed, false);

    /// Muted by its own M button: a solo shows its endpoint, muted or not.
    bool isMutedByButton () const { return mute.get () && !solo.get (); }
    /// Muted only because other endpoints are soloed.
    bool isMutedOnlyBySolo () const { return mutedBySolo.get () && !mute.get (); }
    /// Left out of the event list, for either reason.
    bool isMuted () const { return mutedBySolo.get () || isMutedByButton (); }
    /// TEMPORARY DEBUG: UUID string for debugging purposes.
    MAKE_VALUE_MEMBER (juce::String, debugUuid, juce::Uuid ().toString ());

    /// Index of this endpoint's records in the capture (see scope::Capture::addEndpoint).
    MAKE_VALUE_MEMBER (int, endpointIndex, -1);
    /// UMP packets received from / sent to this endpoint since the last clear (messages are not counted), updated
    /// once per tick.
    MAKE_VALUE_MEMBER (int, rxCount, 0);
    MAKE_VALUE_MEMBER (int, txCount, 0);

    /// What sort of device this endpoint is part of (a DeviceKind), as MidiController paired it (see
    /// endpointPairing). Read it through deviceFor, which also knows which endpoint keeps the info and which asks.
    MAKE_VALUE_MEMBER (int, deviceKind, static_cast<int> (DeviceKind::ump));
    /// The endpoint index of the other port of this MIDI 1.0 In/Out Pair, or -1 if it is not one of a pair.
    MAKE_VALUE_MEMBER (int, partnerEndpoint, -1);
    /// True for a port of a MIDI 1.0 device, as paired: the system's transport can't say, as macOS calls every one UMP.
    bool isMidi1 () const { return deviceKind.get () != static_cast<int> (DeviceKind::ump); }

    /// What the endpoint has told us about itself and its function blocks; for a MIDI 1.0 pair, only the input's is
    /// used (see deviceFor). Runtime state.
    DeviceInfo deviceInfo { *this };
};
